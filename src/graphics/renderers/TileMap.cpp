#include "TileMap.hpp"
#include "math/Transform2d.hpp"
#include "scene/GameObject.hpp"
#include "graphics/Graphics.hpp"
#include "core/assets/AssetRegistry.hpp"
#include "core/utils/Base64.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <queue>
#include <utility>

#ifndef STANDALONE_MODE
#include "editor/EditorUI.hpp"
#include <imgui.h>
#endif

namespace {
    // A tile ID is stored as a 32-bit integer, least significant byte first on every platform
    constexpr size_t BYTES_PER_TILE = 4;

    // Encodes a layer as one Base64 string per row, so that painting an area
    // only changes the matching lines of the scene file
    nlohmann::json EncodeRows(const std::vector<int>& data, int width, int height) {
        nlohmann::json rows = nlohmann::json::array();

        for (int y = 0; y < height; ++y) {
            std::vector<uint8_t> bytes;
            bytes.reserve(width * BYTES_PER_TILE);

            for (int x = 0; x < width; ++x) {
                uint32_t tile = static_cast<uint32_t>(data[static_cast<size_t>(y) * width + x]);
                for (size_t i = 0; i < BYTES_PER_TILE; ++i) {
                    bytes.push_back(static_cast<uint8_t>((tile >> (8 * i)) & 0xFF));
                }
            }
            rows.push_back(Base64::Encode(bytes));
        }
        return rows;
    }

    // Reads the rows written by EncodeRows. Returns false, without changing the data,
    // if they are invalid or do not match the size of the grid.
    bool DecodeRows(const nlohmann::json& rows, int width, int height, std::vector<int>& data) {
        if (!rows.is_array() || rows.size() != static_cast<size_t>(height)) return false;

        std::vector<int> decoded;
        decoded.reserve(static_cast<size_t>(width) * height);

        for (const auto& row : rows) {
            if (!row.is_string()) return false;

            auto bytes = Base64::Decode(row.get<std::string>());
            if (!bytes || bytes->size() != width * BYTES_PER_TILE) return false;

            for (size_t offset = 0; offset < bytes->size(); offset += BYTES_PER_TILE) {
                uint32_t tile = 0;
                for (size_t i = 0; i < BYTES_PER_TILE; ++i) {
                    tile |= static_cast<uint32_t>((*bytes)[offset + i]) << (8 * i);
                }
                decoded.push_back(static_cast<int>(tile));
            }
        }

        data = std::move(decoded);
        return true;
    }

    // Reads a tileset entry of the scene file, without loading its texture.
    // Returns false if the entry is invalid.
    bool ReadTileset(const nlohmann::json& j, Tileset& tileset) {
        if (!j.is_object() || !j.contains("uuid") || !j.contains("name") || !j.contains("tileCount")) return false;
        if (!j["uuid"].is_number_unsigned() || !j["name"].is_string() || !j["tileCount"].is_number_integer()) return false;

        int tileCount = j["tileCount"].get<int>();
        if (tileCount < 0) return false;

        tileset.uuid = UUID(j["uuid"].get<uint64_t>());
        tileset.name = j["name"].get<std::string>();
        tileset.tileCount = tileCount;
        return true;
    }

    // World space box of a cell. A negative tile size (scale) gives a box with a positive size too.
    Rectangle GetCellRect(Vector2 position, float tileWidth, float tileHeight, int x, int y) {
        float x1 = position.x + x * tileWidth;
        float y1 = position.y + y * tileHeight;
        return {
            tileWidth < 0.0f ? x1 + tileWidth : x1,
            tileHeight < 0.0f ? y1 + tileHeight : y1,
            std::abs(tileWidth),
            std::abs(tileHeight)
        };
    }

    // Cells of one axis, both ends included. Empty if last < first.
    struct CellRange {
        int first;
        int last;
    };

    // Finds the cells whose origin is between two positions, relative to the map. A negative tile size swaps them.
    CellRange GetCellRange(float from, float to, float tileSize, int cellCount) {
        const float a = from / tileSize;
        const float b = to / tileSize;

        // Clamp before the conversion to int: the map can be very far from the camera.
        // fmin and fmax also turn an invalid position (NaN) into an empty range.
        const float first = std::fmin(std::fmax(std::floor(std::fmin(a, b)), 0.0f), (float)cellCount);
        const float last = std::fmin(std::fmax(std::ceil(std::fmax(a, b)), -1.0f), (float)(cellCount - 1));
        return { static_cast<int>(first), static_cast<int>(last) };
    }
}

TileMap::TileMap()
    : tileSize { 32.0f, 32.0f }, tileSpacing(0), gridWidth(10), gridHeight(10)
{
    // By default, create a single base layer
    AddLayer("Background");
}

TileMap::~TileMap() {
    ClearTilesets();
}

void TileMap::ClearTilesets() {
    for (auto& ts : m_tilesets) {
        if (ts.texture.id != 0) {
            UnloadTexture(ts.texture);
        }
    }
    m_tilesets.clear();
}

std::string TileMap::GetName() const {
    return "Tile Map";
}

void TileMap::AddTileset(UUID uuid) {
    if (uuid == 0) return;

    // Prevent adding the exact same tileset twice
    for (const auto& existingTs : m_tilesets) {
        if (existingTs.uuid == uuid) return;
    }

    Tileset ts;
    ts.uuid = uuid;

    // Without its texture, the size of the ID range of a new tileset is unknown
    if (!LoadTilesetTexture(ts)) {
        std::cerr << "[TileMap] Could not load tileset (UUID " << (uint64_t)uuid << "), it was not added" << std::endl;
        return;
    }

    AppendTileset(std::move(ts));
}

bool TileMap::LoadTilesetTexture(Tileset& tileset) const {
    int stepX = (int)tileSize.x + tileSpacing;
    int stepY = (int)tileSize.y + tileSpacing;
    if (stepX <= 0 || stepY <= 0) return false;

    if (tileset.texture.id == 0) {
        std::string path = AssetRegistry::GetPathForUUID(tileset.uuid).string();
        if (path.empty()) return false;

        Texture2D loaded = Graphics::LoadTextureFiltered(path);
        if (loaded.id == 0) return false;

        tileset.texture = loaded;
        tileset.name = std::filesystem::path(path).stem().string();
    }

    // Cache the grid dimensions of this specific texture
    const Texture2D& tex = tileset.texture;
    tileset.columns = (tex.width + tileSpacing) / stepX;
    int rows = (tex.height + tileSpacing) / stepY;
    tileset.tileCount = tileset.columns * rows;
    return true;
}

void TileMap::AppendTileset(Tileset tileset) {
    // Calculate the Global ID offset for this tileset
    if (m_tilesets.empty()) {
        tileset.firstTileID = 0;
    } else {
        const auto& lastTs = m_tilesets.back();
        tileset.firstTileID = lastTs.firstTileID + lastTs.tileCount;
    }

    m_tilesets.push_back(std::move(tileset));
}

void TileMap::AddTileset(const std::string& path) {
    if (path.empty()) return;
    
    // Resolve the path to a UUID and call the main method
    UUID assetId = AssetRegistry::GetUUIDForPath(path);
    AddTileset(assetId);
}

void TileMap::Render() {
    if (m_tilesets.empty() || m_layers.empty() || !owner) return;

    auto transform = owner->GetComponent<Transform2d>();
    if (!transform) return;

    int stepX = (int)tileSize.x + tileSpacing;
    int stepY = (int)tileSize.y + tileSpacing;
    if (stepX <= 0 || stepY <= 0) return;

    const Vector2 position = transform->GetGlobalPosition();
    const float tileWidth = tileSize.x * transform->scale.x;
    const float tileHeight = tileSize.y * transform->scale.y;
    if (tileWidth == 0.0f || tileHeight == 0.0f) return;

    const float dstWidth = std::ceil(tileWidth);
    const float dstHeight = std::ceil(tileHeight);

    // Each tile rotates around its own origin, and the grid itself does not rotate.
    // Find how far a drawn tile extends from its origin. Raylib ignores the sign of the size.
    const float cosR = std::cos(transform->rotation * DEG2RAD);
    const float sinR = std::sin(transform->rotation * DEG2RAD);
    const Vector2 right = { std::abs(dstWidth) * cosR, std::abs(dstWidth) * sinR };
    const Vector2 down = { -std::abs(dstHeight) * sinR, std::abs(dstHeight) * cosR };
    const auto [minX, maxX] = std::minmax({ 0.0f, right.x, down.x, right.x + down.x });
    const auto [minY, maxY] = std::minmax({ 0.0f, right.y, down.y, right.y + down.y });

    // Only go through the cells that the camera can see: the cost does not depend on the size of the map.
    // The margin of one unit covers the rounding of the positions below.
    const Rectangle view = Graphics::GetVisibleWorldArea();
    const CellRange columns = GetCellRange(
        view.x - position.x - maxX - 1.0f, view.x + view.width - position.x - minX + 1.0f, tileWidth, gridWidth);
    const CellRange rows = GetCellRange(
        view.y - position.y - maxY - 1.0f, view.y + view.height - position.y - minY + 1.0f, tileHeight, gridHeight);

    // Loop through all layers from bottom to top
    for (const auto& layer : m_layers) {
        if (!layer.isVisible) continue;

        // OPTIMIZATION: Group Draw Calls by Texture!
        // We iterate over the tilesets FIRST. Raylib will auto-batch all DrawTexturePro 
        // calls into a single OpenGL draw call as long as the texture doesn't change.
        for (const auto& tileset : m_tilesets) {
            if (tileset.texture.id == 0 || tileset.columns <= 0) continue;

            for (int y = rows.first; y <= rows.last; ++y) {
                for (int x = columns.first; x <= columns.last; ++x) {
                    int index = y * gridWidth + x;
                    if (index >= layer.data.size()) continue;
                    
                    int globalID = layer.data[index];
                    
                    // Skip empty tiles OR tiles that don't belong to the CURRENT tileset
                    if (globalID < tileset.firstTileID || globalID >= tileset.firstTileID + tileset.tileCount) {
                        continue; 
                    }

                    // Convert Global ID back to Local ID for this specific texture
                    int localID = globalID - tileset.firstTileID;

                    float srcX = (float)((localID % tileset.columns) * stepX);
                    float srcY = (float)((localID / tileset.columns) * stepY);

                    Rectangle srcRec = { srcX, srcY, tileSize.x, tileSize.y };

                    float dstX = std::round(position.x + x * tileWidth);
                    float dstY = std::round(position.y + y * tileHeight);

                    Rectangle dstRec = { dstX, dstY, dstWidth, dstHeight };
                    Vector2 origin = { 0.0f, 0.0f };

                    DrawTexturePro(tileset.texture, srcRec, dstRec, origin, transform->rotation, WHITE);
                }
            }
        }
    }
}

#ifndef STANDALONE_MODE
void TileMap::OnInspector() {
    // Grid setup
    if (ImGui::CollapsingHeader("Map Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
        EditorUI::Checkbox("Show Tile Grid", &showGrid, this);
        
        EditorUI::DragFloat2("Tile Size", &tileSize.x, 1.0f, this, 1.0f, 256.0f);
        EditorUI::DragInt("Tile Spacing", &tileSpacing, 1, this, 0, 64);

        // Grid width
        // Static variable to hold the temporary value while the user is dragging the mouse.
        // This prevents the map from resizing (and destroying data) 60 times a second.
        static int tempWidth = gridWidth;
        
        // Draw the interactive UI element using the temporary variable
        ImGui::DragInt("Grid Width", &tempWidth, 1, 1, 1000);
        
        // Trigger the heavy map resize ONLY when the mouse click is released (or Enter is pressed)
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            if (tempWidth != gridWidth) {
                // Save the current state before modifying it for the Undo/Redo history
                nlohmann::json initialState = Serialize();
                
                ResizeMap(tempWidth, gridHeight);
                
                // Commit the action to the command history
                CommandHistory::AddCommand(std::make_unique<ModifyComponentCommand>(this, initialState, Serialize()));
            }
        }
        
        // Resynchronize the displayed UI value with the actual map value
        // ONLY if the user is not currently clicking/dragging the widget.
        // This ensures external resizes (like pressing Ctrl+Z) update the slider correctly.
        if (!ImGui::IsItemActive()) {
            tempWidth = gridWidth;
        }

        // Grid height
        static int tempHeight = gridHeight;
        ImGui::DragInt("Grid Height", &tempHeight, 1, 1, 1000);
        
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            if (tempHeight != gridHeight) {
                nlohmann::json initialState = Serialize();
                
                ResizeMap(gridWidth, tempHeight);
                
                CommandHistory::AddCommand(std::make_unique<ModifyComponentCommand>(this, initialState, Serialize()));
            }
        }
        
        if (!ImGui::IsItemActive()) {
            tempHeight = gridHeight;
        }
        
        ImGui::Spacing();
        ImGui::SeparatorText("Tilesets");

        // Display loaded tilesets
        for (size_t i = 0; i < m_tilesets.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const auto& ts = m_tilesets[i];
            
            if (ts.IsMissing()) {
                ImGui::TextColored(ImVec4(0.9f, 0.3f, 0.3f, 1.0f), "%s (missing)", ts.name.c_str());
            } else {
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 0.4f, 1.0f), "%s", ts.name.c_str());
            }
            ImGui::SameLine();
            ImGui::TextDisabled("(IDs: %d - %d)", ts.firstTileID, ts.firstTileID + ts.tileCount - 1);
            
            // To properly remove a tileset in the future, you'd need to shift all subsequent IDs in the layers.
            // For now, displaying them is the priority.
            
            ImGui::PopID();
        }

        ImGui::Spacing();

        // Drop zone for new tilesets
        ImGui::Button("Drop new Tileset Image here", ImVec2(-1, 30));
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM")) {
                std::string droppedPath = (const char*)payload->Data;
                std::filesystem::path fsPath(droppedPath);
                std::string ext = fsPath.extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                
                if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp") {
                    nlohmann::json initialState = Serialize();
                    
                    AddTileset(AssetRegistry::GetUUIDForPath(droppedPath));
                    
                    CommandHistory::AddCommand(std::make_unique<ModifyComponentCommand>(this, initialState, Serialize()));
                }
            }
            ImGui::EndDragDropTarget();
        }
    }

    // Layers management
    if (ImGui::CollapsingHeader("Layers", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button("Add Layer")) {
            nlohmann::json initialState = Serialize();
            AddLayer("Layer " + std::to_string(m_layers.size()));
            CommandHistory::AddCommand(std::make_unique<ModifyComponentCommand>(this, initialState, Serialize()));
        }

        // By index: each command rebuilds m_layers, so a reference would become invalid
        for (size_t i = 0; i < m_layers.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));

            // UI layout for Layer controls
            EditorUI::Checkbox("Vis", &m_layers[i].isVisible, this);
            ImGui::SameLine();

            EditorUI::Checkbox("Solid", &m_layers[i].isSolid, this);
            ImGui::SameLine();
            
            // Allow renaming the layer. The name only changes when the user leaves the field.
            char nameBuffer[256];
            strncpy(nameBuffer, m_layers[i].name.c_str(), sizeof(nameBuffer));
            nameBuffer[sizeof(nameBuffer) - 1] = '\0';
            ImGui::InputText("##name", nameBuffer, sizeof(nameBuffer));

            if (ImGui::IsItemDeactivatedAfterEdit() && m_layers[i].name != nameBuffer) {
                nlohmann::json initialState = Serialize();
                m_layers[i].name = nameBuffer;
                CommandHistory::AddCommand(std::make_unique<ModifyComponentCommand>(this, initialState, Serialize()));
            }
            ImGui::PopID();
        }
    }
}
#endif

void TileMap::AddLayer(const std::string& name) {
    m_layers.emplace_back(name, gridWidth, gridHeight);
}

bool TileMap::IsInBounds(int x, int y) const {
    return (x >= 0 && x < gridWidth && y >= 0 && y < gridHeight);
}

int TileMap::GetTile(int layerIndex, int x, int y) const {
    if (layerIndex < 0 || layerIndex >= m_layers.size() || !IsInBounds(x, y)) return -1;
    
    return m_layers[layerIndex].data[y * gridWidth + x];
}

void TileMap::SetTile(int layerIndex, int x, int y, int tileID) {
    if (layerIndex < 0 || layerIndex >= m_layers.size() || !IsInBounds(x, y)) return;
    
    m_layers[layerIndex].data[y * gridWidth + x] = tileID;
}

void TileMap::FloodFill(int layerIndex, int startX, int startY, int newTileID) {
    if (layerIndex < 0 || layerIndex >= m_layers.size() || !IsInBounds(startX, startY)) return;

    int targetTileID = GetTile(layerIndex, startX, startY);
    
    // Safety check: If the target tile is already the one we want to paint, do nothing.
    // This prevents an infinite loop that would freeze the engine.
    if (targetTileID == newTileID) return;

    // Use a Breadth-First Search (BFS) with a queue to prevent stack overflow on large maps
    std::queue<std::pair<int, int>> q;
    q.push({startX, startY});

    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop();

        // Skip if out of bounds (redundant safety check, but good practice)
        if (!IsInBounds(x, y)) continue;

        if (GetTile(layerIndex, x, y) == targetTileID) {
            SetTile(layerIndex, x, y, newTileID);

            // Queue the 4 neighboring tiles (Up, Down, Left, Right)
            // Diagonals are intentionally ignored for standard bucket fill
            if (IsInBounds(x + 1, y)) q.push({x + 1, y});
            if (IsInBounds(x - 1, y)) q.push({x - 1, y});
            if (IsInBounds(x, y + 1)) q.push({x, y + 1});
            if (IsInBounds(x, y - 1)) q.push({x, y - 1});
        }
    }
}

void TileMap::ResizeMap(int newWidth, int newHeight) {
    if (newWidth <= 0 || newHeight <= 0) return;

    // For every layer, we need to create a new buffer and copy the old data over
    // while respecting the 2D grid layout (we can't just standard resize the 1D vector)
    for (auto& layer : m_layers) {
        std::vector<int> newData(newWidth * newHeight, -1);

        for (int y = 0; y < std::min(gridHeight, newHeight); ++y) {
            for (int x = 0; x < std::min(gridWidth, newWidth); ++x) {
                newData[y * newWidth + x] = layer.data[y * gridWidth + x];
            }
        }
        layer.data = std::move(newData);
    }

    gridWidth = newWidth;
    gridHeight = newHeight;
}

nlohmann::json TileMap::Serialize() const {
    nlohmann::json j;
    j["type"] = "TileMap";
    j["tileSize"] = { tileSize.x, tileSize.y };
    j["tileSpacing"] = tileSpacing;
    j["gridWidth"] = gridWidth;
    j["gridHeight"] = gridHeight;
    j["showGrid"] = showGrid;

    // Save all tilesets. The name and the tile count are used if the texture is missing at the next load.
    nlohmann::json tilesetsArray = nlohmann::json::array();
    for (const auto& ts : m_tilesets) {
        tilesetsArray.push_back({
            {"uuid", (uint64_t)ts.uuid},
            {"name", ts.name},
            {"tileCount", ts.tileCount}
        });
    }
    j["tilesets"] = tilesetsArray;

    nlohmann::json layersArray = nlohmann::json::array();
    for (const auto& layer : m_layers) {
        layersArray.push_back({
            {"name", layer.name},
            {"isVisible", layer.isVisible},
            {"isSolid", layer.isSolid},
            {"data", EncodeRows(layer.data, gridWidth, gridHeight)}
        });
    }
    j["layers"] = layersArray;

    return j;
}

void TileMap::Deserialize(const nlohmann::json& j) {
    if (j.contains("tileSize") && j["tileSize"].is_array() && j["tileSize"].size() == 2) {
        tileSize.x = j["tileSize"][0];
        tileSize.y = j["tileSize"][1];
    } else {
        tileSize.x = 32.0f; tileSize.y = 32.0f;
    }

    tileSpacing = j.value("tileSpacing", 0);
    gridWidth = std::max(1, j.value("gridWidth", 10));
    gridHeight = std::max(1, j.value("gridHeight", 10));
    showGrid = j.value("showGrid", true);
    
    // Undo and redo call this method often: the textures already loaded are used again
    std::vector<Tileset> previousTilesets = std::exchange(m_tilesets, {});

    if (j.contains("tilesets") && j["tilesets"].is_array()) {
        for (const auto& tilesetJson : j["tilesets"]) {
            Tileset ts;
            if (!ReadTileset(tilesetJson, ts)) {
                std::cerr << "[TileMap] Invalid tileset entry ignored: " << tilesetJson.dump() << std::endl;
                continue;
            }

            for (Tileset& previous : previousTilesets) {
                if (previous.uuid == ts.uuid && !previous.IsMissing()) {
                    ts.texture = std::exchange(previous.texture, {0});
                    break;
                }
            }

            // A missing tileset stays in the list with its saved tile count: the IDs of the next ones do not shift
            if (!LoadTilesetTexture(ts)) {
                std::cerr << "[TileMap] Could not load tileset " << ts.name << " (UUID " << (uint64_t)ts.uuid
                          << "), its tiles are kept but not drawn" << std::endl;
            }
            AppendTileset(std::move(ts));
        }
    }

    // Only the textures that are no longer used are left
    for (const Tileset& previous : previousTilesets) {
        if (!previous.IsMissing()) UnloadTexture(previous.texture);
    }

    m_layers.clear();
    if (j.contains("layers")) {
        for (const auto& layerJson : j["layers"]) {
            TileLayer layer(layerJson.value("name", "Layer"), gridWidth, gridHeight);
            layer.isVisible = layerJson.value("isVisible", true);
            layer.isSolid = layerJson.value("isSolid", false);
            
            // An invalid layer stays empty, with the size of the grid
            if (!layerJson.contains("data") || !DecodeRows(layerJson["data"], gridWidth, gridHeight, layer.data)) {
                std::cerr << "[TileMap] Invalid tile data, layer left empty: " << layer.name << std::endl;
            }
            m_layers.push_back(layer);
        }
    }
}

std::vector<int> TileMap::GetLayerData(int layerIndex) const {
    if (layerIndex >= 0 && layerIndex < m_layers.size()) {
        return m_layers[layerIndex].data;
    }
    return {};
}

void TileMap::SetLayerData(int layerIndex, const std::vector<int>& data) {
    if (layerIndex < 0 || layerIndex >= m_layers.size()) return;

    // The size of a layer always matches the grid
    if (data.size() != m_layers[layerIndex].data.size()) return;

    m_layers[layerIndex].data = data;
}

bool TileMap::IsSolidCell(int x, int y) const {
    if (!IsInBounds(x, y)) return false;
    size_t index = static_cast<size_t>(y) * gridWidth + x;

    for (const auto& layer : m_layers) {
        // Safety check: Prevent Buffer Overrun
        if (layer.isSolid && index < layer.data.size() && layer.data[index] >= 0) return true;
    }
    return false;
}

std::vector<Rectangle> TileMap::GetCollisionRects() const {
    std::vector<Rectangle> rects;

    if (!owner) return rects;
    auto transform = owner->GetComponent<Transform2d>();
    if (!transform) return rects;

    Vector2 position = transform->GetGlobalPosition();
    float tileWidth = tileSize.x * transform->scale.x;
    float tileHeight = tileSize.y * transform->scale.y;

    for (int y = 0; y < gridHeight; ++y) {
        for (int x = 0; x < gridWidth; ++x) {
            if (IsSolidCell(x, y)) rects.push_back(GetCellRect(position, tileWidth, tileHeight, x, y));
        }
    }

    return rects;
}

std::vector<SolidTile> TileMap::GetSolidTilesNear(Vector2 min, Vector2 max) const {
    std::vector<SolidTile> tiles;

    if (!owner) return tiles;
    auto transform = owner->GetComponent<Transform2d>();
    if (!transform) return tiles;

    float tileWidth = tileSize.x * transform->scale.x;
    float tileHeight = tileSize.y * transform->scale.y;
    if (tileWidth == 0.0f || tileHeight == 0.0f) return tiles;

    // Convert the box to grid coordinates. A negative scale swaps the bounds.
    Vector2 position = transform->GetGlobalPosition();
    float x1 = (min.x - position.x) / tileWidth;
    float x2 = (max.x - position.x) / tileWidth;
    float y1 = (min.y - position.y) / tileHeight;
    float y2 = (max.y - position.y) / tileHeight;

    // The margin covers the tiles that the object may touch once it is pushed out of another one.
    // Clamp before the conversion to int: the object can be very far from the map.
    int firstX = static_cast<int>(std::clamp(std::floor(std::min(x1, x2)) - 1.0f, 0.0f, (float)gridWidth));
    int firstY = static_cast<int>(std::clamp(std::floor(std::min(y1, y2)) - 1.0f, 0.0f, (float)gridHeight));
    int lastX = static_cast<int>(std::clamp(std::floor(std::max(x1, x2)) + 1.0f, -1.0f, (float)(gridWidth - 1)));
    int lastY = static_cast<int>(std::clamp(std::floor(std::max(y1, y2)) + 1.0f, -1.0f, (float)(gridHeight - 1)));

    // With a negative scale, the next column is on the left and the next row is above
    int rightStep = tileWidth > 0.0f ? 1 : -1;
    int bottomStep = tileHeight > 0.0f ? 1 : -1;

    for (int y = firstY; y <= lastY; ++y) {
        for (int x = firstX; x <= lastX; ++x) {
            if (!IsSolidCell(x, y)) continue;

            SolidTile tile;
            tile.rect = GetCellRect(position, tileWidth, tileHeight, x, y);
            tile.isLeftCovered = IsSolidCell(x - rightStep, y);
            tile.isRightCovered = IsSolidCell(x + rightStep, y);
            tile.isTopCovered = IsSolidCell(x, y - bottomStep);
            tile.isBottomCovered = IsSolidCell(x, y + bottomStep);
            tiles.push_back(tile);
        }
    }

    return tiles;
}

void TileMap::RenderGrid() const {
    if (!showGrid || !owner) return;

    auto transform = owner->GetComponent<Transform2d>();
    if (!transform) return;

    // Calculate dimensions taking scale into account
    float scaledWidth = tileSize.x * transform->scale.x;
    float scaledHeight = tileSize.y * transform->scale.y;
    float totalWidth = gridWidth * scaledWidth;
    float totalHeight = gridHeight * scaledHeight;

    // A nice semi-transparent white for the internal grid
    Color gridColor = { 255, 255, 255, 90 };

    // Draw vertical lines
    auto position = transform->GetGlobalPosition();
    for (int x = 0; x <= gridWidth; ++x) {
        float posX = position.x + (x * scaledWidth);
        DrawLineV(
            { posX, position.y },
            { posX, position.y + totalHeight },
            gridColor
        );
    }

    // Draw horizontal lines
    for (int y = 0; y <= gridHeight; ++y) {
        float posY = position.y + (y * scaledHeight);
        DrawLineV(
            { position.x, posY },
            { position.x + totalWidth, posY },
            gridColor
        );
    }

    // Draw a thicker white border to clearly show the bounds of the TileMap
    DrawRectangleLinesEx(
        { position.x, position.y, totalWidth, totalHeight },
        2.0f, 
        WHITE
    );
}

TileLayer* TileMap::GetLayer(int index) {
    if (index >= 0 && index < m_layers.size()) {
        return &m_layers[index];
    }
    return nullptr;
}

TileLayer* TileMap::GetLayer(const std::string& name) {
    for (auto& layer : m_layers) {
        if (layer.name == name) {
            return &layer;
        }
    }
    return nullptr;
}
