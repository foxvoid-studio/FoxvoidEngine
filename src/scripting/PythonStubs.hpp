#pragma once

#include <string_view>

// Content of foxvoid/__init__.pyi, embedded at build time (see CMakeLists.txt).
// Whenever you update your Pybind11 bindings, update the .pyi file: it is the only source.
extern const std::string_view FOXVOID_PYI_CONTENT;
