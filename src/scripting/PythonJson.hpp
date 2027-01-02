#pragma once

#include <nlohmann/json.hpp>
#include <pybind11/pybind11.h>

namespace py = pybind11;

// Conversions between simple Python values and JSON, shared by the scripts and the ScriptableObjects
namespace PythonJson {
    bool IsEnumValue(const py::object& value);

    // Booleans, numbers and strings only: returns false for any other type.
    // Throws when an integer does not fit in 64 bits, because JSON would round it.
    bool FromSimpleValue(const py::object& value, nlohmann::json& result);

    // Returns false when the JSON value is not a boolean, a number or a string
    bool ToSimpleValue(const nlohmann::json& j, py::object& result);

#ifndef STANDALONE_MODE
    // The integer fields of the Inspector are limited to 32 bits
    bool IsEditableInt(const py::object& value);
#endif
}
