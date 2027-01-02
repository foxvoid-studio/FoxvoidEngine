import json
import os

from foxvoid import *
from smoke_data import SmokeKind, SmokeNode


class SmokeSecondary(Component):
    """Declared before Smoke on purpose: each object must get the class saved in the scene."""

    def __init__(self):
        super().__init__()
        self.big_value = 0
        self.value = 0
        self._started = False

    def start(self):
        assert self.game_object.name == "SecondaryObject", f"unexpected name: {self.game_object.name}"
        self._started = True


class Smoke(Component):
    """CI smoke test: checks that a Python component runs end to end."""

    # Number of updates before the final checks
    CHECK_FRAME = 30

    def __init__(self):
        super().__init__()
        self._frames = 0
        self._transform = None

    def start(self):
        # Lets the CI check that a failing script makes the run fail
        if os.environ.get("FOXVOID_SMOKE_FAIL") == "1":
            raise RuntimeError("Failure requested by FOXVOID_SMOKE_FAIL")

        assert self.game_object is not None, "the component has no GameObject"
        assert self.game_object.name == "SmokeObject", f"unexpected name: {self.game_object.name}"

        self._transform = self.game_object.get_component(Transform2d)
        assert self._transform is not None, "Transform2d not found"
        assert self._transform.position.x == 10.0, f"unexpected x: {self._transform.position.x}"
        assert self._transform.position.y == 20.0, f"unexpected y: {self._transform.position.y}"

        camera = self.game_object.get_component(Camera2d)
        assert camera is not None, "Camera2d not found"
        assert camera.anchor == Camera2dAnchor.TopLeft, f"unexpected camera anchor: {camera.anchor}"

        # The font of the TextRenderer is checked by the CI, in the log: scripts cannot see if it was loaded

        self._check_tile_map()
        self._check_scriptable_object()
        self._check_asset_references()

        print("[SmokeTest] start passed", flush=True)

    def _check_tile_map(self):
        """Checks the tilesets and the Base64 layers of the scene file."""
        tile_map = self.game_object.get_component(TileMap)
        assert tile_map is not None, "TileMap not found"

        # The texture of the first tileset does not exist, on purpose: it must keep its range of IDs
        tilesets = [(t.name, t.first_tile_id, t.tile_count, t.columns) for t in tile_map.get_tilesets()]
        assert tilesets == [("missing_tiles", 0, 4, 0), ("tiles", 4, 2, 2)], f"unexpected tilesets: {tilesets}"

        expected_layers = {
            "Ground": [[0, 1, 2], [-1, 300, 70000]],
            "Decor": [[-1, -1, 5], [-1, -1, -1]],
        }
        for index, (name, expected) in enumerate(expected_layers.items()):
            assert tile_map.get_layer(index).name == name, f"unexpected layer {index}"

            tiles = [
                [tile_map.get_tile(index, x, y) for x in range(tile_map.grid_width)]
                for y in range(tile_map.grid_height)
            ]
            assert tiles == expected, f"layer {name} is {tiles}, expected {expected}"

    def _check_scriptable_object(self):
        """Checks that the outdated values of an asset do not lose the other ones, on load and on save."""
        data = DataManager.load_asset("assets/data/smoke.asset")
        assert data is not None, "smoke.asset was not loaded"

        node_a = DataManager.load_asset("assets/data/node_a.asset")

        # The asset behind "missing" and the first link does not exist, on purpose
        expected = {
            "big": 5000000000,
            "biggest": 2**64 - 1,
            "kind": SmokeKind.RARE,
            "links": [None, node_a, None],
            "lost_kind": SmokeKind.COMMON,
            "missing": None,
            "power": 7,
            "precise": 1700000000.1,
            "speed": 2.5,
            "title": "Fox",
            "unlocked": True,
            "waves": [5, 2.5, "boss", True],
        }
        assert vars(data) == expected, f"smoke.asset is {vars(data)}, expected {expected}"

        missing = self._reference("missing_node", 8215550731234007099)
        expected.update(
            kind="RARE",
            links=[missing, self._reference("node_a", 8215550731234007012), None],
            lost_kind="COMMON",
            missing=missing,
        )
        saved = self._save_and_read(data)
        assert saved == expected, f"the saved asset is {saved}, expected {expected}"

        # Too large for JSON: refused, without losing the other variables
        data.biggest = 2**64
        saved = self._save_and_read(data)
        data.biggest = expected.pop("biggest")  # The asset stays in the cache: this check runs again later
        assert saved == expected, f"the saved asset is {saved}, expected {expected}"

    def _check_asset_references(self):
        """Checks two assets that reference each other, and a reference set by a script."""
        node_a = DataManager.load_asset("assets/data/node_a.asset")
        node_b = DataManager.load_asset("assets/data/node_b.asset")
        assert node_a.other is node_b, "node_a does not reference node_b"
        assert node_b.other is node_a, "node_b does not reference node_a"

        node = SmokeNode()
        node.other = node_a
        saved = self._save_and_read(node)
        expected = {"other": self._reference("node_a", 8215550731234007012)}
        assert saved == expected, f"the saved node is {saved}, expected {expected}"

    @staticmethod
    def _reference(asset_id, uuid):
        """Returns a reference to an asset, as written in the .asset files."""
        return {"__is_asset__": True, "assetId": asset_id, "assetUUID": uuid}

    @staticmethod
    def _save_and_read(asset):
        """Saves an asset outside of the assets folder and returns the variables written in the file."""
        saved_path = "smoke_saved.asset"
        DataManager.save_asset(asset, saved_path)
        with open(saved_path, encoding="utf-8") as file:
            saved = json.load(file)["properties"]
        os.remove(saved_path)
        assert not os.path.exists(saved_path + ".meta"), "a .meta file was created outside of the assets folder"
        return saved

    def _check_secondary_script(self):
        """Checks the object that uses another class of this file."""
        secondary_object = Scene.find_object_by_name("SecondaryObject")
        assert secondary_object is not None, "SecondaryObject not found"
        assert secondary_object.get_component(Smoke) is None, "SecondaryObject loaded the wrong class"

        secondary = secondary_object.get_component(SmokeSecondary)
        assert secondary is not None, "SmokeSecondary not found"
        assert secondary._started, "SmokeSecondary was not started"
        assert secondary.value == 42, f"value is {secondary.value}, expected 42"
        assert secondary.big_value == 5000000000, f"big_value is {secondary.big_value}, expected 5000000000"

    def update(self, delta_time: float):
        assert self._transform is not None, "update called without a successful start"

        self._frames += 1
        position = self._transform.position
        self._transform.position = Vector2(position.x + 1.0, position.y)

        if self._frames == Smoke.CHECK_FRAME:
            expected_x = 10.0 + Smoke.CHECK_FRAME
            assert self._transform.position.x == expected_x, f"x is {self._transform.position.x}, expected {expected_x}"
            self._check_secondary_script()

            # PersistentManager runs the rest of the test
            EventBus.publish_empty("smoke_scene_checked")
            