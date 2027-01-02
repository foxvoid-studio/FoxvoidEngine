#include "ScriptableObject.hpp"
#include "scripting/DataManager.hpp"
#include "scripting/PythonJson.hpp"
#include "core/assets/AssetRegistry.hpp"
#include <iostream>
#include <map>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <utility>

#ifndef STANDALONE_MODE
#include <imgui.h>
#endif

namespace {
    using MissingItems = std::map<size_t, nlohmann::json>;

    bool IsAsset(const py::object& value) {
        return py::isinstance<ScriptableObject>(value);
    }

    // Returns null when the asset has no file that the reference could point to
    nlohmann::json ReferenceToJson(const py::object& asset) {
        const ScriptableObject* nativeObj = asset.cast<ScriptableObject*>();
        if (nativeObj->assetUUID == 0) {
            std::cerr << "[ScriptableObject] The reference to '" << nativeObj->name
                      << "' is not saved: save this asset in the assets folder first." << std::endl;
            return nullptr;
        }

        nlohmann::json reference;
        reference["__is_asset__"] = true;
        reference["assetId"] = nativeObj->assetId;
        reference["assetUUID"] = nativeObj->assetUUID;
        return reference;
    }

    bool IsReference(const nlohmann::json& j) {
        return j.is_object() && j.contains("__is_asset__");
    }

    // Returns None when the referenced asset cannot be loaded
    py::object LoadReference(const nlohmann::json& reference) {
        const uint64_t uuid = reference.value("assetUUID", uint64_t{0});
        const std::string path = AssetRegistry::GetPathForUUID(uuid).string();

        py::object asset = py::none();
        if (!path.empty()) asset = DataManager::LoadAsset(path);

        if (asset.is_none()) {
            std::cerr << "[ScriptableObject] Referenced asset not found: '" << reference.value("assetId", "")
                      << "' (UUID " << uuid << ")" << std::endl;
        }
        return asset;
    }

    nlohmann::json ListToJson(const py::list& list, const MissingItems& missingItems) {
        nlohmann::json result = nlohmann::json::array();
        for (size_t i = 0; i < py::len(list); ++i) {
            py::object item = list[i];
            nlohmann::json itemJson; // null: an empty slot of a list of assets

            if (item.is_none()) {
                const auto missing = missingItems.find(i);
                if (missing != missingItems.end()) itemJson = missing->second;
            } else if (IsAsset(item)) {
                itemJson = ReferenceToJson(item);
            } else if (PythonJson::IsEnumValue(item) || !PythonJson::FromSimpleValue(item, itemJson)) {
                throw std::runtime_error("a list can only contain assets, numbers, strings and booleans");
            }
            result.push_back(itemJson);
        }
        return result;
    }

    // Fills missingItems with the references that cannot be loaded
    py::list JsonToList(const nlohmann::json& j, MissingItems& missingItems) {
        py::list result;
        for (size_t i = 0; i < j.size(); ++i) {
            const nlohmann::json& itemJson = j[i];
            py::object item = py::none();

            if (IsReference(itemJson)) {
                item = LoadReference(itemJson);
                if (item.is_none()) missingItems[i] = itemJson;
            } else if (!itemJson.is_null() && !PythonJson::ToSimpleValue(itemJson, item)) {
                throw std::runtime_error("unsupported value in a list");
            }
            result.append(item);
        }
        return result;
    }

#ifndef STANDALONE_MODE
    // The Inspector only edits lists of assets. The annotation tells what an empty list is for.
    bool IsAssetList(const py::list& list, const std::string& annotatedClass) {
        if (annotatedClass == "int" || annotatedClass == "float" || annotatedClass == "bool" || annotatedClass == "str") return false;

        for (auto item : list) {
            if (!item.is_none() && !py::hasattr(item, "asset_id")) return false;
        }
        return true;
    }

    // The items after the removed one move up
    void RemoveMissingItem(MissingItems& missingItems, size_t removedIndex) {
        MissingItems shifted;
        for (const auto& [index, reference] : missingItems) {
            if (index != removedIndex) shifted[index > removedIndex ? index - 1 : index] = reference;
        }
        missingItems = std::move(shifted);
    }

    std::string GetMissingLabel(const nlohmann::json& reference) {
        return "(missing) " + reference.value("assetId", "");
    }
#endif
}

#ifndef STANDALONE_MODE
void ScriptableObject::OnInspector() {
    char nameBuffer[256];
    strncpy(nameBuffer, name.c_str(), sizeof(nameBuffer));
    if (ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer))) {
        name = nameBuffer;
    }

    char idBuffer[256];
    strncpy(idBuffer, assetId.c_str(), sizeof(idBuffer));
    if (ImGui::InputText("Asset ID", idBuffer, sizeof(idBuffer))) {
        assetId = idBuffer;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Python Custom Properties");
    ImGui::Spacing();

    try {
        py::object pyInstance = py::cast(this);
        if (!py::hasattr(pyInstance, "__dict__")) return;
        
        py::dict attributes = pyInstance.attr("__dict__");

        // --- Fetch Type Annotations ---
        py::dict annotations;
        if (py::hasattr(pyInstance.attr("__class__"), "__annotations__")) {
            annotations = pyInstance.attr("__class__").attr("__annotations__");
        }

        // --- Metadata Extraction ---
        std::map<std::string, std::string> tooltips;
        if (py::hasattr(pyInstance, "__tooltips__")) {
            try { py::dict pyTooltips = pyInstance.attr("__tooltips__");
                  for (auto item : pyTooltips) tooltips[py::str(item.first)] = py::str(item.second); } catch (...) {}
        }

        std::map<std::string, std::pair<float, float>> ranges;
        if (py::hasattr(pyInstance, "__ranges__")) {
            try { py::dict pyRanges = pyInstance.attr("__ranges__");
                  for (auto item : pyRanges) {
                      py::tuple limits = py::cast<py::tuple>(item.second);
                      if (py::len(limits) == 2) ranges[py::str(item.first)] = { limits[0].cast<float>(), limits[1].cast<float>() };
                  }
            } catch (...) {}
        }

        std::vector<std::string> multilineVars;
        if (py::hasattr(pyInstance, "__multiline__")) {
            try { py::list pyMultiline = pyInstance.attr("__multiline__");
                  for (auto item : pyMultiline) multilineVars.push_back(py::str(item)); } catch (...) {}
        }

        std::vector<std::string> readonlyVars;
        if (py::hasattr(pyInstance, "__readonly__")) {
            try { py::list pyReadonly = pyInstance.attr("__readonly__");
                  for (auto item : pyReadonly) readonlyVars.push_back(py::str(item)); } catch (...) {}
        }

        std::vector<std::string> actionMethods;
        if (py::hasattr(pyInstance, "__actions__")) {
            try { py::list pyActions = pyInstance.attr("__actions__");
                  for (auto item : pyActions) actionMethods.push_back(py::str(item)); } catch (...) {}
        }

        // --- Helper Lambda for Drawing ---
        auto DrawPythonVariable = [&](const std::string& key, py::object value) {
            bool isReadonly = std::find(readonlyVars.begin(), readonlyVars.end(), key) != readonlyVars.end();
            if (isReadonly) ImGui::BeginDisabled();

            py::object cls = value.attr("__class__");
            
            // 1. Universal Type Inference from Annotations
            std::string expectedClass = "";
            bool expectsAsset = false;
            
            if (annotations.contains(key.c_str())) {
                std::string annStr = py::str(annotations[key.c_str()]);
                
                std::string classPrefix = "<class '";
                if (annStr.find(classPrefix) == 0) {
                    annStr = annStr.substr(classPrefix.length());
                    if (!annStr.empty() && annStr.back() == '>') annStr.pop_back();
                    if (!annStr.empty() && annStr.back() == '\'') annStr.pop_back();
                }

                // Clean union syntax (Python 3.10+)
                size_t pipePos = annStr.find('|');
                if (pipePos != std::string::npos) annStr = annStr.substr(0, pipePos);

                // Clean bracket syntax (list[X] or Optional[X])
                size_t startPos = annStr.find('[');
                size_t endPos = annStr.find(']');
                if (startPos != std::string::npos && endPos != std::string::npos) {
                    annStr = annStr.substr(startPos + 1, endPos - startPos - 1);
                }

                // Trim
                annStr.erase(0, annStr.find_first_not_of(" \t"));
                annStr.erase(annStr.find_last_not_of(" \t") + 1);

                // Remove module prefix
                size_t dotPos = annStr.find_last_of('.');
                if (dotPos != std::string::npos) annStr = annStr.substr(dotPos + 1);

                expectedClass = annStr;

                if (expectedClass != "int" && expectedClass != "float" && expectedClass != "bool" && expectedClass != "str" && expectedClass != "NoneType" && expectedClass != "list") {
                    expectsAsset = true;
                }
            }

            // Fallback for runtime asset detection if annotations are missing
            if (!expectsAsset && !value.is_none() && py::hasattr(value, "asset_id")) {
                expectsAsset = true;
                expectedClass = py::str(cls.attr("__name__"));
            }

            // Same thing for a reference that could not be loaded: its value is None
            if (!expectsAsset && value.is_none() && m_missingReferences.contains(key)) {
                expectsAsset = true;
                expectedClass = "ScriptableObject";
            }

            // 2. Enums
            if (py::hasattr(cls, "__members__")) {
                std::string currentName = py::str(value.attr("name"));
                if (ImGui::BeginCombo(key.c_str(), currentName.c_str())) {
                    py::dict members = cls.attr("__members__");
                    for (auto item : members) {
                        std::string memberName = py::str(item.first);
                        bool isSelected = (currentName == memberName);
                        if (ImGui::Selectable(memberName.c_str(), isSelected)) {
                            pyInstance.attr(key.c_str()) = item.second;
                        }
                        if (isSelected) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }
            // Lists of simple values are saved, but not editable here
            else if (py::isinstance<py::list>(value) && !IsAssetList(value.cast<py::list>(), expectedClass)) {
                ImGui::TextDisabled("%s : [list]", key.c_str());
            }
            // 3. Lists of Assets
            else if (py::isinstance<py::list>(value)) {
                py::list pyList = value.cast<py::list>();
                MissingItems& missingItems = m_missingListItems[key];
                
                std::string headerLabel = key + " (" + expectedClass + " [" + std::to_string(py::len(pyList)) + "])";
                
                if (ImGui::TreeNodeEx(headerLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                    
                    if (ImGui::Button(("Add Item##" + key).c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                        pyList.append(py::none());
                    }

                    std::vector<int> toRemove;

                    for (size_t i = 0; i < py::len(pyList); ++i) {
                        ImGui::PushID((key + "_" + std::to_string(i)).c_str());
                        
                        py::object listItem = pyList[i];
                        std::string displayStr = "None";
                        if (!listItem.is_none() && py::hasattr(listItem, "name")) {
                            displayStr = py::str(listItem.attr("name"));
                        } else if (listItem.is_none() && missingItems.contains(i)) {
                            displayStr = GetMissingLabel(missingItems.at(i));
                        }

                        // Align the remove button to the right
                        float buttonWidth = 30.0f;
                        float inputWidth = ImGui::GetContentRegionAvail().x - buttonWidth - ImGui::GetStyle().ItemSpacing.x;

                        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.15f, 0.25f, 0.35f, 1.0f));
                        ImGui::PushItemWidth(inputWidth);
                        ImGui::InputText("##DropZone", displayStr.data(), displayStr.size(), ImGuiInputTextFlags_ReadOnly);
                        ImGui::PopItemWidth();
                        ImGui::PopStyleColor();

                        if (ImGui::BeginDragDropTarget()) {
                            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM")) {
                                std::string droppedPath = (const char*)payload->Data;
                                if (droppedPath.find(".asset") != std::string::npos) {
                                    try {
                                        py::object loadedAsset = DataManager::LoadAsset(droppedPath);
                                        if (!loadedAsset.is_none()) {
                                            std::string droppedClass = py::str(loadedAsset.attr("__class__").attr("__name__"));
                                            if (droppedClass == expectedClass || expectedClass.empty() || expectedClass == "ScriptableObject") {
                                                pyList[i] = loadedAsset;
                                                missingItems.erase(i);
                                            }
                                        }
                                    } catch (...) {}
                                }
                            }
                            ImGui::EndDragDropTarget();
                        }

                        ImGui::SameLine();
                        if (ImGui::Button("-", ImVec2(buttonWidth, 0))) {
                            toRemove.push_back(i);
                        }

                        ImGui::PopID();
                    }

                    // Remove backwards to avoid index shifting issues
                    for (auto it = toRemove.rbegin(); it != toRemove.rend(); ++it) {
                        pyList.attr("pop")(*it);
                        RemoveMissingItem(missingItems, *it);
                    }

                    ImGui::TreePop();
                }
            }
            // 4. Single Asset Drag & Drop Zone
            else if (expectsAsset) {
                std::string displayStr = "None";
                if (!value.is_none() && py::hasattr(value, "name")) {
                    displayStr = py::str(value.attr("name"));
                } else if (value.is_none() && m_missingReferences.contains(key)) {
                    displayStr = GetMissingLabel(m_missingReferences.at(key));
                }

                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.15f, 0.25f, 0.35f, 1.0f));
                ImGui::InputText((key + " (" + expectedClass + ")").c_str(), displayStr.data(), displayStr.size(), ImGuiInputTextFlags_ReadOnly);
                ImGui::PopStyleColor();

                if (ImGui::BeginDragDropTarget()) {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM")) {
                        std::string droppedPath = (const char*)payload->Data;
                        
                        if (droppedPath.find(".asset") != std::string::npos) {
                            try {
                                py::object loadedAsset = DataManager::LoadAsset(droppedPath);
                                
                                if (!loadedAsset.is_none()) {
                                    std::string droppedClass = py::str(loadedAsset.attr("__class__").attr("__name__"));
                                    
                                    if (droppedClass == expectedClass || expectedClass.empty() || expectedClass == "ScriptableObject") {
                                        pyInstance.attr(key.c_str()) = loadedAsset;
                                        m_missingReferences.erase(key);
                                    }
                                }
                            } catch (...) {}
                        }
                    }
                    ImGui::EndDragDropTarget();
                }
            }
            // 5. Floats
            else if (py::isinstance<py::float_>(value)) {
                float v = value.cast<float>();
                float min = 0.0f, max = 0.0f;
                bool hasRange = ranges.contains(key);
                if (hasRange) { min = ranges.at(key).first; max = ranges.at(key).second; }
                
                if (ImGui::DragFloat(key.c_str(), &v, 0.1f, min, max)) {
                    if (hasRange) v = std::clamp(v, min, max);
                    pyInstance.attr(key.c_str()) = v;
                }
            }
            // 6. Booleans
            else if (py::isinstance<py::bool_>(value)) {
                bool v = value.cast<bool>();
                if (ImGui::Checkbox(key.c_str(), &v)) pyInstance.attr(key.c_str()) = v;
            }
            // 7. Integers
            else if (py::isinstance<py::int_>(value) && !PythonJson::IsEditableInt(value)) {
                const std::string number = py::str(value);
                ImGui::TextDisabled("%s : %s (too large to edit here)", key.c_str(), number.c_str());
            }
            else if (py::isinstance<py::int_>(value)) {
                int v = value.cast<int>();
                int min = 0, max = 0;
                bool hasRange = ranges.contains(key);
                if (hasRange) { min = static_cast<int>(ranges.at(key).first); max = static_cast<int>(ranges.at(key).second); }

                if (ImGui::DragInt(key.c_str(), &v, 1.0f, min, max)) {
                    if (hasRange) v = std::clamp(v, min, max);
                    pyInstance.attr(key.c_str()) = v;
                }
            }
            // 8. Strings
            else if (py::isinstance<py::str>(value)) {
                std::string v = value.cast<std::string>();
                char buffer[2048];
                strncpy(buffer, v.c_str(), sizeof(buffer));
                buffer[sizeof(buffer) - 1] = '\0';

                bool isMultiline = std::find(multilineVars.begin(), multilineVars.end(), key) != multilineVars.end();

                if (isMultiline) {
                    if (ImGui::InputTextMultiline(key.c_str(), buffer, sizeof(buffer), ImVec2(0, ImGui::GetTextLineHeight() * 4.2f))) {
                        pyInstance.attr(key.c_str()) = std::string(buffer);
                    }
                } else {
                    if (ImGui::InputText(key.c_str(), buffer, sizeof(buffer))) pyInstance.attr(key.c_str()) = std::string(buffer);
                }
            } else {
                std::string typeName = py::str(py::type::handle_of(value).attr("__name__"));
                ImGui::TextDisabled("%s : [%s]", key.c_str(), typeName.c_str());
            }

            if (tooltips.contains(key) && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
                ImGui::TextUnformatted(tooltips.at(key).c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }

            if (isReadonly) ImGui::EndDisabled();
        };

        // --- Categories Logic ---
        std::map<std::string, std::vector<std::string>> categories;
        std::vector<std::string> categorizedVars;

        if (py::hasattr(pyInstance, "__categories__")) {
            try { py::dict pyCategories = pyInstance.attr("__categories__");
                  for (auto item : pyCategories) {
                      std::string catName = py::str(item.first);
                      py::list varsList = py::cast<py::list>(item.second);
                      for (auto var : varsList) {
                          std::string varName = py::str(var);
                          categories[catName].push_back(varName);
                          categorizedVars.push_back(varName);
                      }
                  }
            } catch (...) {}
        }

        for (const auto& [catName, vars] : categories) {
            if (ImGui::TreeNodeEx(catName.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                for (const auto& varName : vars) {
                    if (attributes.contains(varName.c_str())) {
                        py::object varValue = py::reinterpret_borrow<py::object>(attributes[varName.c_str()]);
                        DrawPythonVariable(varName, varValue);
                    } else {
                        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Warning: '%s' not found", varName.c_str());
                    }
                }
                ImGui::TreePop();
            }
        }

        bool hasUncategorized = false;
        for (auto item : attributes) {
            std::string key = py::str(item.first);
            if (key.rfind("_", 0) == 0 || key == "asset_id" || key == "name") continue;
            if (std::find(categorizedVars.begin(), categorizedVars.end(), key) == categorizedVars.end()) {
                hasUncategorized = true; break;
            }
        }

        if (hasUncategorized && !categories.empty()) { ImGui::Separator(); ImGui::TextDisabled("Uncategorized"); }

        for (auto item : attributes) {
            std::string key = py::str(item.first);
            if (key.rfind("_", 0) == 0 || key == "asset_id" || key == "name") continue;
            if (std::find(categorizedVars.begin(), categorizedVars.end(), key) == categorizedVars.end()) {
                py::object value = py::reinterpret_borrow<py::object>(item.second);
                DrawPythonVariable(key, value);
            }
        }

        if (!actionMethods.empty()) {
            ImGui::Separator(); ImGui::TextDisabled("Asset Actions");
            for (const auto& methodName : actionMethods) {
                if (ImGui::Button(methodName.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                    try { if (py::hasattr(pyInstance, methodName.c_str())) pyInstance.attr(methodName.c_str())(); }
                    catch (const py::error_already_set& e) { std::cerr << "Action Error:\n" << e.what() << std::endl; }
                }
            }
        }

    } 
    catch (const std::exception& e) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Python Introspection Error:");
        ImGui::TextWrapped("%s", e.what());
    }
}
#endif

nlohmann::json ScriptableObject::Serialize() const {
    nlohmann::json j;
    j["assetId"] = assetId;
    j["name"] = name;
    j["scriptName"] = scriptName;
    j["className"] = className;

    nlohmann::json properties = nlohmann::json::object();

    py::object pyInstance = py::cast(this);
    py::dict attributes = pyInstance.attr("__dict__");

    for (auto item : attributes) {
        const std::string key = py::str(item.first);
        if (key.rfind("_", 0) == 0 || key == "asset_id" || key == "name") continue;

        // One try per variable: a failure must not lose the next ones
        try {
            py::object value = py::reinterpret_borrow<py::object>(item.second);

            if (value.is_none()) {
                const auto missing = m_missingReferences.find(key);
                if (missing != m_missingReferences.end()) properties[key] = missing->second;
            } else if (py::isinstance<py::list>(value)) {
                const auto missing = m_missingListItems.find(key);
                properties[key] = ListToJson(value.cast<py::list>(), missing != m_missingListItems.end() ? missing->second : MissingItems{});
            } else if (IsAsset(value)) {
                const nlohmann::json reference = ReferenceToJson(value);
                if (!reference.is_null()) properties[key] = reference;
            } else if (PythonJson::IsEnumValue(value)) {
                properties[key] = py::str(value.attr("name")).cast<std::string>();
            } else {
                nlohmann::json valueJson;
                if (PythonJson::FromSimpleValue(value, valueJson)) properties[key] = valueJson;
            }
        } catch (const std::exception& e) {
            std::cerr << "[ScriptableObject] " << className << ": variable '" << key << "' is not saved:\n" << e.what() << std::endl;
        }
    }

    j["properties"] = properties;
    return j;
}

void ScriptableObject::Deserialize(const nlohmann::json& j) {
    if (j.contains("assetId")) assetId = j["assetId"].get<std::string>();
    if (j.contains("name")) name = j["name"].get<std::string>();
    if (j.contains("scriptName")) scriptName = j["scriptName"].get<std::string>();
    if (j.contains("className")) className = j["className"].get<std::string>();

    m_missingReferences.clear();
    m_missingListItems.clear();

    if (!j.contains("properties")) return;

    py::object pyInstance = py::cast(this);

    for (const auto& el : j["properties"].items()) {
        const std::string& key = el.key();
        const nlohmann::json& saved = el.value();

        // The variable was removed from the script since the last save
        if (!py::hasattr(pyInstance, key.c_str())) {
            std::cout << "[ScriptableObject] " << className << " has no variable '" << key << "' anymore, its value is dropped." << std::endl;
            continue;
        }

        // One try per variable: a failure must not lose the next ones
        try {
            if (saved.is_array()) {
                pyInstance.attr(key.c_str()) = JsonToList(saved, m_missingListItems[key]);
            } else if (IsReference(saved)) {
                py::object asset = LoadReference(saved);
                if (asset.is_none()) m_missingReferences[key] = saved;
                pyInstance.attr(key.c_str()) = asset;
            } else {
                // The current value tells if the saved string is the name of an enum member
                py::object currentValue = pyInstance.attr(key.c_str());
                py::object value;

                if (saved.is_string() && PythonJson::IsEnumValue(currentValue)) {
                    pyInstance.attr(key.c_str()) = currentValue.attr("__class__").attr(saved.get<std::string>().c_str());
                } else if (PythonJson::ToSimpleValue(saved, value)) {
                    pyInstance.attr(key.c_str()) = value;
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[ScriptableObject] " << className << ": failed to restore variable '" << key << "':\n" << e.what() << std::endl;
        }
    }
}
