from enum import Enum

from foxvoid import *


class SmokeKind(Enum):
    COMMON = 0
    RARE = 1


class SmokeData(ScriptableObject):
    """Loaded from smoke.asset, which also contains values that this class no longer has."""

    def __init__(self):
        super().__init__()
        self.kind = SmokeKind.COMMON
        self.lost_kind = SmokeKind.COMMON
        self.power = 0
        self.speed = 0.0
        self.title = ""
        self.unlocked = False
        self.waves = [1]
        