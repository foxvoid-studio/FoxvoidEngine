# Tap Hopper

In this tutorial, you build a one-button game in portrait format. A square falls, each tap makes it jump, and it must pass through the gaps between the obstacles. Then you export the game to Linux, Windows, the Web and Android.

The game only draws rectangles, so there are no images to download.

## 1. Create the project

1. Run the editor. In the **Project Hub**, enter `Tap Hopper` as the project name, choose a directory, then click **Create Project**.
2. Close the editor. The game is in portrait format, and the resolution is set by hand: open `Tap Hopper/project.json` in a text editor and change the `display` section.
3. Run the editor again and click **Tap Hopper** in **Recent Projects**.

```json
"display": {
    "width": 720,
    "height": 1280
}
```

The **Game View** panel is now taller than it is wide.

## 2. Add the "jump" action

A script asks for an action, not for a key. The same action can then answer to a key, a mouse button and a touch screen.

1. Open **Settings > Input Settings**.
2. Type `jump` and click **Add Action**.
3. Click **Add Key**, choose **Space**, then click **Bind**. Do the same for **Mouse Left** and **Touch 1 (Main)**.
4. Click **Save**, then close the window.

## 3. Place the camera

1. In the **Hierarchy** panel, click **+ Add Game Object**. In the **Inspector**, name it `Main Camera`.
2. Click **Add Component** and add a `Transform2d`. Leave its position at `0, 0`.
3. Add a `Camera2d` and choose a dark blue **Background Color**.
4. Open **File > Save Scene as...** and save the scene as `game`.

The camera looks at its own position, so the point `0, 0` is the center of the screen. X goes from -360 to 360, and Y from -640 (top) to 640 (bottom).

## 4. Create the player

Add a Game Object named `Player`, with these components:

| Component | Values |
|---|---|
| `Transform2d` | Position `-180, 0` |
| `ShapeRenderer` | Width `64`, Height `64`, Roundness `0.4`, a yellow color |
| `RectCollider` | Size `56, 56` |
| `RigidBody2d` | Default values |
| `ParticleSystem2d` | **Is Emitting** off, Life Min `0.2`, Life Max `0.6`, Spread `360`, Speed Min `100`, Speed Max `300` |

The collider is a little smaller than the shape: the game feels fairer when a near miss is not a collision.

Now add the script. In the **Project** panel, right-click the `scripts` folder, choose **Create Python Script > Component** and name it `Player`. Double-click it to open it in the code editor, or use the editor of your choice, and replace its content:

```python
from typing import Optional

from foxvoid import *


class Player(Component):
    """Jumps on each tap. Dies on an obstacle or outside the screen."""

    def __init__(self):
        super().__init__()
        self.jump_speed = 520.0
        self.vertical_limit = 640.0

        self._body: Optional[RigidBody2d] = None
        self._transform: Optional[Transform2d] = None
        self._particles: Optional[ParticleSystem2d] = None
        self._started = False
        self._alive = True

    def start(self):
        self._body = self.game_object.get_component(RigidBody2d)
        self._transform = self.game_object.get_component(Transform2d)
        self._particles = self.game_object.get_component(ParticleSystem2d)

        # The player floats until the first tap
        self._body.gravity_scale = 0.0

    def update(self, delta_time: float):
        if not self._alive:
            return

        if Input.is_action_pressed("jump"):
            self.jump()

        if abs(self._transform.position.y) > self.vertical_limit:
            self.die()

    def jump(self):
        if not self._started:
            self._started = True
            self._body.gravity_scale = 1.0
            EventBus.publish_empty("game_started")

        self._body.velocity.y = -self.jump_speed
        self._particles.emit_burst(8)

    def on_collision(self, collision: Collision2D):
        if self._alive:
            self.die()

    def die(self):
        self._alive = False
        self._body.velocity.y = 0.0
        self._body.gravity_scale = 0.0
        self._particles.emit_burst(60)
        EventBus.publish_empty("player_died")
```

Save it. Select the player again, add a `ScriptComponent`, then drag `Player.py` from the **Project** panel onto its **File** field.

Two things to notice:

- Variables without an underscore, such as `jump_speed`, appear in the **Inspector** and are saved in the scene. The others stay private.
- The player does not know who counts the points. It publishes events with `EventBus`, and any script can listen to them.

Click **PLAY** in the **Toolbar**. The square floats, then jumps at each tap in the **Game View**. Click **STOP** when you are done.

## 5. Create the obstacle

An obstacle is a parent that moves, with two children: the top and bottom parts. The gap between them is 380 pixels high.

Create the script `Obstacle`, like the previous one:

```python
from typing import Optional

from foxvoid import *


class Obstacle(Component):
    """Moves to the left, gives one point, then destroys itself."""

    def __init__(self):
        super().__init__()
        self.speed = 240.0
        self.score_x = -180.0
        self.exit_x = -450.0

        self._transform: Optional[Transform2d] = None
        self._passed = False
        self._moving = True

    def start(self):
        self._transform = self.game_object.get_component(Transform2d)
        EventBus.subscribe("player_died", self.on_player_died)

    def fixed_update(self, delta_time: float):
        if not self._moving:
            return

        self._transform.position.x -= self.speed * delta_time

        if not self._passed and self._transform.position.x < self.score_x:
            self._passed = True
            EventBus.publish_empty("obstacle_passed")

        if self._transform.position.x < self.exit_x:
            self.game_object.destroy()

    def on_player_died(self, payload):
        self._moving = False
```

Then build the object:

1. Add a Game Object named `Obstacle`, with a `Transform2d`, a `RigidBody2d` with **Is Kinematic** on, and a `ScriptComponent` with `Obstacle.py`.
2. Right-click it in the **Hierarchy** and choose **Create Empty Child**. Do it twice.
3. Name the children `Top` and `Bottom`, and give them these components:

| Component | Top | Bottom |
|---|---|---|
| `Transform2d` | Position `0, -890` | Position `0, 890` |
| `ShapeRenderer` | Width `110`, Height `1400`, green | The same |
| `RectCollider` | Size `110, 1400`, **Is Trigger** on | The same |

A **trigger** reports a collision without pushing the other object. The kinematic body ignores gravity. The script moves it in `fixed_update`, so the engine can smooth its movement between two physics steps.

The game needs many obstacles, so turn this one into a **prefab**. Right-click `Obstacle` in the **Hierarchy** and choose **Save as Prefab**: the editor writes `assets/prefabs/Obstacle.prefab`. Then right-click it again and choose **Delete Game Object**, because the scene must not contain an obstacle at the beginning.

## 6. Display the score

HUD elements use a `RectTransform` instead of a `Transform2d`. The anchor is a point of the screen, from `0, 0` (top left) to `1, 1` (bottom right). The pivot is the point of the element placed on it.

Add two Game Objects, each with a `RectTransform` and a `TextRenderer`:

| Field | `Score` | `Message` |
|---|---|---|
| Position | `0, 60` | `0, -260` |
| Size | `60, 96` | `330, 150` |
| Anchor | `0.5, 0` | `0.5, 0.5` |
| Pivot | `0.5, 0` | `0.5, 0.5` |
| Text | `0` | `Tap to start` |
| Font Size | `96` | `48` |
| Color | White | White |

## 7. Run the game

Create the script `GameManager`:

```python
import random
from typing import Optional

from foxvoid import *


class GameManager(Component):
    """Creates the obstacles, counts the points and restarts the game."""

    def __init__(self):
        super().__init__()
        self.spawn_interval = 1.7
        self.spawn_x = 450.0
        self.gap_range = 300.0
        self.restart_delay = 0.6

        self._state = "ready"
        self._timer = 0.0
        self._score = 0
        self._score_text: Optional[TextRenderer] = None
        self._message_text: Optional[TextRenderer] = None

    def start(self):
        self._score_text = Scene.find_object_by_name("Score").get_component(TextRenderer)
        self._message_text = Scene.find_object_by_name("Message").get_component(TextRenderer)
        self._score_text.text = "0"
        self._message_text.text = "Tap to start"

        EventBus.subscribe("game_started", self.on_game_started)
        EventBus.subscribe("obstacle_passed", self.on_obstacle_passed)
        EventBus.subscribe("player_died", self.on_player_died)

    def update(self, delta_time: float):
        self._timer += delta_time

        if self._state == "playing" and self._timer >= self.spawn_interval:
            self._timer = 0.0
            self.spawn_obstacle()
        elif self._state == "over" and self._timer >= self.restart_delay:
            if Input.is_action_pressed("jump"):
                SceneManager.load_scene("assets/scenes/game.scene")

    def spawn_obstacle(self):
        obstacle = GameObject.instantiate("assets/prefabs/Obstacle.prefab")
        gap_y = random.uniform(-self.gap_range, self.gap_range)
        obstacle.get_component(Transform2d).position = Vector2(self.spawn_x, gap_y)

    def on_game_started(self, payload):
        self._state = "playing"
        # The first obstacle comes at once
        self._timer = self.spawn_interval
        self._message_text.text = ""

    def on_obstacle_passed(self, payload):
        self._score += 1
        self._score_text.text = str(self._score)

    def on_player_died(self, payload):
        self._state = "over"
        self._timer = 0.0

        # Globals keeps its values when the scene is loaded again
        best = max(self._score, Globals.get_int("best_score"))
        Globals.set_int("best_score", best)
        self._message_text.text = f"Game over\nBest: {best}\nTap to restart"
```

Add a Game Object named `Game Manager` with a `ScriptComponent`, and give it this script. Save with **Ctrl+S** and click **PLAY**. You now have a complete game:

- the first tap starts it, and an obstacle comes every 1.7 seconds;
- each obstacle passed gives one point;
- after a collision, a tap loads the scene again. The best score survives because it is in `Globals`.

To change the difficulty, select `Game Manager` and edit `spawn_interval` or `gap_range` in the **Inspector**.

## 8. Show the Python version

A game exported to another platform uses another version of Python. This small script shows it on screen, and checks that a few modules of the standard library are there. Name it `PlatformCheck`:

```python
import importlib
import sys

from foxvoid import *


class PlatformCheck(Component):
    """Displays the Python version and checks a few modules of the standard library."""

    def start(self):
        lines = [f"Python {sys.version.split()[0]} ({sys.platform})"]

        for name in ("json", "random", "asyncio"):
            try:
                importlib.import_module(name)
                lines.append(f"{name}: OK")
            except Exception as error:
                lines.append(f"{name}: {type(error).__name__}")
                Debug.error(f"{name}: {error}")

        self.game_object.get_component(TextRenderer).text = "\n".join(lines)
```

Add a Game Object named `Platform Check`, with this script and:

| Component | Values |
|---|---|
| `RectTransform` | Position `16, -16`, Size `400, 100`, Anchor `0, 1`, Pivot `0, 1` |
| `TextRenderer` | Font Size `20`, white |

Click **PLAY**: the bottom left corner shows the Python version, then `OK` for each module. Save the scene.

## 9. Export the game

Open **Build > Build Project...**, set **Start Scene** to `assets/scenes/game.scene`, and choose a platform.

**Use a different output directory for each platform**, for example `build_linux` and `build_windows`: a build folder cannot change platform. The tools needed for each one are listed in [Building](../building.md). The first export takes several minutes, because it compiles the whole engine.

| Platform | Result | How to run it |
|---|---|---|
| Linux | `Tap_Hopper` and `data.pak` | Run `./Tap_Hopper` from the output folder |
| Windows | `Tap_Hopper.exe` and the [files to ship with it](../building.md#files-of-a-windows-export) | Copy these files to the PC, then double-click the `.exe` |
| Web | `Tap_Hopper.html` and its `.js`, `.wasm` and `.data` files | Run `python3 -m http.server 8000` in the output folder, then open `http://localhost:8000/Tap_Hopper.html` |
| Android | `Tap_Hopper.apk` | Run `adb install -r Tap_Hopper.apk`, on an ARM64 phone with Android 10 or newer |

For Android, choose **Portrait (Vertical)** as the screen orientation.

## Going further

- Make the game faster as the score goes up: change `speed` on the obstacles that `GameManager` creates.
- Add a sound with an `AudioSource`, and play it from the `obstacle_passed` event.
- Shake the screen when the player dies, with `Camera2d.shake()`.
