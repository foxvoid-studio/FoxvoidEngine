# Platformer

In this tutorial, you build a platformer with two levels. A fox runs, jumps, collects coins and avoids the spikes. The first level scrolls to the right, the second one is a tower to climb. The music and the score continue from one level to the other.

This tutorial goes faster than [Tap Hopper](tap-hopper.md), which explains how to create scripts, actions and prefabs. Start there if you are new to the editor.

## 1. Create the project

1. In the **Project Hub**, create a project named `Platformer`. Keep the default resolution, 1280 × 720.
2. Open **Settings > Input Settings** and add three actions, then click **Save**:

| Action | Keys |
|---|---|
| `left` | Left Arrow, A |
| `right` | Right Arrow, D |
| `jump` | Space, Up Arrow |

Finally, open **Settings > Physics Settings**, set the gravity to `0, 1400` and click **Save**. The jumps are faster than with the default gravity.

## 2. Generate the images and the sounds

A Python script draws the images and composes the sounds, so there is nothing to download. Save it as `make_assets.py` **next to `project.json`**, not in `assets/scripts`: it is a tool, not a part of the game.

```python
"""Draws the images and composes the sounds of the game. Uses the standard library only."""

import math
import random
import struct
import wave
import zlib
from pathlib import Path

ASSETS = Path(__file__).resolve().parent / "assets"
SAMPLE_RATE = 22050

ORANGE, DARK, WHITE = (235, 125, 45), (60, 40, 40), (250, 240, 225)
GREEN, DIRT, DARK_DIRT = (95, 180, 80), (135, 90, 60), (110, 72, 48)
STONE, DARK_STONE, SHADOW = (130, 135, 150), (95, 100, 115), (50, 52, 70)
GOLD, LIGHT_GOLD, RED = (245, 190, 50), (255, 230, 130), (220, 60, 70)


class Image:
    """A small RGBA canvas."""

    def __init__(self, width, height):
        self.width, self.height = width, height
        self.pixels = [[(0, 0, 0, 0)] * width for _ in range(height)]

    def fill(self, is_inside, color):
        """Colors the pixels whose center is inside a shape."""
        for y in range(self.height):
            for x in range(self.width):
                if is_inside(x + 0.5, y + 0.5):
                    self.pixels[y][x] = (*color, 255)

    def rect(self, left, top, width, height, color):
        self.fill(lambda x, y: left <= x < left + width and top <= y < top + height, color)

    def ellipse(self, center_x, center_y, radius_x, radius_y, color):
        self.fill(lambda x, y: ((x - center_x) / radius_x) ** 2 + ((y - center_y) / radius_y) ** 2 <= 1, color)

    def spike(self, left, top, width, height, color):
        """A triangle that points up."""
        middle = left + width / 2
        self.fill(lambda x, y: top <= y < top + height
                  and abs(x - middle) <= (y - top) / height * width / 2, color)

    def paste(self, image, left, top=0):
        for y, row in enumerate(image.pixels):
            self.pixels[top + y][left:left + image.width] = row

    def save(self, name):
        def chunk(kind, data):
            return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

        rows = b"".join(b"\0" + bytes(value for pixel in row for value in pixel) for row in self.pixels)
        header = struct.pack(">IIBBBBB", self.width, self.height, 8, 6, 0, 0, 0)
        path = ASSETS / "textures" / name
        path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                         + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def save_strip(name, frames):
    """Puts the frames of an animation side by side."""
    strip = Image(sum(frame.width for frame in frames), frames[0].height)
    for index, frame in enumerate(frames):
        strip.paste(frame, index * frame.width)
    strip.save(name)


def save_tileset(name, tiles):
    """Puts the tiles side by side, with a gap of 2 pixels. Each tile spreads its edges
    into the gap, so that its neighbor never shows when the camera moves."""
    tileset = Image(len(tiles) * 34 - 2, 32)
    for index, tile in enumerate(tiles):
        left = index * 34
        tileset.paste(tile, left)
        for y in range(32):
            if index > 0:
                tileset.pixels[y][left - 1] = tile.pixels[y][0]
            if index < len(tiles) - 1:
                tileset.pixels[y][left + 32] = tile.pixels[y][31]
    tileset.save(name)


def fox(bounce=0, legs=(0, 0), tail=0):
    """One pose of the player, looking to the right."""
    image = Image(32, 32)
    image.ellipse(6, 20 + bounce + tail, 5, 3, ORANGE)
    image.ellipse(3, 20 + bounce + tail, 2, 2, WHITE)
    for leg_x, move in zip((11, 18), legs):
        image.rect(leg_x + move, 25, 4, 7, DARK)
    image.ellipse(16, 20 + bounce, 8, 7, ORANGE)
    image.ellipse(19, 22 + bounce, 4, 4, WHITE)
    image.spike(13, 2 + bounce, 6, 8, ORANGE)
    image.spike(21, 2 + bounce, 6, 8, ORANGE)
    image.ellipse(20, 12 + bounce, 8, 6, ORANGE)
    image.ellipse(25, 14 + bounce, 4, 3, WHITE)
    image.rect(21, 10 + bounce, 2, 3, DARK)
    image.rect(28, 13 + bounce, 2, 2, DARK)
    return image


def coin(radius_x):
    image = Image(24, 24)
    image.ellipse(12, 12, radius_x, 10, GOLD)
    image.ellipse(12, 12, max(radius_x - 3, 1), 7, LIGHT_GOLD)
    return image


def dirt(has_grass):
    image = Image(32, 32)
    image.rect(0, 0, 32, 32, DIRT)
    for x, y in ((5, 14), (20, 11), (12, 23), (25, 26)):
        image.rect(x, y, 4, 3, DARK_DIRT)
    if has_grass:
        image.rect(0, 0, 32, 6, GREEN)
        for x in range(0, 32, 8):
            image.rect(x, 6, 4, 3, GREEN)
    return image


def bricks(color, joint):
    image = Image(32, 32)
    image.rect(0, 0, 32, 32, color)
    for y, x in ((0, 0), (16, 16)):
        image.rect(0, y, 32, 2, joint)
        image.rect(x, y, 2, 16, joint)
    return image


def cloud():
    image = Image(32, 32)
    for x, y, radius in ((9, 19, 7), (17, 15, 9), (25, 20, 6)):
        image.ellipse(x, y, radius, radius * 0.8, WHITE)
    return image


def bush():
    image = Image(32, 32)
    for x, y, radius in ((8, 25, 7), (17, 21, 10), (26, 26, 6)):
        image.ellipse(x, y, radius, 32 - y, GREEN)
    return image


def flower():
    image = Image(32, 32)
    image.rect(15, 18, 2, 14, GREEN)
    for x, y in ((12, 14), (20, 14), (16, 10), (16, 18)):
        image.ellipse(x, y, 4, 4, RED)
    image.ellipse(16, 14, 3, 3, GOLD)
    return image


def spikes():
    image = Image(64, 16)
    for x in range(0, 64, 16):
        image.spike(x, 0, 16, 16, STONE)
        image.spike(x + 5, 0, 6, 6, WHITE)
    return image


def door():
    image = Image(32, 64)
    image.ellipse(16, 16, 16, 16, DARK_STONE)
    image.rect(0, 16, 32, 48, DARK_STONE)
    image.ellipse(16, 17, 12, 12, DIRT)
    image.rect(4, 17, 24, 47, DIRT)
    image.rect(15, 6, 2, 58, DARK_DIRT)
    image.ellipse(22, 38, 2, 2, GOLD)
    return image


def tone(start, end, duration, volume=0.4):
    """A soft note that slides from one frequency to another, in Hz, and fades out."""
    count = int(duration * SAMPLE_RATE)
    samples, phase = [], 0.0
    for i in range(count):
        progress = i / count
        phase += (start + (end - start) * progress) / SAMPLE_RATE
        value = math.sin(math.tau * phase) + 0.3 * math.sin(3 * math.tau * phase)
        attack = min(1.0, i / 100)
        samples.append(value * volume * attack * (1.0 - progress))
    return samples


def noise(duration, volume=0.3):
    count = int(duration * SAMPLE_RATE)
    return [random.uniform(-volume, volume) * (1.0 - i / count) for i in range(count)]


def music():
    """Four phrases of 4 seconds. Each one is higher than the previous one,
    so that you hear at once if the music starts again."""
    samples = [0.0] * (16 * SAMPLE_RATE)
    melody = (0, 4, 7, 12, 9, 7, 4, 2)
    for beat in range(64):
        phrase = beat // 16
        note = melody[beat % 8] + (0, 2, 5, 7)[phrase]
        notes = [tone(262 * 2 ** (note / 12), 262 * 2 ** (note / 12), 0.24, 0.15)]
        if beat % 4 == 0:
            bass = 131 * 2 ** ((0, 2, 5, 7)[phrase] / 12)
            notes.append(tone(bass, bass, 0.9, 0.25))
        first = beat * SAMPLE_RATE // 4
        for sound in notes:
            for i, value in enumerate(sound[:len(samples) - first]):
                samples[first + i] += value
    return samples


def save_sound(name, samples):
    data = [int(max(-1.0, min(1.0, value)) * 32767) for value in samples]
    with wave.open(str(ASSETS / "audio" / name), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(SAMPLE_RATE)
        file.writeframes(struct.pack(f"<{len(data)}h", *data))


def main():
    # The same seed gives the same files every time
    random.seed(1)
    (ASSETS / "textures").mkdir(parents=True, exist_ok=True)
    (ASSETS / "audio").mkdir(parents=True, exist_ok=True)

    run = [fox(0, (-3, 3)), fox(-1, (0, 0), 1), fox(0, (3, -3)), fox(-1, (0, 0), 1)]
    save_strip("player.png", [fox(), fox(1, tail=1), *run, fox(-1, (-2, 4), 3), fox(0, (-4, 2), -3)])
    save_strip("coin.png", [coin(radius) for radius in (10, 7, 4, 1.5, 4, 7)])
    save_tileset("terrain.png", [dirt(True), dirt(False), bricks(STONE, DARK_STONE), bricks(DARK_STONE, SHADOW)])
    save_tileset("decor.png", [cloud(), bush(), flower(), bricks(SHADOW, (42, 44, 60))])
    spikes().save("spikes.png")
    door().save("door.png")

    save_sound("jump.wav", tone(300, 620, 0.16))
    save_sound("coin.wav", tone(990, 990, 0.07) + tone(1320, 1320, 0.22))
    save_sound("hurt.wav", [a + b for a, b in zip(tone(420, 90, 0.35), noise(0.35))])
    save_sound("goal.wav", tone(523, 523, 0.12) + tone(659, 659, 0.12) + tone(784, 784, 0.4))
    save_sound("music.wav", music())
    print(f"Assets written to {ASSETS}")


if __name__ == "__main__":
    main()
```

Run it once, from the folder of the project:

```bash
python3 make_assets.py
```

The **Project** panel now shows six images in `textures` and five sounds in `audio`.

## 3. Prepare the map

A **TileMap** draws a level with small square images, and its solid layers stop the player.

1. Add a Game Object named `Level`, with a `Transform2d` at `0, 0` and a `TileMap`. The position is the top left corner of the map.
2. Set **Tile Spacing** to `2`. Do it **before** the next step: the images have a gap of 2 pixels between their tiles, and the engine counts the tiles when it loads an image.
3. Set **Grid Width** to `60` and **Grid Height** to `23`.
4. Drag `terrain.png` onto **Drop new Tileset Image here**, then `decor.png`.
5. Under **Layers**, click **Add Layer**. Name this second layer `Ground` and check **Solid**. The first one, `Background`, stays not solid.
6. Open **File > Save Scene as...** and save the scene as `level_1`.

**Note:** **Ctrl+Z** does not undo the changes made under **Layers**, and undoing an older step, such as the size of the grid, can remove the new layer. Save once the layers are ready.

## 4. Paint the first level

Select `Level`. In the **Tile Palette** panel, choose a layer, a tileset and a tile, then paint in the **Scene View**. The **Rectangle** tool is the fastest for the ground and the walls. With a right-click drag, you copy an area and the **Stamp** tool pastes it.

Here is the map. Each character is one tile:

```text
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W..........................................................W
W........................................oo.....o.o........W
W....................o..................WWWW..WWWWW........W
W............o......WWW.....oo..........WWWW...............W
W...................WWW.................WWWW...............W
W..P....o.o.........WWW..o........^^..o.WWWW...^^.......D..W
############...############....#############################
############...############....#############################
############...############....#############################
############...############....#############################
############...############....#############################
```

| Character | Layer | What to paint |
|---|---|---|
| `#` | `Ground` | `terrain`: grass on the top row, dirt below |
| `W` | `Ground` | `terrain`: light bricks |
| `P`, `o`, `^^`, `D` | None | Player, coins, spikes and door: you add them later |

Then add clouds, bushes and flowers from `decor` on the `Background` layer, where you like.

You do not have to copy the map exactly, but keep these limits. The player jumps a little more than 4 tiles high and about 6 tiles far:

- no wall higher than **4 tiles**;
- no hole wider than **5 tiles**.

## 5. Create the player

Add a Game Object named `Player`. Set its **Tag** to `Player` too, because the coins and the door check it. Then add these components:

| Component | Values |
|---|---|
| `Transform2d` | Position `112, 560`, Z-Index `2` |
| `SpriteSheetRenderer` | Texture `player.png`, Columns `8`, Rows `1` |
| `RectCollider` | Size `20, 28`, Offset `0, 2` |
| `RigidBody2d` | Default values |
| `Animator2d` | No animation: the script adds them |
| `ScriptComponent` | `Player.py`, below |

```python
from typing import Optional

from foxvoid import *


class Player(Component):
    """Runs, jumps, and goes back to the start of the level when it is hurt."""

    def __init__(self):
        super().__init__()
        self.speed = 240.0
        self.jump_speed = 620.0
        self.max_fall_speed = 900.0
        self.fall_limit = 900.0
        # A jump still works a little after an edge, and a little before the landing
        self.coyote_time = 0.1
        self.jump_buffer = 0.1

        self._transform: Optional[Transform2d] = None
        self._body: Optional[RigidBody2d] = None
        self._animator: Optional[Animator2d] = None
        self._start_x = 0.0
        self._start_y = 0.0
        self._side = "right"
        self._ground_timer = 0.0
        self._jump_timer = 0.0
        self._is_hurt = False
        self._is_finished = False

    def start(self):
        self._transform = self.game_object.get_component(Transform2d)
        self._body = self.game_object.get_component(RigidBody2d)
        self._animator = self.game_object.get_component(Animator2d)
        self._start_x = self._transform.position.x
        self._start_y = self._transform.position.y

        # The images look to the right: flip them for the left
        for side, flip_x in (("right", False), ("left", True)):
            self._animator.add_animation(f"idle_{side}", [0, 1], 0.4, LoopMode.Loop, flip_x)
            self._animator.add_animation(f"run_{side}", [2, 3, 4, 5], 0.09, LoopMode.Loop, flip_x)
            self._animator.add_animation(f"jump_{side}", [6], 0.1, LoopMode.Loop, flip_x)
            self._animator.add_animation(f"fall_{side}", [7], 0.1, LoopMode.Loop, flip_x)

        EventBus.subscribe("level_completed", self.on_level_completed)

    def update(self, delta_time: float):
        if self._is_hurt or self._transform.position.y > self.fall_limit:
            self.respawn()

        direction = 0
        if not self._is_finished:
            direction = Input.is_action_down("right") - Input.is_action_down("left")
            self.update_jump(delta_time)

        self._body.velocity.x = direction * self.speed
        self._body.velocity.y = min(self._body.velocity.y, self.max_fall_speed)
        self.update_animation(direction)

    def update_jump(self, delta_time: float):
        # is_grounded only changes at the next physics step, so it is still true just after a jump
        is_grounded = self._body.is_grounded and self._body.velocity.y >= 0.0
        self._ground_timer = self.coyote_time if is_grounded else self._ground_timer - delta_time
        self._jump_timer = self.jump_buffer if Input.is_action_pressed("jump") else self._jump_timer - delta_time

        if self._ground_timer > 0.0 and self._jump_timer > 0.0:
            self._ground_timer = 0.0
            self._jump_timer = 0.0
            self._body.velocity.y = -self.jump_speed
            EventBus.publish_empty("player_jumped")
        elif self._body.velocity.y < -self.jump_speed * 0.4 and not Input.is_action_down("jump"):
            # The key is released early: the jump is shorter
            self._body.velocity.y = -self.jump_speed * 0.4

    def update_animation(self, direction: int):
        if direction != 0:
            self._side = "right" if direction > 0 else "left"

        if self._ground_timer > 0.0:
            state = "run" if direction != 0 else "idle"
        else:
            state = "jump" if self._body.velocity.y < 0.0 else "fall"
        self._animator.play(f"{state}_{self._side}")

    def respawn(self):
        self._is_hurt = False
        self._transform.position = Vector2(self._start_x, self._start_y)
        self._body.velocity = Vector2(0.0, 0.0)
        EventBus.publish_empty("player_died")

    def on_collision(self, collision: Collision2D):
        # other is None when the player touches the TileMap
        if collision.other and collision.other.tag == "Hazard" and not self._is_finished:
            self._is_hurt = True

    def on_level_completed(self, payload):
        self._is_finished = True
```

Some details make the jump pleasant:

- `coyote_time` and `jump_buffer` forgive a key pressed a little too late or too early.
- A short press gives a small jump, a long press gives a high one.
- `update` reads the keys and changes the velocity. The physics engine moves the body: never move a dynamic body with its position, except to teleport it, as `respawn` does.

Click **PLAY** and run to the first wall. Jump while you hold the key toward it: the wall stops the fox but does not slow the jump down.

## 6. Follow the player

Add a Game Object named `Main Camera`, with these components **in this order**. The script must move the object before `Camera2d` reads its position:

1. a `Transform2d`;
2. a `ScriptComponent` with `CameraFollow.py`;
3. a `Camera2d` with a light blue **Background Color** and a **Lerp Factor** of `6`.

```python
from typing import Optional

from foxvoid import *


class CameraFollow(Component):
    """Keeps this object on the player."""

    def __init__(self):
        super().__init__()
        self._transform: Optional[Transform2d] = None
        self._target: Optional[Transform2d] = None

    def start(self):
        self._transform = self.game_object.get_component(Transform2d)
        self._target = Scene.find_object_by_name("Player").get_component(Transform2d)

    def late_update(self, delta_time: float):
        self._transform.position = self._target.get_global_position()
```

`late_update` runs after the physics, with the positions displayed on screen. This keeps the movement smooth, whatever the framerate.

Now check **Use World Bounds** and click **Auto-Calculate from Scene**. The bounds become `0, 0, 1920, 736`, the size of the map: the camera never shows what is outside.

## 7. Add the coins, the spikes and the door

Create three objects:

| | `Coin` | `Spikes` | `Goal` |
|---|---|---|---|
| Tag | `Untagged` | `Hazard` | `Untagged` |
| `Transform2d` | Z-Index `1` | Z-Index `1` | Z-Index `1` |
| Image | `SpriteSheetRenderer`: `coin.png`, Columns `6`, Rows `1` | `SpriteRenderer`: `spikes.png` | `SpriteRenderer`: `door.png` |
| Animation | `Animation2d`: Frames `0, 1, 2, 3, 4, 5`, Speed `0.1` | None | None |
| Collider | `CircleCollider`: Radius `10`, **Is Trigger** on | `RectCollider`: Size `56, 10`, Offset `0, 3`, **Is Trigger** on | `RectCollider`: Size `16, 56`, **Is Trigger** on |
| `ScriptComponent` | `Coin.py` | None: the player checks the tag | `Goal.py` |

```python
from foxvoid import *


class Coin(Component):
    """Gives one point to the player, then disappears."""

    def on_collision(self, collision: Collision2D):
        if collision.other and collision.other.tag == "Player":
            EventBus.publish_empty("coin_collected")
            self.game_object.destroy()
```

```python
from foxvoid import *


class Goal(Component):
    """Ends the level when the player touches it."""

    def __init__(self):
        super().__init__()
        self.next_scene = "assets/scenes/level_2.scene"
        self.is_last_level = False

        self._is_reached = False

    def on_collision(self, collision: Collision2D):
        # Called at each physics step while the player touches the door
        if self._is_reached or not collision.other or collision.other.tag != "Player":
            return

        self._is_reached = True
        EventBus.publish("level_completed", {
            "next_scene": self.next_scene,
            "is_last_level": self.is_last_level,
        })
```

A trigger also reports the solid tiles that it touches. In that case, `collision.other` is `None`, so both scripts check it first.

For each object, right-click it in the **Hierarchy** and choose **Save as Prefab**, then delete it. Now drag the prefabs from the **Project** panel onto the name of the scene in the **Hierarchy**, and place them:

| Prefab | Positions |
|---|---|
| `Coin` | On each `o` of the map, with the gizmo |
| `Spikes` | `1120, 568` and `1536, 568` |
| `Goal` | `1808, 544` |

To calculate a position, the center of the tile in column `c` and row `r` is `c * 32 + 16, r * 32 + 16`. Both start at 0.

Save the scene. In **PLAY**, the coins disappear and the spikes send the fox back to the start. The door does nothing yet, except stop the player: it waits for a game manager.

## 8. Keep the music and the score

A change of scene destroys all the objects, except those of the **persistent scene**. It is the **Persistent** node of the **Hierarchy**. [The API reference](../scripting_api.md#keeping-objects-between-scenes) explains it in detail.

1. Right-click **Persistent**, choose **Add Game Object** and name the object `Game Manager`.
2. Add an `AudioSource`. Drag `music.wav` onto **Music Path**, keep **Play on Start** on and set the **Volume** to `0.5`.
3. Under **Sound Effects (SFX)**, drag `jump.wav` onto **Path**, check that the name is `jump`, then click **Add SFX**. Do the same for `coin`, `hurt` and `goal`.
4. Add a `ScriptComponent` with this script:

```python
from typing import Optional

from foxvoid import *


class GameManager(Component):
    """Lives in the persistent scene: score, sounds, and changes of level."""

    def __init__(self):
        super().__init__()
        self.restart_delay = 0.6

        self._audio: Optional[AudioSource] = None
        self._score_text: Optional[TextRenderer] = None
        self._message_text: Optional[TextRenderer] = None
        self._score = 0
        self._deaths = 0
        self._first_scene = ""
        self._timer = 0.0

    def start(self):
        self._audio = self.game_object.get_component(AudioSource)
        self._score_text = Scene.find_object_by_name("Score").get_component(TextRenderer)
        self._message_text = Scene.find_object_by_name("Message").get_component(TextRenderer)
        self._message_text.text = ""
        self.update_score()

        EventBus.subscribe("player_jumped", self.on_player_jumped)
        EventBus.subscribe("player_died", self.on_player_died)
        EventBus.subscribe("coin_collected", self.on_coin_collected)
        EventBus.subscribe("level_completed", self.on_level_completed)

    def update(self, delta_time: float):
        # Only set at the end of the game
        if not self._first_scene:
            return

        self._timer += delta_time
        if self._timer >= self.restart_delay and Input.is_action_pressed("jump"):
            self._score = 0
            self._deaths = 0
            self._message_text.text = ""
            self.update_score()
            SceneManager.load_scene(self._first_scene)
            self._first_scene = ""

    def update_score(self):
        self._score_text.text = str(self._score)

    def on_player_jumped(self, payload):
        self._audio.play_sfx("jump")

    def on_player_died(self, payload):
        self._deaths += 1
        self._audio.play_sfx("hurt")

    def on_coin_collected(self, payload):
        self._score += 1
        self._audio.play_sfx("coin")
        self.update_score()

    def on_level_completed(self, payload):
        self._audio.play_sfx("goal")

        if payload["is_last_level"]:
            self._first_scene = payload["next_scene"]
            self._timer = 0.0
            self._message_text.text = (
                f"You win!\nCoins: {self._score}\nDeaths: {self._deaths}\nJump to play again"
            )
        else:
            SceneManager.load_scene(payload["next_scene"])
```

The player, the coins and the door only publish events. They know nothing about the score or the sounds, and they also work without this object.

Now create the HUD. Add three Game Objects with the **+ Add Game Object** button, then drag each one onto **Persistent**:

| Field | `Coin Icon` | `Score` | `Message` |
|---|---|---|---|
| `RectTransform` Position | `24, 24` | `76, 24` | `0, 0` |
| Size | `40, 40` | `100, 40` | `420, 200` |
| Anchor | `0, 0` | `0, 0` | `0.5, 0.5` |
| Pivot | `0, 0` | `0, 0` | `0.5, 0.5` |
| Second component | `SpriteSheetRenderer`: `coin.png`, Columns `6`, Rows `1`, **Is HUD** on | `TextRenderer`: Text `0`, Font Size `40`, white | `TextRenderer`: no text, Font Size `48`, white |

Press **Ctrl+S**. The editor creates `assets/scenes/persistent.scene` and adds it to `project.json`.

**Note:** The console shows `No Transform2d found!` for the coin icon. You can ignore it: an element of the HUD uses its `RectTransform`.

## 9. Build the tower

The second level starts as a copy of the first one, which keeps the camera, the player and the layers.

1. Save `level_1`, then open **File > Save Scene as...** and save it as `level_2`. You now edit the copy: check the name in the **Hierarchy**.
2. Select `Level`. Set the grid to `1` × `1`, which erases the tiles, then to `40` × `45`.
3. On the `Background` layer, choose the dark wall of `decor` and click in the map with the **Bucket** tool.
4. On the `Ground` layer, paint the tower with the light bricks, for `#` and `W`:

```text
WW....................................WW
WW....................................WW
WW....................................WW
WW....................................WW
WW..........................WW........WW
WW..........................WW........WW
WW..........................WW..^^..D.WW
WW....................WWWWWWWWWWWWWWWWWW
WW....................................WW
WW...............o....................WW
WW.............WWWWW..................WW
WW....................................WW
WW........o...........................WW
WW.......WWWW.........................WW
WW....................................WW
WW....................................WW
WW.o.o................................WW
WWWWWWWW..............................WW
WW....................................WW
WW..........o.........................WW
WW........WWWWW.......................WW
WW....................................WW
WW.................o..................WW
WW...............WWWWW................WW
WW....................................WW
WW.........................o..........WW
WW.......................WWWWW........WW
WW....................................WW
WW....................................WW
WW................................o.o.WW
WW.............................WWWWWWWWW
WW....................................WW
WW........................o...........WW
WW......................WWWWW.........WW
WW....................................WW
WW.................o..................WW
WW...............WWWWW................WW
WW....................................WW
WW..........o.........................WW
WW........WWWWW.......................WW
WW....................................WW
WW..P...............^^........^^......WW
########################################
########################################
########################################
```

Now move the objects. Drop one more `Spikes` prefab, and place the coins on each `o`:

| Object | Positions |
|---|---|
| `Player` | `144, 1328` |
| `Spikes` | `672, 1336`, `992, 1336` and `1056, 216` |
| `Goal` | `1168, 192` |

Then change these values in the **Inspector**:

| Object | Value |
|---|---|
| `Player` | `fall_limit`: `1600`, because this level is higher |
| `Goal` | `next_scene`: `assets/scenes/level_1.scene`, and `is_last_level` on |
| `Main Camera` | Click **Auto-Calculate from Scene** again: the bounds become `0, 0, 1280, 1440` |

Save, open `level_1` with a double-click in the **Project** panel, and click **PLAY**. The door of the first level opens the tower. The music goes on, the score too, and the door of the tower ends the game. A jump then starts again from the first level.

You can also click **PLAY** from `level_2`: the persistent scene is always there, so the score and the music work in every level.

## Going further

- Add a third level: save a copy of the tower, and change `next_scene` and `is_last_level` on the doors.
- Add a wall jump. `Physics.raycast` tells if there is a wall on the left or on the right of the player.
- Play a sound for each step: add an event to a `run` animation and implement `on_animation_event`.
- Export the game, as explained in [Tap Hopper](tap-hopper.md#9-export-the-game).
