# Building Foxvoid Engine

CMake fetches every library at a pinned commit (see `CMakeLists.txt`).
The tools below are **not** managed by CMake: these are the versions the
engine is known to build with.

| Tool | Version | Used for |
|---|---|---|
| CMake | 3.20 minimum (tested with 3.31) | all targets |
| Python (desktop) | 3.14, system install | editor and Linux standalone |
| Emscripten SDK | 5.0.7, cloned in `vendor/emsdk` | Web export |
| Android NDK | system install, found through `ANDROID_NDK_HOME` | Android export |
| MinGW-w64 | `x86_64-w64-mingw32-gcc` from the distribution | Windows export |

Embedded Python versions for exports:

- Windows and Web: Python 3.11.9 (downloaded by CMake)
- Android: Python 3.10 (BeeWare support package 3.10-b2, downloaded by the editor)

## Python discovery on desktop

CMake uses the first `python3` it finds. With pyenv or a virtualenv in the
`PATH`, the interpreter and the libraries can come from two different
installs. To force the system Python:

    cmake -B build -DPython3_EXECUTABLE=/usr/bin/python3.14
    