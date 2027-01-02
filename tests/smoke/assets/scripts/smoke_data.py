from enum import Enum

from foxvoid import *


class SmokeKind(Enum):
    COMMON = 0
    RARE = 1


class SmokeNode(ScriptableObject):
    """node_a.asset and node_b.asset reference each other."""

    def __init__(self):
        super().__init__()
        self.other = None


class SmokeData(ScriptableObject):
    """Loaded from smoke.asset, which also contains values that this class no longer has."""

    def __init__(self):
        super().__init__()
        self.big = 0
        self.biggest = 0
        self.kind = SmokeKind.COMMON
        self.links = []
        self.lost_kind = SmokeKind.COMMON
        self.missing = None
        self.power = 0
        self.precise = 0.0
        self.speed = 0.0
        self.title = ""
        self.unlocked = False
        self.waves = [1]
        