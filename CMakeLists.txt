# Minimum CMake version required
cmake_minimum_required(VERSION 3.20)

# Project name and the languages used (C and CXX for C++)
project(FoxvoidEngine VERSION 1.0.0 LANGUAGES C CXX)

# Force modern C++ (C++20) for clean and modern syntax
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Default build type for single-config generators (Makefiles, Ninja).
# Must stay before the first FetchContent: raylib overwrites an empty CMAKE_BUILD_TYPE.
# RelWithDebInfo defines NDEBUG: use -DCMAKE_BUILD_TYPE=Debug to enable the asserts.
get_property(FOXVOID_IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if (NOT FOXVOID_IS_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
    message(STATUS "No build type specified: using RelWithDebInfo")
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release MinSizeRel RelWithDebInfo)
endif()

# =========================================================================
# DEPENDENCY MANAGEMENT (FetchContent)
# =========================================================================
include(FetchContent)

# All git dependencies are pinned to a full commit SHA so that a build from
# scratch always fetches exactly the same sources. Tags can be moved and
# branches move all the time: never use them here.
# To upgrade a dependency, replace the SHA and update the comment next to it.

# Raylib 5.5 (2024-11-18)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        c1ab645ca298a2801097931d1079b10ff7eb9df8
)
FetchContent_MakeAvailable(raylib)

# nlohmann/json v3.11.3 (2023-11-28)
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03
)
FetchContent_MakeAvailable(json)

# --- IMGUI & RLIMGUI (Editor UI) ---
# We unconditionally fetch dependencies to avoid CMake variable scope issues, 
# but we will only build the Editor target on Desktop.

# 1. Dear ImGui, docking branch, v1.93.1-docking + 89 commits (2026-12-16)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        59cd7cafc206d694cc0564d440778af9940ab4be
)
FetchContent_MakeAvailable(imgui)

# 2. rlImGui, Raylib_5_5 + 9 commits (2026-11-09)
FetchContent_Declare(
    rlImGui
    GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
    GIT_TAG        5c17e70e98ae9f50ca94bdcad0e3b3536b46a203
)
set(IMGUI_DIR ${imgui_SOURCE_DIR}) 
FetchContent_MakeAvailable(rlImGui)

# 3. ImGuizmo, 1.10 + 13 commits (2026-11-24)
# Its sources are compiled directly into the editor target: SOURCE_SUBDIR points
# to a folder without CMakeLists.txt so that its own CMake project is not added.
FetchContent_Declare(
    imguizmo
    GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG        5b473bc30438dc128520b90b688745bca85c4a91
    SOURCE_SUBDIR  _foxvoid_no_cmake
)
FetchContent_MakeAvailable(imguizmo)

# 4. ImGuiColorTextEdit (2025-11-24), no CMake project: sources only
FetchContent_Declare(
    imgui_color_text_edit
    GIT_REPOSITORY https://github.com/BalazsJako/ImGuiColorTextEdit.git
    GIT_TAG        ca2f9f1462e3b60e56351bc466acda448c5ea50d
)
FetchContent_MakeAvailable(imgui_color_text_edit)

# Portable File Dialogs, 0.1.0 + 68 commits (2025-03-21)
FetchContent_Declare(
    pfd
    GIT_REPOSITORY https://github.com/samhocevar/portable-file-dialogs.git
    GIT_TAG        c12ea8c9a727f5320a2b4570aee863bbede2a204
)
FetchContent_MakeAvailable(pfd)

# --- PYTHON & PYBIND11 SETUP ---

if (CMAKE_CROSSCOMPILING AND WIN32)
    message(STATUS "Cross-compiling for Windows: Fetching Windows Python 3.11 from GitHub...")
    
    FetchContent_Declare(
        python_win_deps
        URL "https://github.com/foxvoid-studio/FoxvoidEngine/releases/download/dependencies-v1/python_win.zip"
        # A release asset can be replaced: the hash pins its exact content
        URL_HASH SHA256=88154d9d3065e470f87c201d67ea779696d4f6de1304d75a2c3e7181972a8dd4
    )
    FetchContent_MakeAvailable(python_win_deps)
    
    # On pointe maintenant vers le dossier téléchargé par CMake (python_win_deps_SOURCE_DIR)
    set(Python3_INCLUDE_DIRS "${python_win_deps_SOURCE_DIR}/tools/include")
    set(Python3_LIBRARIES "${python_win_deps_SOURCE_DIR}/tools/libs/python311.lib")
    
    set(Python3_FOUND TRUE)
    set(Python3_Development_FOUND TRUE)
    set(Python3_Interpreter_FOUND TRUE)
    set(Python3_Development.Module_FOUND TRUE)
    set(Python3_Development.Embed_FOUND TRUE)
    
    find_program(Python3_EXECUTABLE NAMES python3 python REQUIRED)

    if(NOT TARGET Python3::Python)
        add_library(Python3::Python UNKNOWN IMPORTED)
        set_target_properties(Python3::Python PROPERTIES
            IMPORTED_LOCATION "${Python3_LIBRARIES}"
            INTERFACE_INCLUDE_DIRECTORIES "${Python3_INCLUDE_DIRS}"
        )
    endif()
    if(NOT TARGET Python3::Module)
        add_library(Python3::Module ALIAS Python3::Python)
    endif()
    if(NOT TARGET Python3::Embed)
        add_library(Python3::Embed ALIAS Python3::Python)
    endif()

elseif (ANDROID)
    message(STATUS "Cross-compiling for Android: Using BeeWare Python 3.10")
    
    set(Python3_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/vendor/python_android/include/python3.10")
    set(Python3_LIBRARIES "${CMAKE_SOURCE_DIR}/vendor/python_android/libs/arm64-v8a/libpython3.10.so")
    
    set(Python3_FOUND TRUE)
    set(Python3_Development_FOUND TRUE)
    set(Python3_Interpreter_FOUND TRUE)
    set(Python3_Development.Module_FOUND TRUE)
    set(Python3_Development.Embed_FOUND TRUE)
    
    find_program(Python3_EXECUTABLE NAMES python3 python REQUIRED)

    if(NOT TARGET Python3::Python)
        add_library(Python3::Python UNKNOWN IMPORTED)
        set_target_properties(Python3::Python PROPERTIES
            IMPORTED_LOCATION "${Python3_LIBRARIES}"
            INTERFACE_INCLUDE_DIRECTORIES "${Python3_INCLUDE_DIRS}"
        )
    endif()
    if(NOT TARGET Python3::Module)
        add_library(Python3::Module ALIAS Python3::Python)
    endif()
    if(NOT TARGET Python3::Embed)
        add_library(Python3::Embed ALIAS Python3::Python)
    endif()

elseif (EMSCRIPTEN)
    message(STATUS "Cross-compiling for Web (Wasm): Fetching custom Python 3.11 from GitHub...")
    
    FetchContent_Declare(
        python_wasm_deps
        URL "https://github.com/foxvoid-studio/FoxvoidEngine/releases/download/dependencies-v1/python_wasm.zip"
        # A release asset can be replaced: the hash pins its exact content
        URL_HASH SHA256=2e10a55592b5e2431e26cbb40455071dff9682020524e1bfaa31414916ce7513
    )
    FetchContent_MakeAvailable(python_wasm_deps)
    
    # Point directly to our freshly downloaded Wasm Python static library
    set(Python3_INCLUDE_DIRS "${python_wasm_deps_SOURCE_DIR}/include")
    set(Python3_LIBRARIES "${python_wasm_deps_SOURCE_DIR}/lib/libpython3.11.a")
    
    set(Python3_FOUND TRUE)
    set(Python3_Development_FOUND TRUE)
    set(Python3_Interpreter_FOUND TRUE)
    set(Python3_Development.Module_FOUND TRUE)
    set(Python3_Development.Embed_FOUND TRUE)
    
    find_program(Python3_EXECUTABLE NAMES python3 python REQUIRED)

    if(NOT TARGET Python3::Python)
        add_library(Python3::Python UNKNOWN IMPORTED)
        set_target_properties(Python3::Python PROPERTIES
            IMPORTED_LOCATION "${Python3_LIBRARIES}"
            INTERFACE_INCLUDE_DIRECTORIES "${Python3_INCLUDE_DIRS}"
        )
    endif()
    if(NOT TARGET Python3::Module)
        add_library(Python3::Module ALIAS Python3::Python)
    endif()
    if(NOT TARGET Python3::Embed)
        add_library(Python3::Embed ALIAS Python3::Python)
    endif()

else()
    find_package(Python3 COMPONENTS Interpreter Development Development.Embed REQUIRED)
endif()

# 2. pybind11 v3.1.0 (2026-08-06)
FetchContent_Declare(
    pybind11
    GIT_REPOSITORY https://github.com/pybind/pybind11.git
    GIT_TAG        97bf890db679505a14dfe547a5e77bb2bd05dc90
)
# Always use the Python3 selected above. When this option is OFF, pybind11 searches
# for Python on its own and picks the headers of the host when cross-compiling.
# FORCE also fixes the build folders that still have OFF in their cache.
set(PYBIND11_FINDPYTHON ON CACHE BOOL "Use the Python3 selected by the engine" FORCE)
FetchContent_MakeAvailable(pybind11)

# =========================================================================
# SOURCE FILES EXPLICIT GATHERING
# =========================================================================

file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS 
    "src/audio/*.cpp"
    "src/core/*.cpp"
    "src/input/*.cpp"
    "src/graphics/*.cpp"
    "src/ui/*.cpp"
    "src/physics/*.cpp"
    "src/math/*.cpp"
    "src/scripting/*.cpp"
    "src/scene/*.cpp"
    "src/network/*.cpp"
    "src/main.cpp"
)

# --- PYTHON STUBS ---
# foxvoid/__init__.pyi is the only source of the Python stubs. Its bytes are embedded
# in a generated .cpp file, so that the engine can write them into game projects.
set(FOXVOID_PYI_FILE "${CMAKE_SOURCE_DIR}/foxvoid/__init__.pyi")
set(FOXVOID_STUBS_SOURCE "${CMAKE_BINARY_DIR}/generated/PythonStubs.cpp")

# Editing the .pyi file runs CMake again on the next build
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FOXVOID_PYI_FILE}")

file(READ "${FOXVOID_PYI_FILE}" FOXVOID_PYI_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "'\\\\x\\1'," FOXVOID_PYI_BYTES "${FOXVOID_PYI_HEX}")
configure_file(cmake/PythonStubs.cpp.in "${FOXVOID_STUBS_SOURCE}" @ONLY)

list(APPEND ENGINE_SOURCES "${FOXVOID_STUBS_SOURCE}")

if (NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
endif()

# =========================================================================
# EDITOR BUILD TARGET (FoxvoidEngine) - Desktop Only
# =========================================================================
# We DO NOT compile the Editor on Android or WebAssembly
if (NOT ANDROID AND NOT EMSCRIPTEN)
    file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS "src/editor/*.cpp")

    set(IMGUI_SOURCES
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${rlimgui_SOURCE_DIR}/rlImGui.cpp
        ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp
        ${imgui_color_text_edit_SOURCE_DIR}/TextEditor.cpp
    )

    add_executable(FoxvoidEngine ${ENGINE_SOURCES} ${EDITOR_SOURCES} ${IMGUI_SOURCES})

    target_link_libraries(FoxvoidEngine PRIVATE 
        raylib 
        nlohmann_json::nlohmann_json 
        pybind11::embed
        Threads::Threads
    )

    target_include_directories(FoxvoidEngine PRIVATE 
        src
        ${imgui_SOURCE_DIR}
        ${rlimgui_SOURCE_DIR}
        ${imguizmo_SOURCE_DIR}/src
        ${pfd_SOURCE_DIR}
        ${imgui_color_text_edit_SOURCE_DIR}
    )

    # Our LoadEditorFonts callback already merges fa-solid-900.ttf into the editor font:
    # stop rlImGui from merging its own embedded copy of Font Awesome on top of it
    target_compile_definitions(FoxvoidEngine PRIVATE NO_FONT_AWESOME)
endif()


# =========================================================================
# ASSET PACKER (FoxvoidPacker) - Native Desktop Only
# =========================================================================
# Command line tool that builds a data.pak from a project folder without the
# editor. The CI uses it to run the packed path and to link the Web build.
if (NOT ANDROID AND NOT EMSCRIPTEN AND NOT CMAKE_CROSSCOMPILING)
    add_executable(FoxvoidPacker
        tools/packer/main.cpp
        src/core/assets/PakWriter.cpp
    )
    target_link_libraries(FoxvoidPacker PRIVATE nlohmann_json::nlohmann_json)
    target_include_directories(FoxvoidPacker PRIVATE src)
endif()

# =========================================================================
# STANDALONE BUILD TARGET (FoxvoidStandalone)
# =========================================================================

if (ANDROID)
    set(ANDROID_NATIVE_APP_GLUE "${CMAKE_SOURCE_DIR}/vendor/android_ndk/sources/android/native_app_glue")
    add_library(FoxvoidStandalone SHARED ${ENGINE_SOURCES} "${ANDROID_NATIVE_APP_GLUE}/android_native_app_glue.c")
    target_include_directories(FoxvoidStandalone PRIVATE "${ANDROID_NATIVE_APP_GLUE}")
    target_link_libraries(FoxvoidStandalone PRIVATE android log EGL GLESv2)
else()
    # Desktop & Web
    add_executable(FoxvoidStandalone ${ENGINE_SOURCES})
endif()

target_link_libraries(FoxvoidStandalone PRIVATE 
    raylib 
    nlohmann_json::nlohmann_json 
    pybind11::embed
)

if (NOT EMSCRIPTEN)
    target_link_libraries(FoxvoidStandalone PRIVATE Threads::Threads)
    if(WIN32)
        target_link_libraries(FoxvoidStandalone PRIVATE wsock32 ws2_32)
    endif()
endif()

target_include_directories(FoxvoidStandalone PRIVATE src)

if (CMAKE_CROSSCOMPILING AND WIN32)
    target_link_options(FoxvoidStandalone PRIVATE -static -static-libgcc -static-libstdc++)

    # The game must run on a PC without Python, so the whole runtime is shipped with it:
    # - the DLLs and python311._pth, next to the executable
    # - the standard library (zip) and its native modules, in python/
    # Everything comes from the archive pinned above, and a missing file fails the build.
    set(PYTHON_WIN_DIR "${python_win_deps_SOURCE_DIR}/tools")
    set(PYTHON_GAME_DIR "$<TARGET_FILE_DIR:FoxvoidStandalone>/python")

    # Packaging and development tools are useless in a game
    file(GLOB PYTHON_WIN_STDLIB RELATIVE "${PYTHON_WIN_DIR}/Lib" "${PYTHON_WIN_DIR}/Lib/*")
    list(REMOVE_ITEM PYTHON_WIN_STDLIB
        distutils ensurepip lib2to3 pydoc_data site-packages venv
    )
    file(GLOB PYTHON_WIN_MODULES "${PYTHON_WIN_DIR}/DLLs/*.pyd" "${PYTHON_WIN_DIR}/DLLs/*.dll")

    add_custom_command(TARGET FoxvoidStandalone POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PYTHON_WIN_DIR}/python311.dll"
            "${PYTHON_WIN_DIR}/vcruntime140.dll"
            "${PYTHON_WIN_DIR}/vcruntime140_1.dll"
            "${CMAKE_SOURCE_DIR}/cmake/python311._pth"
            "$<TARGET_FILE_DIR:FoxvoidStandalone>"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PYTHON_GAME_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${PYTHON_WIN_MODULES}
            "${PYTHON_WIN_DIR}/LICENSE.txt"
            "${PYTHON_GAME_DIR}"
        COMMAND ${CMAKE_COMMAND} -E tar cf "${PYTHON_GAME_DIR}/python311.zip" --format=zip
            ${PYTHON_WIN_STDLIB}
        # The paths stored in the zip are relative to this folder
        WORKING_DIRECTORY "${PYTHON_WIN_DIR}/Lib"
        COMMENT "Copying the Python runtime and its standard library"
        VERBATIM
    )
endif()

# WebAssembly Specific Linker Flags
if (EMSCRIPTEN)
    # Output an HTML file containing the WebGL Canvas context
    set_target_properties(FoxvoidStandalone PROPERTIES SUFFIX ".html")

    # The game assets are preloaded at link time. data.pak is written into the build
    # folder by the editor exporter or by FoxvoidPacker. Declaring it as a link
    # dependency relinks the game when only the assets change, and gives a clear
    # "missing data.pak" error instead of an emcc failure.
    set(FOXVOID_WEB_PAK "${CMAKE_BINARY_DIR}/data.pak")
    set_property(TARGET FoxvoidStandalone APPEND PROPERTY LINK_DEPENDS "${FOXVOID_WEB_PAK}")

    target_link_libraries(FoxvoidStandalone PRIVATE 
        "${python_wasm_deps_SOURCE_DIR}/lib/libmpdec.a"
        "${python_wasm_deps_SOURCE_DIR}/lib/libexpat.a"
    )

    target_link_options(FoxvoidStandalone PRIVATE 
        "-sUSE_GLFW=3"
        "-sUSE_ZLIB=1"                           
        "-sASYNCIFY=1"                           
        "-sALLOW_MEMORY_GROWTH=1"                
        "-sFORCE_FILESYSTEM=1"   
        "-sFETCH=1"            
        
        "-sDISABLE_EXCEPTION_CATCHING=0"
        "-sEXCEPTION_DEBUG=1"
        
        "-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,getValue,setValue,HEAPF32,HEAP8,HEAPU8"
        "-sEXPORTED_FUNCTIONS=_main,_malloc,_free"
        
        "SHELL:-s ERROR_ON_UNDEFINED_SYMBOLS=0"
        "SHELL:-s WARN_ON_UNDEFINED_SYMBOLS=0"
        "LINKER:--allow-undefined"

        "SHELL:--shell-file \"${CMAKE_SOURCE_DIR}/web/web_shell.html\""
        
        # Inject the Python Standard Library into the VFS at the path /lib/python3.11
        "SHELL:--preload-file \"${python_wasm_deps_SOURCE_DIR}/lib/python3.11@/lib/python3.11\""
        
        # Inject our Game Assets (data.pak) into the VFS right next to the executable
        "SHELL:--preload-file \"${FOXVOID_WEB_PAK}@/data.pak\""
    )
endif()

# Define a macro so the C++ code knows it's running in Standalone mode
target_compile_definitions(FoxvoidStandalone PRIVATE STANDALONE_MODE)
