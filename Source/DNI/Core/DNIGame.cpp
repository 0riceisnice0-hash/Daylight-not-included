#include "Core/DNIGame.h"
#include "Core/DNIItemIds.h"

#define LOCTEXT_NAMESPACE "DNIItems"

// THE ITEM TABLE. Owned by PROGRESSION. Prices come from tools/econ_sim.py (docs/ECONOMY.md); `python tools/econ_sim.py --check` reads
// the rows below, so keep exactly one item per line in the form { Id, LOCTEXT(..), LOCTEXT(..), K::Kind, Price, Sell, Stack, Requires, Class }.
// Requires is a milestone: FirstSale, FirstAim, or a reputation level (Rep2..Rep5, see DNIReputation in DNIStoryData.h).
// Seeds and buildables are bought at the lift or paid on placement. Produce is sold at the chute. Upgrades live in Story/DNIUpgrades.cpp.

namespace DNIItems
{
	bool IsReleased(FName Id)
	{
		// VALLEY (FARM, 20 Dec): only what the valley's first route has been seen working with is on sale or in the build menu (the user:
		// "don't fill the build menu with untested machines"). The rest of the table stays for the cave/archive and for later; add an id
		// here only once it has been played on the valley map. Relay (OPTICS' rooftop relay) is priced but WAITING: not yet played on the map.
		static const TSet<FName> Valley = {
			HandMirror, WateringCan, TomatoSeed, Tomato,
			TEXT("CropBed"), MirrorMount, Splitter,
			TEXT("SolarGenerator"), TEXT("Harvester"), TEXT("PowerPylon"), Conveyor,
		};
		return Valley.Contains(Id);
	}

	static TArray<FDNIItemDef> MakeDefs()
	{
		using K = EDNIItemKind;
		TArray<FDNIItemDef> Defs = {
			// ---- tools (not sold)
			{ HandMirror, LOCTEXT("HandMirror", "Hand mirror"), LOCTEXT("HandMirrorB", "Stand in a patch of sunlight and point it at your beds. Hold right mouse for a steady aim."), K::Tool, 0, 0, 1 },
			{ WateringCan, LOCTEXT("WateringCan", "Watering can"), LOCTEXT("WateringCanB", "Fill it at the trough, then water each bed."), K::Tool, 0, 0, 1 },
			// ---- seeds
			{ TomatoSeed, LOCTEXT("TomatoSeed", "Tomato seeds"), LOCTEXT("TomatoSeedB", "Reliable and cheerful. Grows back after picking."), K::Seed, 2, 0, 50 },
			{ CarrotSeed, LOCTEXT("CarrotSeed", "Carrot seeds"), LOCTEXT("CarrotSeedB", "Quick and cheap. One carrot, then the bed is empty. Sometimes gives a seed back."), K::Seed, 1, 0, 50, DNIMilestones::Rep2 },
			{ StrawberrySeed, LOCTEXT("StrawberrySeed", "Strawberry seeds"), LOCTEXT("StrawberrySeedB", "Happy in dim light. Many small berries, and they grow back."), K::Seed, 6, 0, 50, DNIMilestones::Rep3 },
			{ ChiliSeed, LOCTEXT("ChiliSeed", "Chili seeds"), LOCTEXT("ChiliSeedB", "Wants strong light. Pays well for it."), K::Seed, 14, 0, 50, DNIMilestones::Rep4 },
			{ PumpkinSeed, LOCTEXT("PumpkinSeed", "Pumpkin seeds"), LOCTEXT("PumpkinSeedB", "Slow. One enormous fruit. Worth the wait."), K::Seed, 30, 0, 20, DNIMilestones::Rep5 },
			{ GlowcapSeed, LOCTEXT("GlowcapSeed", "Glowcap spores"), LOCTEXT("GlowcapSeedB", "Grows in the dark and sulks in strong light. For the far end of the hall."), K::Seed, 22, 0, 20, DNIMilestones::Rep5 },
			{ MushroomSeed, LOCTEXT("MushroomSeed", "Mushroom spores"), LOCTEXT("MushroomSeedB", "Cheap and slow. Happy in the gloom at the edge of the light."), K::Seed, 3, 0, 20, DNIMilestones::Rep2 },
			{ PotatoSeed, LOCTEXT("PotatoSeed", "Seed potatoes"), LOCTEXT("PotatoSeedB", "Dull to look at, dependable to own. Dig them up."), K::Seed, 4, 0, 20, DNIMilestones::Rep3 },
			{ GlowberrySeed, LOCTEXT("GlowberrySeed", "Glowberry cuttings"), LOCTEXT("GlowberrySeedB", "Berries that glow faintly. The cave approves."), K::Seed, 16, 0, 20, DNIMilestones::Rep4 },
			{ SunflowerSeed, LOCTEXT("SunflowerSeed", "Sunflower seeds"), LOCTEXT("SunflowerSeedB", "Wants a lot of sunlight. A great deal. Plant it in the beam."), K::Seed, 25, 0, 20, DNIMilestones::Rep5 },
			{ Fertiliser, LOCTEXT("Fertiliser", "Fertiliser"), LOCTEXT("FertiliserB", "Sprinkle on a bed: 25% faster growth for its next 5 harvests."), K::Seed, 6, 0, 50, DNIMilestones::FertiliserUnlocked },
			// ---- produce (sold at the chute)
			{ Tomato, LOCTEXT("Tomato", "Tomato"), LOCTEXT("TomatoB", "Grown on second-hand sunshine."), K::Produce, 0, 6, 50 },
			{ Carrot, LOCTEXT("Carrot", "Carrot"), LOCTEXT("CarrotB", "Crunchy. Slightly smug."), K::Produce, 0, 5, 50 },
			{ Strawberry, LOCTEXT("Strawberry", "Strawberry"), LOCTEXT("StrawberryB", "Small, red and gone in a bite."), K::Produce, 0, 4, 50 },
			{ Chili, LOCTEXT("Chili", "Chili"), LOCTEXT("ChiliB", "Mind the fingers."), K::Produce, 0, 12, 50 },
			{ Pumpkin, LOCTEXT("Pumpkin", "Pumpkin"), LOCTEXT("PumpkinB", "You grew this in a cave. Be proud."), K::Produce, 0, 160, 10 },
			{ Glowcap, LOCTEXT("Glowcap", "Glowcap"), LOCTEXT("GlowcapB", "A mushroom that lights its own way to the chute."), K::Produce, 0, 20, 50 },
			{ Mushroom, LOCTEXT("Mushroom", "Mushroom"), LOCTEXT("MushroomB", "Brown, damp and honest."), K::Produce, 0, 4, 50 },
			{ Potato, LOCTEXT("Potato", "Potato"), LOCTEXT("PotatoB", "Lumpy. Very good at being a potato."), K::Produce, 0, 28, 50 },
			{ Glowberry, LOCTEXT("Glowberry", "Glowberry"), LOCTEXT("GlowberryB", "Sweet, and bright enough to read by."), K::Produce, 0, 9, 50 },
			{ Sunflower, LOCTEXT("Sunflower", "Sunflower"), LOCTEXT("SunflowerB", "Taller than you expect and prouder than it should be."), K::Produce, 0, 55, 50 },
			// ---- beds and light
			{ CropBed, LOCTEXT("CropBed", "Crop bed"), LOCTEXT("CropBedB", "One cell, one plant. Lay them side by side and they join up."), K::Buildable, 8, 0, 99, NAME_None, TEXT("/Script/DNI.DNICropBed") },
			{ MirrorMount, LOCTEXT("MirrorMount", "Mirror"), LOCTEXT("MirrorMountB", "A mirror on a stand. Put it in the sunlight and it holds the light where you aim it, so you can let go. Press E on it to aim."), K::Buildable, 30, 0, 10, DNIMilestones::FirstSale, TEXT("/Script/DNI.DNIMirror") },
			{ Splitter, LOCTEXT("Splitter", "Beam splitter"), LOCTEXT("SplitterB", "Half the beam passes straight on, half turns a right angle. Two beams from one."), K::Buildable, 40, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIBeamSplitter") },
			{ Relay, LOCTEXT("Relay", "Rooftop relay"), LOCTEXT("RelayB", "A tall mirror for a roof or terrace. Passes a beam on round the houses. Press E on it to aim."), K::Buildable, 40, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIRelayMirror") },
			{ Prism, LOCTEXT("Prism", "Prism"), LOCTEXT("PrismB", "One beam in, four beams out, a quarter turn apart."), K::Buildable, 200, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIPrism") },
			{ Diffuser, LOCTEXT("Diffuser", "Diffuser"), LOCTEXT("DiffuserB", "Turns a beam into soft light over a square of beds. Higher up lights a wider square, more thinly."), K::Buildable, 150, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIDiffuser") },
			{ Lens, LOCTEXT("Lens", "Lens"), LOCTEXT("LensB", "Squeezes a beam narrow. Four times the punch in a smaller patch."), K::Buildable, 120, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNILens") },
			// ---- belts
			{ Conveyor, LOCTEXT("Conveyor", "Conveyor"), LOCTEXT("ConveyorB", "Rubber belt on rollers. Moves things; needs no power."), K::Buildable, 1, 0, 99, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIConveyor") },
			{ BeltMerger, LOCTEXT("BeltMerger", "Belt merger"), LOCTEXT("BeltMergerB", "Two belts in, one belt out, taking turns."), K::Buildable, 18, 0, 20, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIBeltMerger") },
			{ BeltSplitter, LOCTEXT("BeltSplitter", "Belt splitter"), LOCTEXT("BeltSplitterB", "One belt in, two belts out, taking turns."), K::Buildable, 18, 0, 20, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIBeltSplitter") },
			{ Crate, LOCTEXT("Crate", "Storage crate"), LOCTEXT("CrateB", "Holds 50. Passes things on when a belt leaves it."), K::Buildable, 20, 0, 20, DNIMilestones::Rep2, TEXT("/Script/DNI.DNICrate") },
			// ---- power and machines
			{ PowerPylon, LOCTEXT("PowerPylon", "Power pylon"), LOCTEXT("PowerPylonB", "Links machines within about 8 cells."), K::Buildable, 10, 0, 20, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIPowerPylon") },
			{ SolarGenerator, LOCTEXT("SolarGenerator", "Solar generator"), LOCTEXT("SolarGeneratorB", "Drinks light from any beam and makes power. A full beam gives 100 W."), K::Buildable, 60, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNISolarGenerator") },
			{ Harvester, LOCTEXT("Harvester", "Harvester"), LOCTEXT("HarvesterB", "Picks ripe fruit from the 8 beds around it and sets it on the belt it faces. Needs power from a solar generator."), K::Buildable, 50, 0, 10, DNIMilestones::MountPlaced, TEXT("/Script/DNI.DNIHarvester") },
			{ Sprinkler, LOCTEXT("Sprinkler", "Sprinkler"), LOCTEXT("SprinklerB", "Waters every bed within 2 cells. Needs power."), K::Buildable, 55, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNISprinkler") },
			{ Planter, LOCTEXT("Planter", "Planter"), LOCTEXT("PlanterB", "Replants empty beds in the 8 cells around it from a hopper of seeds. Needs power."), K::Buildable, 70, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIPlanter") },
			{ Battery, LOCTEXT("Battery", "Battery"), LOCTEXT("BatteryB", "Stores power and evens things out."), K::Buildable, 90, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIBattery") },
			// ---- structures
			{ Scaffold, LOCTEXT("Scaffold", "Scaffold"), LOCTEXT("ScaffoldB", "One level of deck. Stack it to put a mirror or diffuser up high."), K::Buildable, 6, 0, 99, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIScaffold") },
			{ Platform, LOCTEXT("Platform", "Platform"), LOCTEXT("PlatformB", "A 2 by 2 deck."), K::Buildable, 30, 0, 20, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIPlatform") },
			{ Stairs, LOCTEXT("Stairs", "Stairs"), LOCTEXT("StairsB", "Climbs one level over two cells."), K::Buildable, 12, 0, 20, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIStairs") },
			// ---- decor
			{ Sign, LOCTEXT("Sign", "Sign"), LOCTEXT("SignB", "Label your bits of farm."), K::Buildable, 8, 0, 20, DNIMilestones::Rep2, TEXT("/Script/DNI.DNISign") },
			{ Fence, LOCTEXT("Fence", "Fence"), LOCTEXT("FenceB", "Keeps nothing out. Looks tidy."), K::Buildable, 3, 0, 99, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIFence") },
			{ PathTile, LOCTEXT("PathTile", "Path tile"), LOCTEXT("PathTileB", "Flat stones for walking on."), K::Buildable, 2, 0, 99, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIPathTile") },
			{ Lantern, LOCTEXT("Lantern", "Lantern"), LOCTEXT("LanternB", "Warm light. It does NOT make anything grow."), K::Buildable, 15, 0, 20, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIDecorLantern") },
			{ FlowerPot, LOCTEXT("FlowerPot", "Flower pot"), LOCTEXT("FlowerPotB", "Pretty. Does not pay. That is rather the point."), K::Buildable, 10, 0, 20, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIFlowerPot") },
			{ Bench, LOCTEXT("Bench", "Bench"), LOCTEXT("BenchB", "For admiring your farm."), K::Buildable, 35, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIBench") },
			{ Rug, LOCTEXT("Rug", "Rug"), LOCTEXT("RugB", "Ties the room together."), K::Buildable, 25, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIRug") },
			{ BeltCounter, LOCTEXT("BeltCounter", "Belt counter"), LOCTEXT("BeltCounterB", "Counts what passes on the belt. A number to be proud of."), K::Buildable, 25, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIBeltCounter") },
			{ BeltTunnelIn, LOCTEXT("BeltTunnelIn", "Belt tunnel (in)"), LOCTEXT("BeltTunnelInB", "The belt goes in here and comes out of the matching tunnel."), K::Buildable, 30, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIBeltTunnelIn") },
			{ BeltTunnelOut, LOCTEXT("BeltTunnelOut", "Belt tunnel (out)"), LOCTEXT("BeltTunnelOutB", "Where the belt comes out again."), K::Buildable, 30, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIBeltTunnelOut") },
			{ GrowLamp, LOCTEXT("GrowLamp", "Grow lamp"), LOCTEXT("GrowLampB", "Lights the 3x3 of beds around it, off the beam. Needs power (25 W)."), K::Buildable, 140, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIGrowLamp") },
			{ Composter, LOCTEXT("Composter", "Composter"), LOCTEXT("ComposterB", "A belt end: 4 produce in, 1 fertiliser out. No power."), K::Buildable, 60, 0, 5, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIComposter") },
			{ TownBench, LOCTEXT("TownBench", "Town bench"), LOCTEXT("TownBenchB", "A proper village bench, with a plaque nobody has read."), K::Buildable, 40, 0, 10, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIDecorTownBench") },
			{ TownPlanter, LOCTEXT("TownPlanter", "Town planter"), LOCTEXT("TownPlanterB", "A tub of flowers, the way the village does it."), K::Buildable, 25, 0, 20, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIDecorTownPlanter") },
			{ TownLampPost, LOCTEXT("TownLampPost", "Town lamp post"), LOCTEXT("TownLampPostB", "An iron lamp post. Not for growing anything; for looking like a street."), K::Buildable, 60, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIDecorTownLampPost") },
			{ PicketFence, LOCTEXT("PicketFence", "Picket fence"), LOCTEXT("PicketFenceB", "White pickets, drag to lay a run. Keeps nothing in or out."), K::Buildable, 6, 0, 99, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIDecorPicketFence") },
			{ Bunting, LOCTEXT("Bunting", "Bunting"), LOCTEXT("BuntingB", "Little flags on a string. Instant festival."), K::Buildable, 10, 0, 20, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIBunting") },
			{ FestivalTable, LOCTEXT("FestivalTable", "Festival table"), LOCTEXT("FestivalTableB", "A long table for a long supper (2 cells)."), K::Buildable, 40, 0, 5, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIFestivalTable") },
			{ Scarecrow, LOCTEXT("Scarecrow", "Scarecrow"), LOCTEXT("ScarecrowB", "Guards against nothing in a cave. Very committed."), K::Buildable, 28, 0, 5, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIScarecrow") },
			{ WindChimes, LOCTEXT("WindChimes", "Wind chimes"), LOCTEXT("WindChimesB", "There is no wind. They chime anyway, somehow."), K::Buildable, 18, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIWindChimes") },
			{ VillageMailbox, LOCTEXT("VillageMailbox", "Village mailbox"), LOCTEXT("VillageMailboxB", "Where the village letters arrive."), K::Buildable, 20, 0, 1, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIVillageMailbox") },
			{ SeedRack, LOCTEXT("SeedRack", "Seed rack"), LOCTEXT("SeedRackB", "Little drawers for seeds. You will label none of them."), K::Buildable, 25, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNISeedRack") },
			{ ToolBoard, LOCTEXT("ToolBoard", "Tool board"), LOCTEXT("ToolBoardB", "Outlines of tools on a board, so you notice what is missing."), K::Buildable, 22, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIToolBoard") },
			{ Radio, LOCTEXT("Radio", "Radio"), LOCTEXT("RadioB", "Plays something faintly cheerful, mostly crackle."), K::Buildable, 45, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIRadio") },
			{ Kettle, LOCTEXT("Kettle", "Kettle"), LOCTEXT("KettleB", "Always nearly boiling."), K::Buildable, 15, 0, 10, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIKettle") },
			{ Armchair, LOCTEXT("Armchair", "Armchair"), LOCTEXT("ArmchairB", "Sit in it. The farm will still be there."), K::Buildable, 50, 0, 10, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIArmchair") },
			{ WallClock, LOCTEXT("WallClock", "Wall clock"), LOCTEXT("WallClockB", "Keeps time. Time in a cave is a matter of opinion."), K::Buildable, 20, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIWallClock") },
			{ HerbBundle, LOCTEXT("HerbBundle", "Herb bundle"), LOCTEXT("HerbBundleB", "Dried herbs on a string. Smells like a better week."), K::Buildable, 6, 0, 10, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIHerbBundle") },
			{ WindowBox, LOCTEXT("WindowBox", "Window box"), LOCTEXT("WindowBoxB", "Flowers for a hut with no real window. Optimism."), K::Buildable, 12, 0, 10, DNIMilestones::Rep2, TEXT("/Script/DNI.DNIWindowBox") },
			{ CompostBin, LOCTEXT("CompostBin", "Compost bin"), LOCTEXT("CompostBinB", "Turns scraps into a happy smell. Decoration."), K::Buildable, 40, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNICompostBin") },
			{ RainBarrel, LOCTEXT("RainBarrel", "Rain barrel"), LOCTEXT("RainBarrelB", "Looks like it catches rain. It is a cave. It is optimistic."), K::Buildable, 30, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIRainBarrel") },
			{ Trellis, LOCTEXT("Trellis", "Trellis"), LOCTEXT("TrellisB", "Something for the beans to think about climbing."), K::Buildable, 18, 0, 20, DNIMilestones::Rep3, TEXT("/Script/DNI.DNITrellis") },
			{ HangingLantern, LOCTEXT("HangingLantern", "Hanging lantern"), LOCTEXT("HangingLanternB", "A warm light on a chain. Grows nothing; looks lovely."), K::Buildable, 22, 0, 20, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIHangingLantern") },
			{ Signpost, LOCTEXT("Signpost", "Signpost"), LOCTEXT("SignpostB", "Points at things. Mostly your own farm."), K::Buildable, 14, 0, 20, DNIMilestones::Rep2, TEXT("/Script/DNI.DNISignpost") },
			{ FarmSign, LOCTEXT("FarmSign", "Farm sign"), LOCTEXT("FarmSignB", "Your farm's name, in large friendly letters."), K::Buildable, 45, 0, 5, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIFarmSign") },
			{ CatBed, LOCTEXT("CatBed", "Cat bed"), LOCTEXT("CatBedB", "For the cave cat, should it ever visit."), K::Buildable, 30, 0, 5, DNIMilestones::Rep4, TEXT("/Script/DNI.DNICatBed") },
			{ BeltLamp, LOCTEXT("BeltLamp", "Belt lamp"), LOCTEXT("BeltLampB", "A small lamp that shows which way the belt runs."), K::Buildable, 8, 0, 30, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIBeltLamp") },
			{ BeltSorter, LOCTEXT("BeltSorter", "Belt sorter"), LOCTEXT("BeltSorterB", "Sends one chosen item off to the side; the rest carry on."), K::Buildable, 60, 0, 10, DNIMilestones::Rep3, TEXT("/Script/DNI.DNIBeltSorter") },
			{ MirrorMotor, LOCTEXT("MirrorMotor", "Mirror motor"), LOCTEXT("MirrorMotorB", "Slowly turns a mirror to follow a target. Needs power."), K::Buildable, 150, 0, 5, DNIMilestones::Rep4, TEXT("/Script/DNI.DNIMirrorMotor") },
		};
		for (FDNIItemDef& Def : Defs)
		{
			Def.Price = IsReleased(Def.Id) ? Def.Price : 0;
		}
		return Defs;
	}

	TConstArrayView<FDNIItemDef> All()
	{
		static const TArray<FDNIItemDef> Defs = MakeDefs();
		return Defs;
	}

	const FDNIItemDef* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FDNIItemDef& Def) { return Def.Id == Id; });
	}
}

#undef LOCTEXT_NAMESPACE

// ---------------------------------------------------------------- inventory

UDNIInventoryComponent::UDNIInventoryComponent()
{
	Slots.SetNum(TotalSlots);
}

int32 UDNIInventoryComponent::Add(FName Item, int32 Count)
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	if (!Def || Count <= 0)
	{
		return 0;
	}
	int32 Left = Count;
	for (const bool bFillStacks : { true, false })
	{
		for (FDNIStack& Slot : Slots)
		{
			if (Left > 0 && (bFillStacks ? (!Slot.IsEmpty() && Slot.Item == Item) : Slot.IsEmpty()))
			{
				const int32 Have = Slot.IsEmpty() ? 0 : Slot.Count;
				const int32 Put = FMath::Clamp(Def->MaxStack - Have, 0, Left);
				Slot.Item = Item;
				Slot.Count = Have + Put;
				Left -= Put;
			}
		}
	}
	if (Left != Count)
	{
		OnChanged.Broadcast();
	}
	return Count - Left;
}

bool UDNIInventoryComponent::Remove(FName Item, int32 Count)
{
	if (Count <= 0 || CountOf(Item) < Count)
	{
		return false;
	}
	// The held stack first, then from the back, so the hotbar keeps its shape.
	const auto Take = [&](FDNIStack& Slot)
	{
		if (Count > 0 && !Slot.IsEmpty() && Slot.Item == Item)
		{
			const int32 Taken = FMath::Min(Count, Slot.Count);
			Slot.Count -= Taken;
			Count -= Taken;
			if (Slot.Count <= 0)
			{
				Slot = FDNIStack();
			}
		}
	};
	Take(Slots[Selected]);
	for (int32 i = Slots.Num() - 1; i >= 0; --i)
	{
		Take(Slots[i]);
	}
	OnChanged.Broadcast();
	return true;
}

int32 UDNIInventoryComponent::CountOf(FName Item) const
{
	int32 Total = 0;
	for (const FDNIStack& Slot : Slots)
	{
		Total += !Slot.IsEmpty() && Slot.Item == Item ? Slot.Count : 0;
	}
	return Total;
}

bool UDNIInventoryComponent::HasRoomFor(FName Item, int32 Count) const
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	int32 Room = 0;
	for (const FDNIStack& Slot : Slots)
	{
		if (Def && (Slot.IsEmpty() || Slot.Item == Item))
		{
			Room += FMath::Max(0, Def->MaxStack - (Slot.IsEmpty() ? 0 : Slot.Count));
		}
	}
	return Room >= Count;
}

void UDNIInventoryComponent::MoveSlot(int32 From, int32 To)
{
	if (From == To || !Slots.IsValidIndex(From) || !Slots.IsValidIndex(To) || Slots[From].IsEmpty())
	{
		return;
	}
	FDNIStack& A = Slots[From];
	FDNIStack& B = Slots[To];
	const FDNIItemDef* Def = DNIItems::Find(A.Item);
	if (Def && !B.IsEmpty() && A.Item == B.Item && B.Count < Def->MaxStack)
	{
		const int32 Moved = FMath::Min(A.Count, Def->MaxStack - B.Count);
		A.Count -= Moved;
		B.Count += Moved;
		if (A.Count <= 0)
		{
			A = FDNIStack();
		}
	}
	else
	{
		Swap(A, B);
	}
	OnChanged.Broadcast();
}

void UDNIInventoryComponent::Select(int32 HotbarIndex)
{
	const int32 Wanted = FMath::Clamp(HotbarIndex, 0, HotbarSlots - 1);
	if (Wanted != Selected)
	{
		Selected = Wanted;
		OnChanged.Broadcast();
	}
}

void UDNIInventoryComponent::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = Slots.Num();
	Ar << Version << Num;
	if (Ar.IsLoading())
	{
		Slots.Init(FDNIStack(), TotalSlots);
	}
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FDNIStack Stack = Ar.IsLoading() ? FDNIStack() : Slots[i];
		Ar << Stack.Item << Stack.Count;
		// Items that no longer exist are dropped rather than left unusable.
		if (Ar.IsLoading() && Slots.IsValidIndex(i) && DNIItems::Find(Stack.Item))
		{
			Slots[i] = Stack;
		}
	}
	Ar << Selected;
	if (Ar.IsLoading())
	{
		Selected = FMath::Clamp(Selected, 0, HotbarSlots - 1);
		OnChanged.Broadcast();
	}
}

// ---------------------------------------------------------------- farm state

void UDNIFarmState::AddMoney(int32 Amount)
{
	Money = FMath::Max(0, Money + FMath::Max(0, Amount));
	OnChanged.Broadcast();
}

bool UDNIFarmState::Spend(int32 Amount)
{
	if (Amount < 0 || Money < Amount)
	{
		return false;
	}
	Money -= Amount;
	OnChanged.Broadcast();
	return true;
}

void UDNIFarmState::Reach(FName Milestone)
{
	bool bAlready = false;
	Milestones.Add(Milestone, &bAlready);
	if (!bAlready)
	{
		OnMilestone.Broadcast(Milestone);
		OnChanged.Broadcast();
	}
}

void UDNIFarmState::Count(FName Counter, int32 Amount)
{
	Counters.FindOrAdd(Counter) += Amount;
	OnChanged.Broadcast();
}

void UDNIFarmState::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version << Money << Milestones << Counters;
	if (Ar.IsLoading())
	{
		OnChanged.Broadcast();
	}
}
