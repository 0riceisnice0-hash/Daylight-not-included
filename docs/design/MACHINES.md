# MACHINES: interface note (Beta 2)

Owner: MACHINES. Folder: `Source/DNI/Machines/**` (one module, nothing in Build.cs). Player-facing rules and numbers: `docs/MACHINES.md`.
Status: `docs/status/MACHINES.md`. Everything here may change a little as the other notes land; this file is kept current.

## What I provide

### Power network (for anyone who wants a machine to use or make power)
`Machines/DNIPowerComponent.h`, `Machines/DNIPowerSubsystem.h`

```cpp
enum class EDNIPowerRole : uint8 { Consumer, Generator, Storage, Pylon };

// Add to any actor. It joins a network by itself at BeginPlay and leaves at EndPlay. Move it: call Relink().
UCLASS() class UDNIPowerComponent : public USceneComponent   // its location is the cable socket
{
    EDNIPowerRole Role;
    float LinkCells;                 // hub reach in cells: Pylon 8, Generator 3, Battery 3, Consumer 0
    void  SetDemand(float Watts);    // Consumer: what it wants this moment (e.g. harvester 10 working, 1 idle)
    void  SetSupply(float Watts);    // Generator: what it makes this moment
    float GetPowerFactor() const;    // 0..1, share of its demand delivered last step
    bool  HasPower() const;          // factor >= 0.25 (below that a machine stops and shows the unplugged icon)
    int32 GetNetworkId() const;      // INDEX_NONE when not connected to anything
    void  Relink();                  // after a move
};

UCLASS() class UDNIPowerSubsystem : public UTickableWorldSubsystem
{
    struct FDNIPowerNetInfo { float Supply, Demand, Delivered, Stored, Capacity; int32 Nodes, Generators, Consumers; };
    bool  GetNetInfo(int32 NetworkId, FDNIPowerNetInfo& Out) const;
    bool  GetNetInfoFor(const AActor* Actor, FDNIPowerNetInfo& Out) const;   // for HUD hints and the build ghost
    // Ghost preview: where a cable would go if a node of this role were placed here (cells), for drawing a dashed line.
    bool  PreviewLink(const FVector& SocketAt, EDNIPowerRole Role, FVector& OutOtherEnd) const;
    static float RangeCm();          // 800: pylon reach
};
```
Rules:
- **Links.** Pylons link to every pylon within 8 cells (cable socket to cable socket, 3D). Every other node links to the **nearest pylon within
  8 cells**; with none in reach, to the nearest generator or battery within **3 cells** (their built-in socket), so a harvester placed right
  next to a generator just works. Generators and batteries also link to each other within 3 cells. Every link is a drawn cable.
- **Networks** are the connected groups. Rebuilt only when a node is added, removed or moved (spatial hash in 8-cell buckets; cheap at
  thousands of nodes). Supply and demand are summed per network ten times a second.
- **Balance per step:** supply S, demand D. Surplus charges batteries (each up to 40 W); a deficit drains them (each up to 40 W). Delivered
  factor f = min(1, (S + drained) / D). Every consumer on the network gets the same f. A machine runs at speed f; below 0.25 it stops.
- **Saved:** each battery saves its charge; machines save their own state; links and networks are rebuilt on load (they follow from positions).
- **Cables** sag (catenary, 4% of span) between sockets, drawn as instanced segments: copper when dead, warm and glowing when live
  (`M_Fac_Strip`, Power 0/1, until FACTORYART's cable material exists).

### Buildables (all derive from BUILDER's buildable base, footprints in cells)
| Class | Item id | Footprint | Power | Notes |
|---|---|---|---|---|
| `ADNISolarGenerator` | `SolarGenerator` | 2 x 2, 1 level | makes credited light x 100 W (x upgrade) | Panel on a tilting frame, dial needle, glow lamp. Receiver through OPTICS. Replaces Factory's DNISolarPanel |
| `ADNIPowerPylon` | `PowerPylon` | 1 x 1, 3 levels tall (thin) | hub, 8 cells | Cable socket at z 260 |
| `ADNIBattery` | `Battery` | 1 x 1, 1 level | stores 6000 J (10 min of a busy harvester), 40 W in or out | Gauge on the front |
| `ADNIHarvester` | `Harvester` | 1 x 1, 1 level (arm reaches 2) | 10 W working, 1 W idle | Picks ripe fruit in the 8 cells around it, drops onto the belt in the cell it faces, at belt height |
| `ADNISprinkler` | `Sprinkler` | 1 x 1, 1 level | 5 W spraying, 0.5 W idle | Waters beds within 2 cells (5 x 5) |
| `ADNIPlanter` | `Planter` | 1 x 1, 1 level | 6 W planting, 0.5 W idle | Replants empty beds in the 8 cells from its hopper (40 seeds, E with seeds in hand loads it) |
| `ADNIGrowLamp` | `GrowLamp` | 1 x 1, 2 levels | 25 W | 0.028 beam per cell (tomatoes about half sunlit speed), straight down, on the 3 x 3 through OPTICS' `RegisterCellLight` / `UpdateCellLight`; dark without power. Pink-violet glow panel + spot light |
| `ADNIComposter` | `Composter` | 1 x 1, 1 level | none | A belt end (BUILDER's `ADNIBeltPiece`, like the crate): takes produce (`DNICrops::FromProduce`), 4 -> 1 `Fertiliser` in 20 s, holds 16 produce / 10 sacks; sacks leave by its front onto a belt, or E takes them |
| `ADNIMirrorMotor` | `MirrorMotor` | 1 x 1, 1 level | 4 W turning, 0.5 W holding | Drives the nearest aimable optic within 160 cm (OPTICS' `IDNIAimable`: `GetBeamDirection` / `AimBeam`), 12 deg/s, to keep its beam on a target: generators nearest first, then beds, within 30 m. E steps to the next target, then off. Holds when the optic is dark or at its joint limit |

Planter: also holds up to 10 Fertiliser (E with fertiliser in hand) and feeds each bed it plants (CROPS' `ADNICropBed::FertiliseAuto`, +25% growth for 5 harvests).

Upgrade looks: at PROGRESSION tier 2+ (`Upgrade.HarvesterSpeed`, `Upgrade.GeneratorEfficiency`) the harvester base/housing and the
generator base/panel swap to FACTORYART's `_T2` meshes (same pivots), checked about once a second (`ADNIMachine::UpdateTier`).
Game log: one line per class, `Machines art: <class> uses FACTORYART meshes / STAND-INS (...)`, shows which art path each took.

Facing: yaw 0 faces +X. The harvester's output cell is its cell + facing.

### Self-test and debug
- `dni.Machines.SelfTest` builds a test rig near the given spot (generator, pylon chain, harvester, sprinkler, beds and a belt), runs it,
  writes `Saved/machines_selftest.txt` and leaves the rig standing for pictures (`dni.Machines.SelfTest clear` removes it).
- `dni.Machines.Debug 1` draws networks, link ranges and per-network watts in the world.
- `dni.Machines.Bench N` times the network with N nodes.

## What I need

### From BUILDER (Factory)
1. The buildable base: footprint in cells and levels, `GetCell()`, `GetLevel()`, facing (0..3), and a way for my classes to declare their
   spec (a virtual or a table entry I can ask you to add: `SolarGenerator` 2x2, `PowerPylon`, `Battery`, `Harvester`, `Sprinkler`, all 1x1).
2. **Belt insert API**: given a cell and level, is there a belt (or crate, chute, any item sink) whose input accepts an item from a
   neighbouring cell, and put one on it:
   `bool CanAcceptItem(FIntVector CellAndLevel, FIntPoint FromCell)` and `bool InsertItem(FIntVector CellAndLevel, FName Item, FIntPoint FromCell, const FVector& DropAt)`.
   The harvester holds the fruit (waits) while the belt is full. Belt surface height: 30 cm above the level floor (CONTRACT_V3); please confirm.
3. **Retiring DNISolarPanel**: belts need no power any more, so `ADNISolarPanel`, panel power sharing in `UDNIFactorySubsystem` and the
   `SolarPanel` item go. My `ADNISolarGenerator` takes its place. Its meshes `SM_Fac_SolarStand/Face/Needle/Lamp` and materials `M_Fac_Solar`,
   `M_Fac_Lamp`, `M_Fac_Strip` I reuse as stand-ins until FACTORYART's machine meshes exist, so please do not delete those assets.
4. Picking up, undo and occupancy as for any buildable (my actors register through your base; nothing extra).

### From CROPS
For the harvester and sprinkler, by cell (beds are 1x1, one plant each):
- `FindBedAt(FIntVector CellAndLevel)` returning the bed (or an interface on it), then on it:
  - `bool IsRipe() const` (has at least one fruit ready),
  - `FVector GetRipeFruitLocation() const` (where the arm should reach),
  - `FName Harvest()` (takes one ripe fruit; returns the item id, e.g. `Tomato`, or None) and the plant regrows or empties as by hand,
  - `float GetMoisture() const` and `void AddWater(float Amount)` (Amount as a share of a fully soaked bed).
- Optional: `HideFruit(bool)` so the fruit vanishes from the plant at the moment the claw closes (I then draw it in the claw).

### From OPTICS
- In use: `RegisterVolume` / `UpdateVolume` / `RegisterCells` / `GetCredit` for the generator; `IDNIAimable` and
  `ADNIOpticStand::GetIncomingDirection(&Power)` for the mirror motor (all through `DNIMachineLinks`).
- The receiver API: register a receiver volume (my 2x2 panel face) and read its credited power each solve, 1.0 = full sun beam.
  Today I use `UDNIOpticsSubsystem::RegisterReceiver` + `IDNILightReceiver::ReceiveLight`, which works; I will follow your new call if it changes.

### From FACTORYART (meshes, origin at footprint bottom centre, +X = facing, cm)
| Mesh | Size | Parts and pivots |
|---|---|---|
| `SM_Mac_GenBase` | 200 x 200 x 45 | Frame and feet. Socket for the panel hinge at (0, 0, 70) |
| `SM_Mac_GenPanel` | 180 x 180 x 8 | Pivot at its centre; I tilt it to face the light. Material slot 0 = cells (`M_Fac_Solar`, CPD 0 Output) |
| `SM_Mac_GenDial` | 24 x 6 x 24 | Dial face on a post, at (95, 60, 55) facing +X |
| `SM_Mac_Needle` | 1.5 x 2.5 x 10 | Pivot at the needle root; rotates about X |
| `SM_Mac_Lamp` | 12 x 12 x 12 | Glow bulb, `M_Fac_Lamp` (CPD 0 State, 1 Blink) |
| `SM_Mac_Pylon` | 40 x 40 x 270 | Timber pole with brass insulator; cable socket at (0, 0, 260) |
| `SM_Mac_HarvBase` | 80 x 80 x 26 | Plinth. Turret pivot at (0, 0, 26). A small lip on +X shows which way it faces |
| `SM_Mac_HarvTurret` | 46 x 46 x 18 | Turns about Z, origin at its bottom centre |
| `SM_Mac_HarvHousing` | 22 x 30 x 34 | On the turret; shoulder pivot at (0, 0, 44) relative to the turret origin (70 above the floor) |
| `SM_Mac_HarvUpper` | 80 long along +X, ~10 thick | Origin at the shoulder; elbow at (80, 0, 0) |
| `SM_Mac_HarvElbow` | 15 dia, axis along Y | Origin at the elbow |
| `SM_Mac_HarvFore` | 72 long along +X, ~8 thick | Origin at the elbow; wrist at (72, 0, 0) |
| `SM_Mac_HarvHand` | 8 x 16 x 12 | Origin at the wrist; the hand points along +X (I turn it to point down) |
| `SM_Mac_HarvClaw` | 15 long along +X, one finger | Origin at its root, 5 cm out from the wrist, 5 cm to each side; I use two, opening about Z |
| `SM_Mac_SprBase` | 56 x 56 x 8 | Foot plate (and `SM_Mac_SprPost`, 9 dia, up to 58) |
| `SM_Mac_SprHead` | 18 dia x 9 | Spins about Z, origin at (0, 0, 58). Nozzle arms `SM_Mac_SprNozzle` 26 long |
| `SM_Mac_PlanterBase` / `Hopper` / `Chute` | 64 x 64 x 30 / 44 dia x 40 / 62 long | Planter: chute swivels about Z at 78 and tips about Y, origin at its root |
| `SM_Mac_Battery` | 80 x 80 x 90 | Cabinet; gauge window on +X |
| `SM_Mac_Unplugged` | 30 x 4 x 30 | Plug icon card, emissive amber, faces +X (I billboard it) |
Until they exist, every part has an engine-shape stand-in of the same size, so nothing waits on art.

### From AUDIO (`PlaySfx(Name, Location)`)
`Machine_PowerOn`, `Machine_PowerOff`, `Pylon_Link` (a small zap when a cable joins), `Harvester_Servo` (short whirr, per move),
`Harvester_Grab` (snip and clack), `Harvester_Drop` (soft thunk on rubber), `Sprinkler_Spray` (2-3 s hiss), `Generator_Hum` (loop, volume
follows output: I need a loop call, e.g. `PlayLoop(Name, AttachTo)` returning the audio component), `Battery_Full` (chime).

### From PROGRESSION (`Core/DNIGame.cpp`)
Item defs (Buildable kind, ActorClass `/Script/DNI.DNI<Class>`): SolarGenerator, PowerPylon, Battery, Harvester, Sprinkler (and Planter later).
Upgrades I read: `HarvesterSpeed` (level n: cycle time / (1 + 0.25 n)), `GeneratorEfficiency` (output x (1 + 0.2 n)). Tell me how to read the
level (a counter on UDNIFarmState, e.g. `Upgrade.HarvesterSpeed`, is what I assume).
Milestones I can raise: `FirstPower` (a machine got power), `FirstAutoHarvest` (a harvester put a fruit on a belt).

### From UI
Nothing required: machines show their state in the world (lamp, dial, unplugged icon) and in `GetInteractHint`
("Harvester: working, 10 W. Network 64 W made / 11 W used"). If you want a power overlay or tooltip, use `GetNetInfoFor`.
