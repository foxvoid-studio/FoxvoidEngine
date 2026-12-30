from foxvoid import *

TILE = 32
GRID_WIDTH = 40
GRID_HEIGHT = 18
FLOOR_ROW = 14
FLOOR_Y = FLOOR_ROW * TILE

SPEED = 300.0
JUMP_SPEED = 560.0

# Half width and half height of each collider
SHAPES = {"rect": (12, 22), "circle": (16, 16), "capsule": (12, 22)}


class Probe:
    """An object that keeps moving sideways in its own TileMap."""

    def __init__(self, index: int, shape: str, walls=(), direction=1, x=320.0, bottom=FLOOR_Y, jump=True):
        self.half_width, self.half_height = SHAPES[shape]
        self.direction = direction
        self.origin_x = index * 2000.0

        tile_map = self._spawn(f"Map{index}", self.origin_x, 0.0).add_component(TileMap)
        tile_map.resize(GRID_WIDTH, GRID_HEIGHT)
        tile_map.get_layer(0).is_solid = True

        floor = (0, FLOOR_ROW, GRID_WIDTH, GRID_HEIGHT - FLOOR_ROW)
        for first_x, first_y, width, height in (floor, *walls):
            for tile_y in range(first_y, first_y + height):
                for tile_x in range(first_x, first_x + width):
                    tile_map.set_tile(0, tile_x, tile_y, 0)

        self.game_object = self._spawn(f"Probe{index}", self.origin_x + x, bottom - self.half_height)
        self.transform = self.game_object.get_component(Transform2d)

        if shape == "rect":
            self.game_object.add_component(RectCollider, 24, 44)
        elif shape == "circle":
            self.game_object.add_component(CircleCollider, 16)
        else:
            self.game_object.add_component(CapsuleCollider, 12, 44)

        self.body = self.game_object.add_component(RigidBody2d)
        self.body.velocity = Vector2(direction * SPEED, -JUMP_SPEED if jump else 0.0)

        self.xs = []
        self.bottoms = []
        self.grounded = []

    @staticmethod
    def _spawn(name: str, x: float, y: float) -> GameObject:
        game_object = GameObject.spawn(name)
        transform = game_object.get_component(Transform2d) or game_object.add_component(Transform2d)
        transform.position = Vector2(x, y)
        return game_object

    def record(self):
        """Called before each physics step: reads the result of the previous one."""
        self.xs.append(self.transform.position.x - self.origin_x)
        self.bottoms.append(self.transform.position.y + self.half_height)
        self.grounded.append(self.body.is_grounded)
        self.body.velocity = Vector2(self.direction * SPEED, self.body.velocity.y)

    @property
    def jump_height(self) -> float:
        return self.bottoms[0] - min(self.bottoms)


class PhysicsTest(Component):
    """CI test: collisions between each collider and a solid TileMap, and raycasts."""

    # A jump lasts about 70 steps
    STEP_COUNT = 90

    def __init__(self):
        super().__init__()
        self._steps = 0
        self._probes = {}

    def start(self):
        for shape, (half_width, _) in SHAPES.items():
            # The probe starts against the wall, whose face is at x = 416 (right) or x = 192 (left)
            against_right = 416.0 - half_width
            against_left = 192.0 + half_width

            self._add(shape, "free jump")
            self._add(shape, "right wall", walls=[(13, 0, 2, 14)], x=against_right)
            self._add(shape, "left wall", walls=[(4, 0, 2, 14)], x=against_left, direction=-1)
            self._add(shape, "low wall", walls=[(13, 10, 2, 4)], x=against_right)
            self._add(shape, "right corner", walls=[(13, 10, 1, 4), (0, 10, 13, 1)], x=against_right)
            self._add(shape, "left corner", walls=[(5, 10, 1, 4), (6, 10, 30, 1)], x=against_left, direction=-1)
            self._add(shape, "free fall", bottom=64.0, jump=False)
            self._add(shape, "wall fall", walls=[(13, 0, 2, 14)], x=against_right, bottom=64.0, jump=False)
            self._add(shape, "run", jump=False)

    def _add(self, shape: str, name: str, **options):
        self._probes[shape, name] = Probe(len(self._probes), shape, **options)

    def fixed_update(self, delta_time: float):
        if self._steps > PhysicsTest.STEP_COUNT:
            return

        # Counted first, so that a failed check is only reported once
        self._steps += 1
        for probe in self._probes.values():
            probe.record()

        if self._steps > PhysicsTest.STEP_COUNT:
            for shape in SHAPES:
                self._check_shape(shape)
            self._check_raycast()
            print("[PhysicsTest] OK", flush=True)

    def _check_shape(self, shape: str):
        def probe(name: str) -> Probe:
            return self._probes[shape, name]

        half_width = SHAPES[shape][0]
        free_height = probe("free jump").jump_height
        assert 150.0 < free_height < 165.0, f"{shape}: free jump of {free_height}"

        # A wall must not slow a jump down, and must still stop the object
        for name, wall_x in (("right wall", 416.0 - half_width), ("left wall", 192.0 + half_width)):
            height = probe(name).jump_height
            assert abs(height - free_height) < 0.1, f"{shape}, {name}: jump of {height}, expected {free_height}"
            assert all(abs(x - wall_x) < 0.1 for x in probe(name).xs), f"{shape}, {name}: moved to {probe(name).xs[-1]}"

        # The top of the wall can lift the object by a few pixels, but must not stop the jump
        height = probe("low wall").jump_height
        assert free_height - 0.1 < height < free_height + 10.0, f"{shape}, low wall: jump of {height}"
        assert probe("low wall").xs[-1] > 480.0, f"{shape}: did not jump over the low wall"

        # The ceiling is 96 px above the floor. The object must not be pushed through the wall either.
        ceiling_height = 96.0 - 2 * SHAPES[shape][1]
        for name, wall_x in (("right corner", 416.0 - half_width), ("left corner", 192.0 + half_width)):
            height = probe(name).jump_height
            assert abs(height - ceiling_height) < 0.1, f"{shape}, {name}: jump of {height}, expected {ceiling_height}"
            assert all(abs(x - wall_x) < 0.1 for x in probe(name).xs), f"{shape}, {name}: moved to {probe(name).xs[-1]}"

        # A wall must not slow a fall down, nor count as a floor
        fall, free_fall = probe("wall fall"), probe("free fall")
        for bottom, free_bottom, grounded in zip(fall.bottoms, free_fall.bottoms, fall.grounded):
            assert abs(bottom - free_bottom) < 0.1, f"{shape}, wall fall: at {bottom}, expected {free_bottom}"
            assert not grounded or abs(bottom - FLOOR_Y) < 0.1, f"{shape}, wall fall: grounded at {bottom}"
        assert fall.grounded[-1], f"{shape}, wall fall: did not land"

        # The joints of a flat floor must not be felt. The first record comes before any step.
        run = probe("run")
        assert all(run.grounded[1:]), f"{shape}, run: not always grounded"
        assert all(abs(bottom - FLOOR_Y) < 0.1 for bottom in run.bottoms), f"{shape}, run: left the floor"
        distance = run.xs[-1] - run.xs[0]
        expected = SPEED * PhysicsTest.STEP_COUNT / 60.0
        assert abs(distance - expected) < 0.5, f"{shape}, run: moved by {distance}, expected {expected}"

    def _check_raycast(self):
        """A ray that starts inside a RectCollider ignores it, but another ray hits it."""
        # At rest on the floor, against the wall
        probe = self._probes["rect", "right wall"]
        position = probe.transform.position

        for start_y in (position.y, position.y + probe.half_height - 1.0):
            hit = Physics.raycast((position.x, start_y), (0, 1), 100.0)
            assert hit.hit and hit.collider.name.startswith("Map"), "the ray did not reach the floor"
            assert abs(hit.distance - (FLOOR_Y - start_y)) < 0.1, f"floor at {hit.distance}"

        hit = Physics.raycast((position.x, position.y - 60.0), (0, 1), 200.0)
        assert hit.hit and hit.collider.name == probe.game_object.name, "the ray did not reach the object"
        