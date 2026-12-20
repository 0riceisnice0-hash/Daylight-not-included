"""What each buildable is made of, for pictures and icons. (part, at cm, kwargs: yaw, mirror, scale, R)"""
import numpy as np
from f3lib import rot
ITEMS = {}; GROUPS = {}


def item(name, parts, group, **kw): ITEMS[name] = dict(parts=parts, **kw); GROUPS.setdefault(group, []).append(name)


item("BeltStraight", [("SM_Belt_Straight", (0, 0, 0))], "belts", az=-35)
item("BeltTurn", [("SM_Belt_Turn", (0, 0, 0))], "belts")
item("BeltRamp", [("SM_Belt_Straight", (-250, 0, 0)), ("SM_Belt_Straight", (-150, 0, 0)), ("SM_Belt_Ramp", (0, 0, 0)), ("SM_Belt_Straight", (150, 0, 100)), ("SM_Belt_Straight", (250, 0, 100)),
                  ("SM_Belt_SupportTop", (80, 0, 108)), ("SM_Belt_SupportLeg", (80, 0, 68), dict(scale=(1, 1, .6))), ("SM_Belt_SupportFoot", (80, 0, 0)),
                  ("SM_Belt_SupportTop", (250, 0, 108)), ("SM_Belt_SupportLeg", (250, 0, 68), dict(scale=(1, 1, .6))), ("SM_Belt_SupportFoot", (250, 0, 0))], "belts", zoom=.7)   # CRAFT: cells as the game places them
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

# ---- wave 3: tiers and biome
for _t in ("Tin", "Silvered", "Polished", "Sunglass"):
    item("Mirror" + _t, optic("SM_Opt_YokeMirror", "SM_Opt_MirrorFrame_" + _t, "SM_Opt_MirrorGlass", -30, -12), "tiers")
item("BeltStraightT2", [("SM_Belt_Straight_T2", (0, 0, 0))], "tiers", az=-35)
item("HarvesterT2", [("SM_Mac_HarvBase_T2", (0, 0, 0)), ("SM_Mac_HarvHousing_T2", (0, 0, 26))], "tiers", zoom=.8)
item("SolarGeneratorT2", [("SM_Mac_GenBase_T2", (0, 0, 0)), ("SM_Mac_GenPanel_T2", (0, 0, 80), {"R": rot(0, -35)})], "tiers", az=-40, zoom=.9)
item("GlowcapGrove", [("SM_Biome_GlowcapGrove", (0, 0, 0)), ("SM_Biome_GlowcapGrove_Glow", (0, 0, 0))], "biome")
item("CrystalCluster", [("SM_Biome_CrystalCluster", (0, 0, 0)), ("SM_Biome_CrystalCluster_Glow", (0, 0, 0))], "biome")
item("MineCart", [("SM_Biome_Rails", (-50, 0, 0)), ("SM_Biome_Rails", (50, 0, 0)), ("SM_Biome_MineCart", (0, 0, 6))], "biome")
item("CollapsedShoring", [("SM_Biome_Shoring", (0, 0, 0))], "biome")
item("PoolRim", [("SM_Biome_PoolRim", (0, 0, 0)), ("SM_Biome_PoolWater", (0, 0, 0))], "biome", zoom=.9)

# ---- wave 4: hut interior and home upgrades
item("SeedRack", [("SM_Decor_SeedRack", (0, 0, 0))], "wave4", az=140)
item("ToolBoard", [("SM_Decor_ToolBoard", (0, 0, 0))], "wave4", az=140, el=15)
item("Radio", [("SM_Decor_Radio", (0, 0, 0))], "wave4", az=140)
item("Kettle", [("SM_Decor_Kettle", (0, 0, 0))], "wave4", az=140)
item("Armchair", [("SM_Decor_Armchair", (0, 0, 0))], "wave4", az=140)
item("WallClock", [("SM_Decor_WallClock", (0, 0, 0))], "wave4", az=140, el=10)
item("HerbBundle", [("SM_Decor_HerbBundle", (0, 0, 30))], "wave4", az=140)
item("WindowBox", [("SM_Decor_WindowBox", (0, 0, 0))], "wave4", az=140)

# ---- wave 5: celebration decor
item("Bunting", [("SM_Decor_Bunting", (0, -100, 120))], "wave5", az=-20, el=10)
item("FestivalTable", [("SM_Decor_FestivalTable", (0, 0, 0))], "wave5", az=-45)
item("Scarecrow", [("SM_Decor_Scarecrow", (0, 0, 0))], "wave5", az=-50, el=15)
item("WindChimes", [("SM_Decor_WindChimes", (0, 0, 50))], "wave5", az=-50, el=10)
item("VillageMailbox", [("SM_Decor_VillageMailbox", (0, 0, 0))], "wave5", az=-50, el=15)

# ---- wave 6: town
for _n, _p in (("TownCottageA", "SM_Town_CottageA"), ("TownCottageB", "SM_Town_CottageB"), ("TownCottageC", "SM_Town_CottageC"), ("TownWell", "SM_Town_Well"), ("TownMarketStall", "SM_Town_MarketStall"),
               ("TownPlanter", "SM_Town_Planter"), ("TownBench", "SM_Town_Bench"), ("TownNoticeBoard", "SM_Town_NoticeBoard"), ("TownCart", "SM_Town_Cart"), ("TownBridge", "SM_Town_Bridge")):
    item(_n, [(_p, (0, 0, 0))], "town", az=-45, zoom=.8)
item("TownLampPost", [("SM_Town_LampPost", (0, 0, 0)), ("SM_Town_LampPost_Glow", (0, 0, 0))], "town")
item("TownPicketFence", [("SM_Town_PicketFence", (0, -50, 0)), ("SM_Town_PicketFence", (0, 50, 0)), ("SM_Town_PicketFenceGate", (0, 150, 0))], "town", az=-45)

# ---- wave 7: crops
for _c in ("Mushroom", "Glowberry", "Potato", "Sunflower"):
    for _s in (0, 1, 2, 3): item(f"{_c}_S{_s}", [(f"SM_{_c}_S{_s}", (0, 0, 0))] + ([("SM_Glowberry_S3_Glow", (0, 0, 0))] if (_c, _s) == ("Glowberry", 3) else []), "crops7", az=-40, zoom=.8 if _c != "Sunflower" else 1)
    item(f"{_c}_Belt", [(f"SM_{_c}_Belt", (0, 0, 0))], "crops7", zoom=.4)
    item(f"{_c}_Fruit", [(f"SM_{_c}_Fruit", (0, 0, 20 if _c == "Glowberry" else 0))], "crops7", zoom=.4)
    item(f"CrateFull_{_c}", [("SM_Belt_Straight", (-100, 0, 0)), (f"SM_CrateFull_{_c}", (0, 0, 0)), ("SM_Belt_Straight", (100, 0, 0))], "crops7", zoom=.85)
for _c in ("Tomato", "Carrot", "Strawberry", "Chili", "Pumpkin", "Glowcap"):
    item(f"CrateFull_{_c}", [("SM_Belt_Straight", (-100, 0, 0)), (f"SM_CrateFull_{_c}", (0, 0, 0)), ("SM_Belt_Straight", (100, 0, 0))], "crates6", zoom=.85)

# ---- wave 8 (MACHINES brief)
item("GrowLamp", [("SM_Mac_GrowLamp", (0, 0, 0)), ("SM_Mac_GrowLampGlow", (0, 0, 0))], "wave8", az=-40, zoom=.9)
item("Composter", [("SM_Mac_Composter", (0, 0, 0)), ("SM_Mac_CompostFill", (0, 0, 52))], "wave8", az=-40)
item("FertiliserSack", [("SM_Item_Fertiliser", (0, 0, 0))], "wave8", az=-40, zoom=.4)

# ---- wave 9 (BUILDER brief)
item("BeltCounter", [("SM_Belt_Counter", (0, 0, 0))], "wave9", az=-35, el=25)
item("BeltTunnel", [("SM_Belt_Straight", (-100, 0, 0)), ("SM_Belt_TunnelIn", (0, 0, 0)), ("SM_Belt_TunnelOut", (100, 0, 0)), ("SM_Belt_Straight", (200, 0, 0))], "wave9", az=-35, zoom=.85)

# ---- cave margin props
for _n in "ABCDE": item(f"Boulder{_n}", [(f"SM_Rock_Boulder_{_n}", (0, 0, 0))], "rocks", az=-40, zoom=.8)
for _n in "ABC": item(f"Stalagmites{_n}", [(f"SM_Rock_Stalagmites_{_n}", (0, 0, 0))], "rocks", az=-40, zoom=.8)
item("PuddleA", [("SM_Rock_Puddle_A", (0, 0, 0))], "rocks", el=60)
item("PuddleB", [("SM_Rock_Puddle_B", (0, 0, 0))], "rocks", el=60)
item("RockMushrooms", [("SM_Rock_MushroomCluster", (0, 0, 0)), ("SM_Rock_MushroomCluster_Glow", (0, 0, 0))], "rocks", az=-40)
item("RockCrystals", [("SM_Rock_CrystalCluster", (0, 0, 0)), ("SM_Rock_CrystalCluster_Glow", (0, 0, 0))], "rocks", az=-40)
