# Foxvoid Engine

![C++20](https://img.shields.io/badge/C++-20-blue.svg)
![Raylib](https://img.shields.io/badge/Raylib-5.5-black.svg)
![Python](https://img.shields.io/badge/Python-3.x-yellow.svg)
![License](https://img.shields.io/badge/License-Zlib-green.svg)

**Foxvoid Engine** is a lightweight, data-driven 2D game engine built with **C++20** and **raylib**, featuring an integrated **Dear ImGui editor** and a **Python scripting** layer. Designed for rapid prototyping and indie game development, it pairs native engine systems with flexible gameplay scripting.

---

## Key Features

* **Component-based GameObject hierarchy:** Scenes hold GameObjects organized in parent/child hierarchies, each one carrying modular components.
* **Integrated Editor:** Fully featured visual workspace built with Dear ImGui. Includes a Scene View, Hierarchy Panel (with drag-and-drop), Inspector, Tile Palette, and a Performance Profiler.
* **Undo/Redo Command History:** A non-destructive workflow in the editor using the Command pattern for safe experimentation.
* **Python Scripting:** Write gameplay logic in Python via `pybind11`. Scripts directly access the engine's components, physics, audio, and rendering systems.
* **2D Physics & Raycasting:** Custom physics engine based on the Separating Axis Theorem (SAT), with rectangle, polygon, circle and capsule colliders, kinematic/dynamic rigidbodies, collision normals, and line-of-sight raycasting.
* **Tilemaps & Animation:** Built-in tools for drawing multi-layered physics-enabled tile worlds and managing sprite sheet animations via `Animator2d`.
* **UI & Audio Subsystems:** Create interactive HUDs with `Button` and `TextRenderer`, and manage SFX/Music through the `AudioSource` component.
* **Data-Driven:** Scenes and Prefabs are fully serialized to JSON, making version control and content management effortless.

## Showcase

![Editor Screenshot](docs/images/editor_preview.png)

---

## Python Scripting API

### Gameplay in Python, engine systems in C++

**Gameplay is written in Python. C++ is reserved for engine systems** (rendering, physics, audio, editor). A game never needs a new C++ class: when a script hits a limit, the answer is a new engine system exposed to Python.

Foxvoid exposes a Python API with `.pyi` type hints for IDE autocompletion. You can attach logic, handle inputs, cast rays, and play sounds.

### Available Native Components
* **Transform / Physics:** `Transform2d`, `RigidBody2d`, `RectCollider`, `PolygonCollider`, `CircleCollider`, `CapsuleCollider`
* **Rendering:** `SpriteRenderer`, `SpriteSheetRenderer`, `ShapeRenderer`, `TextRenderer`, `Camera2d`
* **Animation / Level:** `Animation2d`, `Animator2d`, `TileMap`
* **UI / Audio:** `Button`, `AudioSource`

### "Hello World" Player Controller
Here is an example of a Python script interacting with the engine's Input, Physics, and Audio systems:

```python
from foxvoid import *
from typing import Optional

class PlayerController(Component):
    def __init__(self):
        super().__init__()
        self.speed = 400.0
        self.jump_force = -700.0
        
        self._rb: Optional[RigidBody2d] = None
        self._audio: Optional[AudioSource] = None

    def start(self):
        # Cache native C++ components
        self._rb = self.game_object.get_component(RigidBody2d)
        self._audio = self.game_object.get_component(AudioSource)
        
        if self._audio:
            self._audio.load_sfx("jump", "assets/sounds/jump.wav")

    def update(self, delta_time: float):
        if not self._rb: return

        # Horizontal Movement
        if Input.is_action_down("walk_right"):
            self._rb.velocity.x = self.speed
        elif Input.is_action_down("walk_left"):
            self._rb.velocity.x = -self.speed
        else:
            self._rb.velocity.x = 0.0

        # Jumping & Audio
        if Input.is_action_pressed("jump") and self._rb.is_grounded:
            self._rb.velocity.y = self.jump_force
            if self._audio:
                self._audio.play_sfx("jump")
```

## Architecture Overview

The codebase separates the engine core loop, editor tools, and runtime subsystems:

```
src/
├── audio/      # SFX and Music management (AudioSource)
├── core/       # Engine loop, AssetManager, AssetRegistry (.pak), EventBus, GameStateManager
├── editor/     # ImGui panels, undo/redo commands, platform exporters
├── graphics/   # Camera2d, renderers (Sprite, SpriteSheet, Shape, TileMap), animation, particles
├── input/      # InputManager (actions), virtual mouse
├── math/       # Transform2d
├── network/    # Asynchronous HTTP client
├── physics/    # SAT physics engine, colliders, rigidbodies, raycasting
├── scene/      # Scene, GameObject, Component, ComponentRegistry
├── scripting/  # pybind11 bindings, ScriptEngine, ScriptComponent
└── ui/         # Screen-space HUD (RectTransform, containers, controls)
```

## Getting Started

### Prerequisites

To build Foxvoid Engine, you will need:
- **CMake** 3.20 or newer
- A C++20 compiler (GCC or Clang)
- **Python 3** with development headers (tested with Python 3.14)
- On Linux, the X11, OpenGL and ALSA development packages. On Ubuntu:
  `sudo apt-get install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev libasound2-dev python3-dev`
- *Dependencies fetched automatically by CMake*: raylib, pybind11, Dear ImGui, rlImGui, ImGuizmo, ImGuiColorTextEdit, nlohmann/json, Portable File Dialogs.

Exact tool versions and the export toolchains are listed in [docs/building.md](docs/building.md).

### Platform support

Linux is the only desktop platform built and tested by the CI. Native builds on Windows and macOS are **not tested** and may not work.

From Linux, games can be exported to Linux, Windows (MinGW cross-compilation), the Web (Emscripten) and Android. See [docs/building.md](docs/building.md).

### Building from Source (Linux)

```bash
git clone https://github.com/foxvoid-studio/FoxvoidEngine.git
cd FoxvoidEngine
cmake -B build
cmake --build build -j
```

### Running

Run the editor **from the repository root**: the engine uses the working directory as its root to find its own assets (fonts, export templates).

```bash
./build/FoxvoidEngine
```

The runtime alone (`FoxvoidStandalone`) runs a project from that project's folder, because asset paths are relative to the working directory:

```bash
cd tests/smoke
../../build/FoxvoidStandalone .
```

## License

This project is licensed under the zlib License - see the [LICENSE](LICENSE) file for details.
