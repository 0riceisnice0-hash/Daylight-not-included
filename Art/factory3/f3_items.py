"""What each buildable is made of, for pictures and icons. (part, at cm, kwargs: yaw, mirror, scale, R)"""
import numpy as np
ITEMS = {}; GROUPS = {}


def item(name, parts, group, **kw): ITEMS[name] = dict(parts=parts, **kw); GROUPS.setdefault(group, []).append(name)


item("BeltStraight", [("SM_Belt_Straight", (0, 0, 0))], "belts", az=-35)
item("BeltTurn", [("SM_Belt_Turn", (0, 0, 0))], "belts")
item("BeltRamp", [("SM_Belt_Straight", (-200, 0, 0)), ("SM_Belt_Straight", (-100, 0, 0)), ("SM_Belt_Ramp", (0, 0, 0)), ("SM_Belt_Straight", (100, 0, 100)), ("SM_Belt_Straight", (200, 0, 100))], "belts", zoom=.85)
item("BeltMerger", [("SM_Belt_Merger", (0, 0, 0))], "belts")
item("BeltSplitter", [("SM_Belt_Splitter", (0, 0, 0))], "belts")
item("BeltSupport", [("SM_Belt_Straight", (0, 0, 100)), ("SM_Belt_SupportTop", (0, 0, 108)), ("SM_Belt_SupportLeg", (0, 0, 68), {"scale": (1, 1, .6)}), ("SM_Belt_SupportFoot", (0, 0, 0))], "belts")
item("StorageCrate", [("SM_Belt_Straight", (-100, 0, 0)), ("SM_Crate", (0, 0, 0)), ("SM_Crate_Fill", (0, 0, 10), {"scale": (1, 1, .7)}), ("SM_Belt_Straight", (100, 0, 0))], "belts", zoom=.85)
item("SellChute", [("SM_Belt_Straight", (-100, 0, 0)), ("SM_Belt_ChuteMouth", (0, 0, 0))], "belts", zoom=.9)
BASE = ("SM_Opt_Base", (0, 0, 0))


def optic(yoke, frame, glass, yaw=0, pitch=0, extra=()):
    from f3lib import rot
    R = rot(yaw) @ rot(0, pitch)
    return [BASE, (yoke, (0, 0, 40), {"yaw": yaw}), (frame, (0, 0, 64), {"R": R})] + ([(glass, (0, 0, 64), {"R": R})] if glass else []) + list(extra)


item("Mirror", optic("SM_Opt_YokeMirror", "SM_Opt_MirrorFrame", "SM_Opt_MirrorGlass", -30, -12), "optics")
item("Splitter", optic("SM_Opt_YokeSplitter", "SM_Opt_SplitterFrame", "SM_Opt_SplitterGlass", -30, -12), "optics")
item("Lens", optic("SM_Opt_YokeLens", "SM_Opt_LensRing", "SM_Opt_LensGlass", -30, 0), "optics")
item("Prism", optic("SM_Opt_YokePrism", "SM_Opt_PrismCradle", "SM_Opt_PrismCrystal", -30, 0), "optics")
item("Diffuser", [("SM_Opt_DiffBase", (0, 0, 0)), ("SM_Opt_DiffDome", (0, 0, 50))], "optics")
from f3lib import rot as _rot
item("SolarGenerator", [("SM_Mac_GenBase", (0, 0, 0)), ("SM_Mac_GenDial", (0, 0, 0)), ("SM_Mac_Needle", (102, 60, 55), {"R": _rot(0, 0, 40)}), ("SM_Mac_Lamp", (98, -60, 55)),
                        ("SM_Mac_GenPanel", (0, 0, 70), {"R": _rot(0, 35)})], "machines", az=-40)
item("PowerPylon", [("SM_Mac_Pylon", (0, 0, 0)), ("SM_Mac_PylonGlow", (0, 0, 0))], "machines", el=18)
item("Battery", [("SM_Mac_Battery", (0, 0, 0)), ("SM_Mac_BatteryGauge", (40.6, 0, 22), {"scale": (1, 1, .65)})], "machines")
item("Sprinkler", [("SM_Mac_SprBase", (0, 0, 0)), ("SM_Mac_SprPost", (0, 0, 0)), ("SM_Mac_SprHead", (0, 0, 58), {"yaw": 25}),
                   ("SM_Mac_SprNozzle", (0, 0, 58), {"yaw": 25}), ("SM_Mac_SprNozzle", (0, 0, 58), {"yaw": 205})], "machines")
item("Planter", [("SM_Mac_PlanterBase", (0, 0, 0)), ("SM_Mac_PlanterHopper", (0, 0, 0)), ("SM_Mac_PlanterChute", (0, 0, 78), {"R": _rot(30) @ _rot(0, 10)})], "machines")


def _chain():
    up = _rot(20) @ _rot(0, -35); fo = _rot(20) @ _rot(0, 40); sh = np.array([0, 0, 70.]); el = sh + up @ np.array([80, 0, 0]); wr = el + fo @ np.array([72, 0, 0])
    hand = _rot(20) @ _rot(0, 85)
    return [("SM_Mac_HarvBase", (0, 0, 0)), ("SM_Mac_HarvTurret", (0, 0, 26), {"yaw": 20}), ("SM_Mac_HarvHousing", (0, 0, 26), {"yaw": 20}),
            ("SM_Mac_HarvUpper", tuple(sh), {"R": up}), ("SM_Mac_HarvElbow", tuple(el)), ("SM_Mac_HarvFore", tuple(el), {"R": fo}), ("SM_Mac_HarvHand", tuple(wr), {"R": hand}),
            ("SM_Mac_HarvClaw", tuple(wr + hand @ np.array([5, 5, 0])), {"R": hand @ _rot(-10)}), ("SM_Mac_HarvClaw", tuple(wr + hand @ np.array([5, -5, 0])), {"R": hand @ _rot(10), "mirror": True})]


item("Harvester", _chain(), "machines", az=-50)
item("UnpluggedIcon", [("SM_Mac_Unplugged", (0, 0, 0))], "machines", az=-20)
item("Scaffold", [("SM_Scaffold", (0, 0, 0)), ("SM_Scaffold_Ladder", (0, 0, 0))], "structures", az=-50)
item("Platform", [("SM_Platform", (0, 0, 0))], "structures", az=-50)
item("Stairs", [("SM_Stairs", (0, 0, 0))], "structures", az=-50)
item("Lantern", [("SM_Decor_Lantern", (0, 0, 0)), ("SM_Decor_Lantern_Glow", (0, 0, 0))], "decor")
item("Sign", [("SM_Decor_Sign", (0, 0, 0))], "decor", az=-30)
item("FlowerPot", [("SM_Decor_FlowerPot", (0, 0, 0))], "decor")
item("Bench", [("SM_Decor_Bench", (0, 0, 0))], "decor", az=-50)
item("Fence", [("SM_Decor_FenceCorner", (0, 0, 0)), ("SM_Decor_FenceStraight", (100, 0, 0)), ("SM_Decor_FenceStraight", (0, 100, 0), {"yaw": 90})], "decor", az=-50)
item("PathTile", [("SM_Decor_PathTile", (0, 0, 0)), ("SM_Decor_PathTile", (100, 0, 0)), ("SM_Decor_PathTile", (0, 100, 0))], "decor", el=45)
item("Rug", [("SM_Decor_Rug", (0, 0, 0))], "decor", el=50)
item("CompostBin", [("SM_Decor_CompostBin", (0, 0, 0))], "wave2")
item("RainBarrel", [("SM_Decor_RainBarrel", (0, 0, 0))], "wave2")
item("Trellis", [("SM_Decor_Trellis", (0, 0, 0))], "wave2", az=-45)
item("HangingLantern", [("SM_Decor_HangingLantern", (0, 0, 60)), ("SM_Decor_HangingLantern_Glow", (0, 0, 60))], "wave2")
item("Signpost", [("SM_Decor_Signpost", (0, 0, 0))], "wave2", az=-30)
item("FarmSign", [("SM_Decor_FarmSign", (0, 0, 0))], "wave2", az=-30)
item("CatBed", [("SM_Decor_CatBed", (0, 0, 0))], "wave2")
item("BeltLamp", [("SM_Belt_Straight", (0, 0, 0)), ("SM_Decor_BeltLamp", (0, 0, 0)), ("SM_Decor_BeltLamp_Glow", (0, 0, 0))], "wave2")
item("BeltSorter", [("SM_Belt_Sorter", (0, 0, 0))], "wave2")
item("MirrorMotor", [("SM_Mac_MirrorMotor", (0, 0, 0))], "wave2")
