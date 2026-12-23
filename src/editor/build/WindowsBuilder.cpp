#include "WindowsBuilder.hpp"
#include "Build.hpp"
#include <filesystem>

bool WindowsBuilder::Configure(const std::string& buildDir, const std::string& engineRoot) {
    std::string cmakeConfigCmd = "cmake -S \"" + engineRoot + "\" -B \"" + buildDir + "\" -DCMAKE_BUILD_TYPE=Release";

#if defined(__linux__) || defined(__APPLE__)
    // HOST is Unix, TARGET is Windows -> We MUST cross-compile using MinGW
    // CMakeLists.txt downloads the Windows Python itself (headers, .lib and DLLs)
    Build::LogMessage("Host is Unix. Cross-compiling for Windows using MinGW...");

    cmakeConfigCmd += " -DCMAKE_TOOLCHAIN_FILE=\"" + engineRoot + "/cmake/mingw-toolchain.cmake\"";
    cmakeConfigCmd += " -DPYBIND11_FINDPYTHON=OFF";

#elif defined(_WIN32)
    // HOST is Windows, TARGET is Windows -> Native Compilation
    Build::LogMessage("Host is Windows. Using native compilation...");
    // Native Windows compilation will use the system's Python installation via CMake's FindPython3.
#endif

    return Build::ExecuteCommandWithOutput(cmakeConfigCmd, 0, 20) == 0;
}

bool WindowsBuilder::Compile(const std::string& buildDir) {
    std::string cmakeBuildCmd = "cmake --build \"" + buildDir + "\" --target FoxvoidStandalone --config Release";
    return Build::ExecuteCommandWithOutput(cmakeBuildCmd, 20, 90) == 0;
}

bool WindowsBuilder::CopyDependencies(const std::filesystem::path& buildDir, const std::string& engineRoot, ScreenOrientation orientation) {
    // Nothing to do here: when cross-compiling, a post-build command in CMakeLists.txt
    // copies the Python DLLs next to the executable.
    return true;
}
