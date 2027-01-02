#include "PythonJson.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
    nlohmann::json IntToJson(const py::object& value) {
        int overflow = 0;
        const long long signedValue = PyLong_AsLongLongAndOverflow(value.ptr(), &overflow);
        if (overflow == 0) return static_cast<int64_t>(signedValue);

        if (overflow > 0) {
            const unsigned long long unsignedValue = PyLong_AsUnsignedLongLong(value.ptr());
            if (!PyErr_Occurred()) return static_cast<uint64_t>(unsignedValue);
            PyErr_Clear();
        }

        throw std::runtime_error("an integer must fit in 64 bits");
    }
}

bool PythonJson::IsEnumValue(const py::object& value) {
    return py::hasattr(value.attr("__class__"), "__members__");
}

bool PythonJson::FromSimpleValue(const py::object& value, nlohmann::json& result) {
    // bool before int: a Python bool is also an int
    if (py::isinstance<py::bool_>(value)) result = value.cast<bool>();
    else if (py::isinstance<py::float_>(value)) result = value.cast<double>();
    else if (py::isinstance<py::int_>(value)) result = IntToJson(value);
    else if (py::isinstance<py::str>(value)) result = value.cast<std::string>();
    else return false;
    return true;
}

bool PythonJson::ToSimpleValue(const nlohmann::json& j, py::object& result) {
    if (j.is_boolean()) result = py::cast(j.get<bool>());
    else if (j.is_number_float()) result = py::cast(j.get<double>());
    else if (j.is_number_unsigned()) result = py::cast(j.get<uint64_t>());
    else if (j.is_number_integer()) result = py::cast(j.get<int64_t>());
    else if (j.is_string()) result = py::cast(j.get<std::string>());
    else return false;
    return true;
}

#ifndef STANDALONE_MODE
bool PythonJson::IsEditableInt(const py::object& value) {
    int overflow = 0;
    const long long number = PyLong_AsLongLongAndOverflow(value.ptr(), &overflow);
    return overflow == 0
        && number >= std::numeric_limits<int>::min()
        && number <= std::numeric_limits<int>::max();
}
#endif
