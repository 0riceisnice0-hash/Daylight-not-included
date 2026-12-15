# FACTORYART: interface note (Beta 2)

Owner: FACTORYART. Folders: `Art/factory3/**` (Blender scripts), `Art/export/factory3/**` (FBX, `manifest.json`, `icons/`).
Rebuild all: `D:\blender\blender.exe -b -P Art/factory3/build.py` (or `... -- Name` for a filter). Pictures: `f3_preview.py -- sheet <group>|icons|view <Item>`.
Status: `docs/status/FACTORYART.md`. Crop beds, plants and belt items are CROPS' (`Art/crops`); the hut, lift and the sell chute itself are HOME's.

## Numbers everyone relies on (agreed in messages with BUILDER and MACHINES)
- Cell 100 cm, level 100 cm. Mesh origin = footprint bottom centre at the level floor, unless a part is marked "pivot" (origin = its joint) or "actor frame".
- **Belt rubber top = 30 cm above the level floor.** Rail top 36. Rubber 60 cm wide. Frame underside 8 (chassis) with 8 cm feet.
  The harvester drops items at z = 30 of the belt cell. Items sit on z 30 (their origin is their underside).
- +X = forward / flow / "front". Yaw 0 faces +X. Deck tops are exactly z = 100 (the next level's floor).
- FBX: forward Y, up Z, Unreal cm. Every mesh in the manifest has `bounds_min/bounds_max`, `sockets`, `pivots` (cm, in the mesh's own frame).
- Rubber UV: **v in metres along the flow**; the material (`M_Fac_Rubber`) scrolls `Tread + Speed*Time`, custom primitive data 0 and 1, as before.
- Tilting/ mirroring: the belt turn comes in one hand; mirror in Y (scale Y -1) for the other.

## Belts (BUILDER's names)
| Mesh | Footprint | Notes |
|---|---|---|
| `SM_Belt_Straight` | 1x1x1 | Frame + rubber in one mesh, two material groups. Flow +X. in (-50,0,30), out (50,0,30) |
| `SM_Belt_Turn` | 1x1x1 | Fed from -Y, leaves +X (a LEFT turn), quarter circle radius 50 about (50,-50). Mirror Y for the right turn. (BUILDER's note said the centre was (-50,-50): that does not match a feed from -Y; it is (50,-50), as yesterday's corner) |
| `SM_Belt_Ramp` | 2x1x2 | Origin at the centre of the 2 cells, low level. Entry z 30 at x -100, exit z 130 at x +100. Yaw 180 = ramp down. High end has no feet: add a support at x 60..100 |
| `SM_Belt_SupportTop` / `SM_Belt_SupportLeg` / `SM_Belt_SupportFoot` | 1x1 | Replaces the single scalable support (stretching would squash the details). **Top**: origin = top of the cross bar, place at z = 100*level + 8 (just under the belt chassis), hangs 40. **Leg**: origin = top, hangs 100, plain, stack or scale Z. **Foot**: origin at the ground. Legs stand at y +-47, so a ground belt along X passes between them; yaw 90 for belts along Y |
| `SM_Belt_Merger` | 1x1x1 | In: -X, -Y, +Y. Out: +X. Teal corners. Rubber arms already flow inward |
| `SM_Belt_Splitter` | 1x1x1 | In -X. Out +X, +Y, -Y (alternate). Orange corners, yellow diamond hub |
| `SM_Crate` + `SM_Crate_Fill` | 1x1x1 | In -X and out +X at z 30 through slots; fill pile pivot (0,0,10), scale Z 0..1 |
| `SM_Belt_ChuteMouth` | 1x1x1 | Belt end with hopper and "SELL" board. In (-50,0,30); throat/drop at (44,0,22). The cream board stands at x 53, i.e. 3 cm into the next cell: HOME's chute should meet x = +50 |
Corner/merger/splitter pieces have no yaw variants: rotate in 90 degree steps.

## Machines (MACHINES' names and sizes, `docs/design/MACHINES.md`)
- Generator: `SM_Mac_GenBase` (200x200, hinge socket (0,0,70), cable (0,0,45)), `SM_Mac_GenPanel` (pivot = centre, rest = face UP +Z, keep tilt within 50 degrees so the low edge clears the base), `SM_Mac_GenDial` (actor frame, dial centre (101.5,60,55)), `SM_Mac_Needle` (pivot at root, rest = up, rotates about X, sweep +-125), `SM_Mac_Lamp` (origin = bulb, socket (98,-60,55)).
- `SM_Mac_Pylon` 270 tall, cable socket (0,0,260); `SM_Mac_PylonGlow` (actor frame, M_Fac_Strip Power) ring at z 236.
- `SM_Mac_Battery` 80x80x90; `SM_Mac_BatteryGauge` pivot at the bar bottom (40.6,0,22), scale Z 0..1 (full 54).
- Harvester (rest pose = arm straight out along +X; Unreal pitch positive lifts the tip):
  `SM_Mac_HarvBase` (turret socket (0,0,30)) -> `SM_Mac_HarvTurret` (yaw about Z at (0,0,30); shoulder at its local (0,0,28)) -> `SM_Mac_HarvUpper` (pivot shoulder, **70 long**, elbow (70,0,0)) -> `SM_Mac_HarvFore` (pivot elbow, **62 long**, palm; finger roots (68,+-8,0), grip point (86,0,0)) -> `SM_Mac_HarvClaw` (ONE finger for +Y, pivot at root, axis Z; mirror in Y for the other; yaw +25 opens).
  Changed from your table: upper 55 -> 70 and forearm 45 -> 62: from the shoulder (z 58) the arm must reach the centre of a diagonal bed (141 cm) with the claw. Reach straight out = 70+62+22 = 154.
- Sprinkler: `SM_Mac_SprBase` (head socket (0,0,50)), `SM_Mac_SprHead` (spins about Z, nozzle tips (+-15,0,8)).
- `SM_Mac_Unplugged` card 30x4x30 facing +X (M_Fac_Lamp State .5).

## Optics (stack: Base -> Yoke at z 40 yaws about Z -> frame/glass at z 64 pitch about Y; optical axis +X of the pitched part)
All 1x1, under 100 cm, so they fit one level. Shared `SM_Opt_Base` (yaw socket (0,0,40)).
- Mirror: `SM_Opt_YokeMirror`, `SM_Opt_MirrorFrame`, `SM_Opt_MirrorGlass` (62x62 quad exactly on plane x=0, normal +X, M_Glass_Mirror).
- Splitter: `SM_Opt_YokeSplitter`, `SM_Opt_SplitterFrame`, `SM_Opt_SplitterGlass` (1.2 slab on x=0, M_Fac_GlassHalf).
- Lens: `SM_Opt_YokeLens`, `SM_Opt_LensRing`, `SM_Opt_LensGlass` (axis X, light passes along X, radius 29.5).
- Prism: `SM_Opt_YokePrism`, `SM_Opt_PrismCradle`, `SM_Opt_PrismCrystal` (square bipyramid, 60 long on X).
- Diffuser: `SM_Opt_DiffBase` (dome socket (0,0,50)), `SM_Opt_DiffDome` (origin = dome base, r 36, material M_Fac_GlassFrost, custom data 0 = Glow).

## Structures and decor
- `SM_Scaffold` 1x1x1 (deck top z 100), `SM_Scaffold_Ladder` (against +X, rails to z 114), `SM_Platform` 2x2 (deck top z 100, on legs), `SM_Platform_Deck` (deck only, z 84..100), `SM_Stairs` 2x1 (climb +X, first tread z 20, top z 100, handrails to 160).
- `SM_Decor_Lantern` (+ `SM_Decor_Lantern_Glow`, M_Fac_Lamp State .5; light socket (0,0,76)), `SM_Decor_Sign` (cream label panel 56x24 at x 3.4, centre (3.8,0,74)), `SM_Decor_FlowerPot`, `SM_Decor_Bench` (100 wide along Y, sit facing +X), `SM_Decor_FenceStraight` / `FenceCorner` / `FencePost`, `SM_Decor_PathTile` (100x100x4).
- Crop beds: not mine (CROPS: `Art/crops`).

## Wear, grime and decor (added after the first pass)
- Meshes carry a vertex colour layer `Col` (linear, per face corner): R = grime multiplier (darker towards the floor, mottled), G = edge wear on bevel faces. Only `M_Fac_Paint` and `M_Fac_Steel` read it (`ue_import.py`); every other material ignores it. These two replace `M_MetalPainted`/`M_Metal` on all factory3 meshes (rougher, no emissive, base colour x0.8) because the shared ones made bevel edges bloom.
- Decor is jittered by hand: each box has a fraction of a degree of wobble. New: `SM_Decor_Rug` (92 x 92, walkable, item id Rug), `SM_Decor_Moss` (optional actor-frame tuft), bench cushion, mossy path tiles.

## Materials
Existing: `M_MetalPainted` (4x4 palette), `M_Metal`, `M_Wood`, `M_Glass_Mirror`, `M_Fac_Rubber`, `M_Fac_Lamp` (State, Blink), `M_Fac_Strip` (Power), `M_Fac_Solar` (Output).
New in `Art/factory3/ue_import.py`: `M_Fac_Glass` (clear, translucent), `M_Fac_GlassHalf` (half-silvered), `M_Fac_GlassFrost` (milky dome, Glow), `M_Fac_Soil` (placeholder for the pot). Rubber/lamp/strip/solar are re-made from `Art/factory/import_factory.py` so the area is self-contained.

## Icons
`Art/export/factory3/icons/T_Icon_<Item>.png`, 256 px, transparent, 3/4 view. Named by PROGRESSION's item ids (47+ files incl. CropBed, Rug, seeds, produce, tools). Earlier descriptive names also exist:
BeltStraight, BeltTurn, BeltRamp, BeltMerger, BeltSplitter, BeltSupport, StorageCrate, SellChute, Mirror, Splitter, Prism, Diffuser, Lens, SolarGenerator, PowerPylon, Battery, Harvester, Sprinkler, Scaffold, Platform, Stairs, Lantern, Sign, FlowerPot, Bench, Fence, PathTile.

## Needs
- INTEGRATOR: nothing more than the build already does (areas include factory3); materials via `ue_import.py`.
- BUILDER/MACHINES: confirm belt z 30 and the support split; MACHINES the longer arm.

## Wave 2 (Process V4) meshes, Art/factory3/f3_wave2.py
Suggested item ids: CompostBin, RainBarrel, Trellis, HangingLantern, Signpost, FarmSign, CatBed, BeltLamp, BeltSorter, MirrorMotor.
Meshes: SM_Decor_CompostBin, SM_Decor_RainBarrel (tap socket), SM_Decor_Trellis, SM_Decor_HangingLantern(+_Glow), SM_Decor_Signpost, SM_Decor_FarmSign, SM_Decor_CatBed, SM_Decor_BeltLamp(+_Glow), SM_Belt_Sorter (in -X, match out +X, other out +Y, dial pivot (0,0,86)), SM_Mac_MirrorMotor (spindle pivot (0,0,30)). Icons: Art/export/factory3/icons/T_Icon_<Item>.png. Sockets/pivots are in manifest.json. Blender-checked only, not yet seen in engine.

## Wave 3 (tiers and far-end biome), Art/factory3/f3_wave3.py
Tiers (same pivots/sockets as the base part, so swap the mesh): SM_Opt_MirrorFrame_Tin / _Silvered / _Polished / _Sunglass (glass shared: SM_Opt_MirrorGlass; grey tin, brass+teal, polished silver+navy, gold with ruby crowns). Upgraded SM_Belt_Straight_T2, SM_Mac_HarvBase_T2 + SM_Mac_HarvHousing_T2 (other arm parts shared), SM_Mac_GenBase_T2 + SM_Mac_GenPanel_T2.
Biome (kind "biome"): SM_Biome_GlowcapGrove (+_Glow, M_Fac_Lamp), SM_Biome_CrystalCluster (+_Glow; crystals M_Fac_Glass), SM_Biome_Rails (100 long, gauge 60, in/out sockets), SM_Biome_MineCart (sits on rails at z 6 above the rail origin), SM_Biome_Shoring, SM_Biome_PoolRim (2x2) + SM_Biome_PoolWater (M_Fac_GlassHalf, place at rim origin).
Icons: T_Icon_MirrorTin/Silvered/Polished/Sunglass, BeltStraightT2, HarvesterT2, SolarGeneratorT2, GlowcapGrove, CrystalCluster, MineCart, CollapsedShoring, PoolRim. Blender-checked only.

## Wave 4 (hut interior and home upgrades), Art/factory3/f3_wave4.py
SM_Decor_SeedRack, SM_Decor_ToolBoard, SM_Decor_Radio (dial/speaker sockets), SM_Decor_Kettle, SM_Decor_Armchair, SM_Decor_WallClock (hands pivot), SM_Decor_HerbBundle, SM_Decor_WindowBox. Suggested ids: SeedRack, ToolBoard, Radio, Kettle, Armchair, WallClock, HerbBundle, WindowBox. HOME already owns Stove, Shelves, Bed, Rug, Workbench, so none of these duplicate those. Wall pieces have their back on +X and face -X. Mirror tiers: Tin is now dull grey with rivets; Silvered bright with a thin brass line; Polished steel-blue with navy; Sunglass gold.

## Wave 5 (celebration decor), Art/factory3/f3_wave5.py
SM_Decor_Bunting (200 long on Y, end sockets), SM_Decor_FestivalTable (2x1), SM_Decor_Scarecrow, SM_Decor_WindChimes (hook origin, sway pivot), SM_Decor_VillageMailbox (flag pivot). Ids: Bunting, FestivalTable, Scarecrow, WindChimes, VillageMailbox. Note for icons: -X-facing items (wave 4 wall pieces) are previewed from az 140. Wave 4 icons fixed (clock now a proper face-on disc).

## Wave 6 (town above the cave), Art/factory3/f3_wave6.py, kind "town"
SM_Town_CottageA (2x2), CottageB (2x3), CottageC (1x2, tall), Well, MarketStall, LampPost (+_Glow), PicketFence (100 on Y, in/out sockets), PicketFenceGate, Planter, Bench, NoticeBoard, Cart, Bridge (200 long on X, in/out sockets, arch). All face +X; cottage shells are open at the back and at the front gable. Ids: TownCottageA/B/C, TownWell, TownMarketStall, TownLampPost, TownPicketFence, TownPlanter, TownBench, TownNoticeBoard, TownCart, TownBridge. Contact sheet: Screenshots/_agents/FACTORYART/contact sheet - town.png.

## Wave 6 fixes and wave 7
Town: cottage front gables are now closed; SM_Town_Bridge is an arched stone footbridge (200 long on X, deck 36..64).
Wave 7 (Art/factory3/f3_wave7.py): sell crates for the six existing crops, SM_CrateFull_Tomato/Carrot/Strawberry/Chili/Pumpkin/Glowcap (SM_Crate with a produce heap, same origin and footprint). Also built but ON HOLD (CROPS and the lead decide; user said more features is not better): extra crops Mushroom, Glowberry (+_S2_Glow), Potato, Sunflower, each SM_<Crop>_S0..S2 + _Belt + SM_CrateFull_<Crop>. They are exported but nothing wires them.

## Wave 7 update (lead decision: extra crops go in)
Mushroom, Glowberry, Potato, Sunflower now match CROPS' naming: SM_<Crop>_S0..S3 (S3 ripe), SM_<Crop>_Fruit, SM_<Crop>_Belt (+ SM_Glowberry_S3_Glow). Fruit origin: stem tip for Glowberry, base for the others. SM_CrateFull_<Crop> for all ten crops. Icons T_Icon_<Crop>_S0..S3/_Fruit/_Belt and T_Icon_CrateFull_<Crop> rendered. Known weak: sunflower head reads small/edge-on at icon angle; herb bundle cone.

## Waves 8-9
SM_Mac_GrowLamp(+Glow), SM_Mac_Composter(+CompostFill), SM_Item_Fertiliser, SM_Belt_Counter, SM_Belt_TunnelIn/Out. See docs/status/FACTORYART.md for sockets.
