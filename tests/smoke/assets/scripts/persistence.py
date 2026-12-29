from foxvoid import *

SMOKE_SCENE = "assets/scenes/smoke.scene"
SECOND_SCENE = "assets/scenes/second.scene"


class StartCounter(Component):
    """Counts the calls to start()."""

    def __init__(self):
        super().__init__()
        self._starts = 0

    def start(self):
        self._starts += 1


class SecondScene(Component):
    """In second.scene, on an object named like the persistent one on purpose."""

    def __init__(self):
        super().__init__()
        self._counter = None

    def start(self):
        # Must end with this object, when the scene changes
        EventBus.subscribe("ping", self.on_ping)

        # Created during start(): must be started once
        self._counter = GameObject.instantiate("assets/prefabs/counter.prefab").get_component(StartCounter)

    def on_ping(self, payload):
        Globals.set_int("second_scene_pings", Globals.get_int("second_scene_pings") + 1)

    def update(self, delta_time: float):
        assert self._counter._starts == 1, f"the spawned object was started {self._counter._starts} times"
        EventBus.publish_empty("second_scene_ready")


class PersistentManager(Component):
    """In persistent.scene. Goes to the second scene, comes back, and checks what was kept."""

    def __init__(self):
        super().__init__()
        self._starts = 0
        self._pings = 0
        self._lambda_pings = 0
        self._unowned_pings = 0
        self._visited_second_scene = False
        self._attached = None

    def start(self):
        self._starts += 1

        EventBus.subscribe("smoke_scene_checked", self.on_smoke_scene_checked)
        EventBus.subscribe("second_scene_ready", self.on_second_scene_ready)
        EventBus.subscribe("ping", self.on_ping)
        EventBus.subscribe("ping", lambda payload: self._count("_lambda_pings"), owner=self)
        EventBus.subscribe("ping", lambda payload: self._count("_unowned_pings"))

        # Survives because its parent does
        self._attached = GameObject.spawn("AttachedObject")
        self._attached.set_parent(self.game_object)

    def _count(self, name: str):
        setattr(self, name, getattr(self, name) + 1)

    def on_ping(self, payload):
        self._pings += 1

    def on_smoke_scene_checked(self, payload):
        if not self._visited_second_scene:
            self._check("in the first scene", pings=1)
            Globals.set_int("score", 10)
            SceneManager.load_scene(SECOND_SCENE)
            return

        self._check("back in the first scene", pings=3)
        assert Globals.get_int("score") == 10, "the score was lost"
        assert Globals.get_int("second_scene_pings") == 1, "a destroyed script is still subscribed"

        names = sorted(game_object.name for game_object in Scene.get_all_objects())
        expected = ["AttachedObject", "Manager", "ManagerChild", "SecondaryObject", "SmokeObject"]
        assert names == expected, f"unexpected objects: {names}"

        print("[SmokeTest] OK", flush=True)

    def on_second_scene_ready(self, payload):
        if self._visited_second_scene:
            return
        self._visited_second_scene = True

        self._check("in the second scene", pings=2)

        # Two unrelated objects can have the same name
        managers = [game_object for game_object in Scene.get_all_objects() if game_object.name == "Manager"]
        assert len(managers) == 2, f"{len(managers)} objects named Manager, expected 2"

        SceneManager.load_scene(SMOKE_SCENE)

    def _check(self, moment: str, pings: int):
        EventBus.publish_empty("ping")

        # The lambda without an owner only lives in the first scene
        counts = (self._pings, self._lambda_pings, self._unowned_pings)
        assert counts == (pings, pings, 1), f"pings received {moment}: {counts}, expected {(pings, pings, 1)}"
        assert self._starts == 1, f"started {self._starts} times {moment}"

        child = self.game_object.get_child_by_name("ManagerChild")
        assert child is not None, f"the child was lost {moment}"
        assert child.get_component(StartCounter)._starts == 1, f"the child was started again {moment}"
        assert self._attached.get_parent().id == self.game_object.id, f"the attached object was lost {moment}"
        