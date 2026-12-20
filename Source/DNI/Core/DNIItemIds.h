// Beta 2 item ids and milestones. Owned by PROGRESSION (with Core/DNIGame.cpp). Names are saved: never rename one.
// Reopens the namespaces declared in DNIGame.h, so `DNIItems::Prism` and `DNIMilestones::Rep3` just work after including this.
#pragma once

#include "Core/DNIGame.h"

namespace DNIItems
{
	// Aliases the other roles asked for. The ids stay "MirrorMount" and "Splitter".
	inline const FName Mirror(TEXT("MirrorMount"));
	inline const FName BeamSplitter(TEXT("Splitter"));

	// Seeds and produce. CROPS owns the growing, PROGRESSION owns the prices.
	inline const FName CarrotSeed(TEXT("CarrotSeed"));
	inline const FName StrawberrySeed(TEXT("StrawberrySeed"));
	inline const FName ChiliSeed(TEXT("ChiliSeed"));
	inline const FName PumpkinSeed(TEXT("PumpkinSeed"));
	inline const FName GlowcapSeed(TEXT("GlowcapSeed"));
	inline const FName MushroomSeed(TEXT("MushroomSeed"));
	inline const FName PotatoSeed(TEXT("PotatoSeed"));
	inline const FName GlowberrySeed(TEXT("GlowberrySeed"));
	inline const FName SunflowerSeed(TEXT("SunflowerSeed"));
	inline const FName Carrot(TEXT("Carrot"));
	inline const FName Strawberry(TEXT("Strawberry"));
	inline const FName Chili(TEXT("Chili"));
	inline const FName Pumpkin(TEXT("Pumpkin"));
	inline const FName Glowcap(TEXT("Glowcap"));
	inline const FName Mushroom(TEXT("Mushroom"));
	inline const FName Potato(TEXT("Potato"));
	inline const FName Glowberry(TEXT("Glowberry"));
	inline const FName Sunflower(TEXT("Sunflower"));
	inline const FName Fertiliser(TEXT("Fertiliser"));

	// Buildables. "MirrorMount" (declared in DNIGame.h) stays the id of the placeable Mirror, so old saves and goals keep working.
	inline const FName CropBed(TEXT("CropBed"));
	inline const FName Relay(TEXT("Relay"));       // VALLEY: OPTICS' ADNIRelayMirror
	inline const FName Prism(TEXT("Prism"));
	inline const FName Diffuser(TEXT("Diffuser"));
	inline const FName Lens(TEXT("Lens"));
	inline const FName SolarGenerator(TEXT("SolarGenerator"));
	inline const FName PowerPylon(TEXT("PowerPylon"));
	inline const FName Battery(TEXT("Battery"));
	inline const FName Harvester(TEXT("Harvester"));
	inline const FName Sprinkler(TEXT("Sprinkler"));
	inline const FName Planter(TEXT("Planter"));
	inline const FName Scaffold(TEXT("Scaffold"));
	inline const FName Platform(TEXT("Platform"));
	inline const FName Stairs(TEXT("Stairs"));
	inline const FName BeltMerger(TEXT("BeltMerger"));
	inline const FName BeltSplitter(TEXT("BeltSplitter"));
	inline const FName Lantern(TEXT("Lantern"));
	inline const FName Sign(TEXT("Sign"));
	inline const FName FlowerPot(TEXT("FlowerPot"));
	inline const FName Bench(TEXT("Bench"));
	inline const FName Rug(TEXT("Rug"));
	inline const FName Fence(TEXT("Fence"));
	inline const FName PathTile(TEXT("PathTile"));
	inline const FName BeltCounter(TEXT("BeltCounter"));
	inline const FName BeltTunnelIn(TEXT("BeltTunnelIn"));
	inline const FName BeltTunnelOut(TEXT("BeltTunnelOut"));
	inline const FName GrowLamp(TEXT("GrowLamp"));
	inline const FName Composter(TEXT("Composter"));
	inline const FName TownBench(TEXT("TownBench"));
	inline const FName TownPlanter(TEXT("TownPlanter"));
	inline const FName TownLampPost(TEXT("TownLampPost"));
	inline const FName PicketFence(TEXT("PicketFence"));
	inline const FName Bunting(TEXT("Bunting"));
	inline const FName FestivalTable(TEXT("FestivalTable"));
	inline const FName Scarecrow(TEXT("Scarecrow"));
	inline const FName WindChimes(TEXT("WindChimes"));
	inline const FName VillageMailbox(TEXT("VillageMailbox"));
	inline const FName SeedRack(TEXT("SeedRack"));
	inline const FName ToolBoard(TEXT("ToolBoard"));
	inline const FName Radio(TEXT("Radio"));
	inline const FName Kettle(TEXT("Kettle"));
	inline const FName Armchair(TEXT("Armchair"));
	inline const FName WallClock(TEXT("WallClock"));
	inline const FName HerbBundle(TEXT("HerbBundle"));
	inline const FName WindowBox(TEXT("WindowBox"));
	inline const FName CompostBin(TEXT("CompostBin"));
	inline const FName RainBarrel(TEXT("RainBarrel"));
	inline const FName Trellis(TEXT("Trellis"));
	inline const FName HangingLantern(TEXT("HangingLantern"));
	inline const FName Signpost(TEXT("Signpost"));
	inline const FName FarmSign(TEXT("FarmSign"));
	inline const FName CatBed(TEXT("CatBed"));
	inline const FName BeltLamp(TEXT("BeltLamp"));
	inline const FName BeltSorter(TEXT("BeltSorter"));
	inline const FName MirrorMotor(TEXT("MirrorMotor"));
	// "Conveyor" (DNIGame.h) is the one belt item: every straight, turn, ramp and bridge cell costs one.
	// "Crate" (DNIGame.h) is the storage crate.
}

namespace DNIMilestones
{
	// Reputation levels. Reached by UDNIStorySubsystem when Rep.Points crosses the threshold in DNIReputation.
	inline const FName Rep2(TEXT("Rep2"));
	inline const FName Rep3(TEXT("Rep3"));
	inline const FName Rep4(TEXT("Rep4"));
	inline const FName Rep5(TEXT("Rep5"));

	// Raised by the owners named. Optional for the owners; goals only use them where the counters below cannot say it.
	inline const FName FirstPower(TEXT("FirstPower"));             // MACHINES: a generator produced power
	inline const FName FirstAutoHarvest(TEXT("FirstAutoHarvest")); // MACHINES: a harvester picked a fruit by itself
	inline const FName FirstAim(TEXT("FirstAim"));                 // OPTICS: left aim mode once
	inline const FName FertiliserUnlocked(TEXT("FertiliserUnlocked")); // PROGRESSION: bought the fertiliser upgrade
	inline const FName TutorialDone(TEXT("TutorialDone"));         // PROGRESSION
}

/** Counter names (UDNIFarmState::Count). One list so owners and story.json agree. */
namespace DNICounters
{
	inline const FName RepPoints(TEXT("Rep.Points"));
	inline const FName StartGranted(TEXT("Start.Granted"));
}
