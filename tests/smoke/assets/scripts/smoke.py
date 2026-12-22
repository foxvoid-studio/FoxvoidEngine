import os

from foxvoid import *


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

        print("[SmokeTest] start passed", flush=True)

    def update(self, delta_time: float):
        assert self._transform is not None, "update called without a successful start"

        self._frames += 1
        position = self._transform.position
        self._transform.position = Vector2(position.x + 1.0, position.y)

        if self._frames == Smoke.CHECK_FRAME:
            expected_x = 10.0 + Smoke.CHECK_FRAME
            assert self._transform.position.x == expected_x, f"x is {self._transform.position.x}, expected {expected_x}"
            print("[SmokeTest] OK", flush=True)
            