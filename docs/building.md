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
| MinGW-w64 | `x86_64-w64-mingw32-gcc` from the distribution (tested with GCC 13 and 15) | Windows export |

Embedded Python versions for exports:

- Windows and Web: Python 3.11.9 (downloaded by CMake)
- Android: Python 3.10 (BeeWare support package 3.10-b2, downloaded by the editor)

## Build types

Without `CMAKE_BUILD_TYPE`, CMake uses `RelWithDebInfo`: optimized, with debug
symbols, but **without asserts**. To enable the asserts (engine, ImGui,
pybind11, json), use a separate Debug folder:

    cmake -B build-debug -DCMAKE_BUILD_TYPE=Debug
    cmake --build build-debug -j

The editor exporters always build in `Release`.

## Python discovery on desktop

CMake uses the first `python3` it finds. With pyenv or a virtualenv in the
`PATH`, the interpreter and the libraries can come from two different
installs. To force the system Python:

    cmake -B build -DPython3_EXECUTABLE=/usr/bin/python3.14


## Smoke test

`tests/smoke/` is a minimal project used by the CI (`.github/workflows/ci.yml`).
The CI runs it twice: from the project folder, then packed into a `data.pak`
like an exported game. It also builds the Web target with that `data.pak`, and
runs the Windows target with it under Wine.
The Standalone loads it, runs its Python script, executes a fixed number of
frames and quits. Run it from the project folder, because asset paths are
relative to the working directory:

    cmake --build build -j
    cd tests/smoke
    ../../build/FoxvoidStandalone . --frames 120

The test passes when the exit code is 0 and the output contains `[SmokeTest] OK`.
On a machine without a display, prefix the command with `xvfb-run -a`.

`--frames N` stops the main loop after N frames. In that mode, any Python
error raised by a script (load, `start`, `update`, callbacks) makes the exit
code non-zero. Setting `FOXVOID_SMOKE_FAIL=1` makes the smoke script fail on
purpose: the CI uses it to check that a failing script turns the run red.


## Python stub check

`tests/stubs/` compares the real `foxvoid` module with `foxvoid/__init__.pyi`.
The CI runs it after each build. Run it after any change to the bindings:

    cmake --build build -j
    cd tests/stubs
    ../../build/FoxvoidStandalone . --frames 5

It passes when the exit code is 0 and the output contains `[StubCheck] OK`.
Otherwise, each `[StubCheck]` line describes one difference: a class, function,
attribute or enum value that exists on one side only, a different base class,
a read-only mismatch, or different parameters. Give every parameter a name with
`py::arg`, the same as in the stubs.

Types are **not** compared: check them by hand.


## Physics test

`tests/physics/` makes a rectangle, a circle and a capsule jump, fall and run
against solid tiles, and checks the raycasts. The CI runs it after each build.
Run it after any change to `src/physics/` or to the solid tiles of `TileMap`:

    cmake --build build -j
    cd tests/physics
    ../../build/FoxvoidStandalone . --frames 180

It passes when the exit code is 0 and the output contains `[PhysicsTest] OK`.


## Packing a project

`FoxvoidPacker` (built with the desktop targets) writes a `data.pak` without the
editor. It reads the UUIDs from the `.meta` files and fails if one is missing:
open the project once in the editor to generate them.

    ./build/FoxvoidPacker tests/smoke /tmp/smoke-pak/data.pak

Run without a project argument, the Standalone loads the `data.pak` of the
current folder, as an exported game does:

    cd /tmp/smoke-pak
    ../path/to/build/FoxvoidStandalone --frames 120


## Web build without the editor

The Web link preloads `data.pak` from the build folder, so pack a project
into it before building:

    source vendor/emsdk/emsdk_env.sh
    emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release -DPLATFORM=Web
    ./build/FoxvoidPacker tests/smoke build-web/data.pak
    cmake --build build-web --target FoxvoidStandalone


## Windows build without the editor

From Linux, with MinGW-w64:

    cmake -B build-windows -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/mingw-toolchain.cmake"
    cmake --build build-windows --target FoxvoidStandalone -j
    ./build/FoxvoidPacker tests/smoke build-windows/data.pak

The CI runs the result under Wine, from a folder that only contains the files
listed below:

    cd build-windows
    xvfb-run -a wine FoxvoidStandalone.exe --frames 120 2>&1 | tee /tmp/smoke-windows.log

Keep the pipe: under Wine, Python does not start when the output is redirected
to a file. Wine has its own version of some system DLLs, so also test a release
on a real Windows.


## Files of a Windows export

The player does not need Python. The export folder is also the CMake build
folder: ship only these files, and keep them together.

| File | Content |
|---|---|
| `<Project_Name>.exe` | the game |
| `data.pak` | the game assets |
| `python311.dll`, `vcruntime140.dll`, `vcruntime140_1.dll` | Python runtime |
| `python311._pth` | tells Python where its standard library is |
| `python/` | standard library, native modules and Python license |

Python ignores the environment variables and the registry of the player's PC.
The `site` module is not loaded: in scripts, use `sys.exit()` instead of `exit()`.

`pip`, `setuptools`, `ensurepip`, `venv`, `lib2to3`, `distutils` and `pydoc_data`
are not shipped.
