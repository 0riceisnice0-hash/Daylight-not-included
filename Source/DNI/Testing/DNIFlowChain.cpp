// FLOW (Beta 3): the machine chain in seconds, for tools/snap.sh. Builds the user's acceptance chain in the running game through the
// real build code (UDNIBuildSubsystem::Evaluate/Place/PlanBelt, paid in coins), then lets the game run it: Perfect Mirror beam ->
// splitter -> Mirror -> three tomato beds; the splitter's turned half -> solar generator -> harvester (pylon if needed) -> belt -> chute.
// Nothing is carried by hand and no fruit is put on a belt: the tomatoes grow in real light and the harvester picks them.
//   dni.Flow.Chain [genX genY]   build what is missing (coins and reputation given by console: a test set-up, not play)
//   dni.Flow.Status              one status line per link of the chain, to the log and Saved/flow_chain.txt
//   dni.Flow.Clear               remove what dni.Flow.Chain built
#include "Core/DNIGame.h"
#include "Core/DNIItemIds.h"
#include "Core/DNILayout3.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIGrid.h"
#include "HAL/IConsoleManager.h"
#include "Machines/DNIHarvester.h"
#include "Machines/DNIPowerPylon.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Machines/DNISolarGenerator.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Optics/DNIBeamSplitter.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Story/DNITutorial.h"
#include "TimerManager.h"

namespace DNIFlowChain
{
	const FName Tag(TEXT("DNIFlowChain"));

	APawn* Player(UWorld* World)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC ? PC->GetPawn() : nullptr;
	}

	template <class T>
	T* Nearest(UWorld* World, const FVector& Near, double Within)
	{
		T* Best = nullptr;
		double BestD = Within;
		for (TActorIterator<T> It(World); It; ++It)
		{
			const double D = FVector::Dist2D(It->GetActorLocation(), Near);
			if (D < BestD)
			{
				BestD = D;
				Best = *It;
			}
		}
		return Best;
	}

	/** Places one Item with its anchor in Cell through the build code; tries the other cells in order. Logs why not. */
	AActor* Build(UWorld* World, FName Item, const TArray<FIntPoint>& Cells, int32 Rot, FString& Log)
	{
		UDNIBuildSubsystem* Builds = UDNIBuildSubsystem::Get(World);
		APawn* Pawn = Player(World);
		UClass* Class = UDNIBuildSubsystem::ClassFor(Item);
		if (!Builds || !Pawn || !Class)
		{
			Log += FString::Printf(TEXT("  %s: no build subsystem, player or class\n"), *Item.ToString());
			return nullptr;
		}
		for (const FIntPoint& Cell : Cells)
		{
			const FDNIPlacement P = Builds->Evaluate(Item, Class, FIntVector(Cell.X, Cell.Y, 0), Rot, Pawn);
			if (!P.bValid || !P.bAffordable)
			{
				Log += FString::Printf(TEXT("  %s at (%d,%d): %s%s\n"), *Item.ToString(), Cell.X, Cell.Y, P.bValid ? TEXT("not affordable ") : TEXT("no: "), *P.Note.ToString());
				continue;
			}
			if (AActor* Made = Builds->Place(P, Pawn))
			{
				Made->Tags.Add(Tag);
				Log += FString::Printf(TEXT("  %s built at (%d,%d) rot %d\n"), *Item.ToString(), Cell.X, Cell.Y, Rot);
				return Made;
			}
			FText Why;
			const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(World);
			const bool bFits = Grid && Grid->Fits(UDNIBuildSubsystem::FootprintOf(Class), P.Transform.GetLocation(), P.Rot, nullptr, Why);
			const UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>();
			const FDNIBuildOffer Offer = Builds->GetOffer(Item, Pawn);
			Log += FString::Printf(TEXT("  %s at (%d,%d): evaluated fine but Place failed: fits %d (%s), offer state %d price %d why '%s', class %s, money %d\n"), *Item.ToString(), Cell.X, Cell.Y,
				bFits ? 1 : 0, *Why.ToString(), static_cast<int32>(Offer.State), Offer.Price, *Offer.Why.ToString(), P.Class ? *P.Class->GetName() : TEXT("none"), Farm ? Farm->GetMoney() : -1);
		}
		return nullptr;
	}

	FIntPoint GeneratorCell(const TArray<FString>& Args)
	{
		const FIntPoint M = UDNITutorial::GetSunspotCell();
		return Args.Num() >= 2 ? FIntPoint(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1])) : FIntPoint(M.X - 2, M.Y + 1);
	}

	void Status(UWorld* World)
	{
		FString S = FString::Printf(TEXT("dni.Flow.Status at %.1f s\n"), World->GetTimeSeconds());
		const UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>();
		UDNIOpticsSubsystem* Optics = World->GetSubsystem<UDNIOpticsSubsystem>();
		TArray<FIntPoint> BedCells;
		UDNITutorial::GetBedCells(BedCells);
		for (const FIntPoint& C : BedCells)
		{
			const ADNICropBed* Bed = Nearest<ADNICropBed>(World, DNIHollow::CellCentre(C), 60.0);
			const ADNICropPlant* P = Bed ? Bed->GetPlant() : nullptr;
			S += FString::Printf(TEXT("  bed (%d,%d): %s light %.3f (%.0f%%) growth %.2f fruit %d ripe %d\n"), C.X, C.Y, Bed ? (P ? TEXT("plant") : TEXT("empty")) : TEXT("NO BED"),
				P ? P->GetReceivedIntensity() : 0.f, P ? P->GetLightPercent() : 0.f, P ? P->GetGrowth() : 0.f, P ? P->GetFruitCount() : 0, P ? P->GetRipeFruitCount() : 0);
		}
		const FVector Spot = DNIHollow::SunspotCentre;
		FVector In;
		float Power = 0.f;
		if (ADNIMirror* Mirror = Nearest<ADNIMirror>(World, Spot, 600.0))
		{
			Optics->GetIncoming(Mirror, nullptr, In, Power);
			S += FString::Printf(TEXT("  mirror at %s gets %.2f\n"), *Mirror->GetActorLocation().ToCompactString(), Power);
		}
		else
		{
			S += TEXT("  NO MIRROR\n");
		}
		if (ADNIBeamSplitter* Split = Nearest<ADNIBeamSplitter>(World, Spot, 600.0))
		{
			Power = 0.f;
			Optics->GetIncoming(Split, nullptr, In, Power);
			S += FString::Printf(TEXT("  splitter gets %.2f, turned beam %s\n"), Power, *Split->GetBeamDirection(ADNIBeamSplitter::TurnHead).ToCompactString());
		}
		else
		{
			S += TEXT("  NO SPLITTER\n");
		}
		for (TActorIterator<ADNISolarGenerator> It(World); It; ++It)
		{
			FDNIPowerNetInfo Net;
			const UDNIPowerSubsystem* PowerSys = UDNIPowerSubsystem::Get(World);
			const bool bNet = PowerSys && PowerSys->GetNetInfoFor(*It, Net);
			S += FString::Printf(TEXT("  generator at %s: light %.2f, %.1f W; net %s supply %.1f demand %.1f nodes %d consumers %d pylons %d\n"),
				*It->GetActorLocation().ToCompactString(), It->GetLight(), It->GetWatts(), bNet ? TEXT("yes") : TEXT("no"), Net.Supply, Net.Demand, Net.Nodes, Net.Consumers, Net.Pylons);
		}
		for (TActorIterator<ADNIHarvester> It(World); It; ++It)
		{
			S += FString::Printf(TEXT("  harvester at %s: phase %d, delivered %d, holds %d, says '%s'\n"), *It->GetActorLocation().ToCompactString(),
				static_cast<int32>(It->GetPhase()), It->GetDelivered(), It->GetHeldCount(), *It->GetInteractHint(nullptr, nullptr).ToString().Replace(TEXT("\n"), TEXT(" / ")));
		}
		if (Farm)
		{
			S += FString::Printf(TEXT("  money %d; SoldByBelt.Tomato %d; Sold.Tomato %d; Ripe.Tomato %d; FirstPower %d FirstAutoHarvest %d\n"), Farm->GetMoney(),
				Farm->GetCounter(TEXT("SoldByBelt.Tomato")), Farm->GetCounter(TEXT("Sold.Tomato")), Farm->GetCounter(TEXT("Ripe.Tomato")),
				Farm->Has(DNIMilestones::FirstPower) ? 1 : 0, Farm->Has(DNIMilestones::FirstAutoHarvest) ? 1 : 0);
		}
		UE_LOG(LogDNI, Display, TEXT("%s"), *S);
		FFileHelper::SaveStringToFile(S, *(FPaths::ProjectSavedDir() / TEXT("flow_chain.txt")), FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
	}

	/** Aims the Mirror at the middle bed and the splitter's turned half at the generator's panel, as aim mode would. */
	void Aim(UWorld* World)
	{
		FString Log = TEXT("dni.Flow.Aim\n");
		TArray<FIntPoint> BedCells;
		UDNITutorial::GetBedCells(BedCells);
		const FIntPoint Mid = BedCells.IsValidIndex(1) ? BedCells[1] : FIntPoint(14, 15);
		if (ADNIMirror* Mirror = Nearest<ADNIMirror>(World, DNIHollow::SunspotCentre, 300.0))
		{
			const FVector Goal = DNIHollow::CellCentre(Mid, 40.f);
			Mirror->AimBeam(0, Goal - Mirror->GetHeadLocation(0));
			Log += FString::Printf(TEXT("  mirror aimed at %s\n"), *Goal.ToCompactString());
		}
		ADNIBeamSplitter* Split = Nearest<ADNIBeamSplitter>(World, DNIHollow::SunspotCentre, 400.0);
		ADNISolarGenerator* Gen = Nearest<ADNISolarGenerator>(World, DNIHollow::SunspotCentre, 800.0);
		if (Split && Gen)
		{
			const FVector Panel = Gen->GetActorLocation() + FVector(0.0, 0.0, 90.0);
			Split->AimBeam(ADNIBeamSplitter::TurnHead, Panel - Split->GetHeadLocation(ADNIBeamSplitter::TurnHead));
			Log += FString::Printf(TEXT("  splitter head %s, turned half aimed at %s, now %s\n"), *Split->GetHeadLocation(ADNIBeamSplitter::TurnHead).ToCompactString(),
				*Panel.ToCompactString(), *Split->GetBeamDirection(ADNIBeamSplitter::TurnHead).ToCompactString());
		}
		UE_LOG(LogDNI, Display, TEXT("%s"), *Log);
		FFileHelper::SaveStringToFile(Log, *(FPaths::ProjectSavedDir() / TEXT("flow_chain.txt")), FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
	}

	void Chain(const TArray<FString>& Args, UWorld* World)
	{
		APawn* Pawn = Player(World);
		UDNIBuildSubsystem* Builds = UDNIBuildSubsystem::Get(World);
		if (!World || !Pawn || !Builds)
		{
			return;
		}
		FString Log = TEXT("dni.Flow.Chain\n");
		GEngine->Exec(World, TEXT("dni.Story Rep 24"));
		if (UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>(); Farm && Farm->GetMoney() < 1500)
		{
			Farm->AddMoney(1500 - Farm->GetMoney());
		}
		// What a player would have unlocked by now (the tutorial's sale unlocks the Mirror, and so on).
		if (UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>())
		{
			for (const FName Item : { DNIItems::CropBed, DNIItems::MirrorMount, DNIItems::Splitter, DNIItems::SolarGenerator, DNIItems::Harvester, DNIItems::PowerPylon, DNIItems::Conveyor })
			{
				const FDNIItemDef* Def = DNIItems::Find(Item);
				if (Def && !Def->Requires.IsNone() && !Farm->Has(Def->Requires))
				{
					Farm->Reach(Def->Requires);
					Log += FString::Printf(TEXT("  unlocked %s (milestone %s)\n"), *Item.ToString(), *Def->Requires.ToString());
				}
			}
		}
		// Beds: the tutorial's three, planted and soaked.
		TArray<FIntPoint> BedCells;
		UDNITutorial::GetBedCells(BedCells);
		BedCells.SetNum(FMath::Min(3, BedCells.Num()));
		for (const FIntPoint& C : BedCells)
		{
			ADNICropBed* Bed = Nearest<ADNICropBed>(World, DNIHollow::CellCentre(C), 60.0);
			if (!Bed)
			{
				Bed = Cast<ADNICropBed>(Build(World, DNIItems::CropBed, { C }, 0, Log));
			}
			if (Bed && Bed->IsEmpty())
			{
				Bed->PlantSeedItem(DNIItems::TomatoSeed);
			}
			if (Bed)
			{
				Bed->AddWaterAt(Bed->GetActorLocation() + FVector(0.0, 0.0, 20.0), 1.f);
			}
		}
		const FIntPoint M = UDNITutorial::GetSunspotCell();
		const FIntPoint Mid = BedCells.IsValidIndex(1) ? BedCells[1] : FIntPoint(14, 15);
		// The Mirror on the Sunspot, aimed at the middle bed.
		ADNIMirror* Mirror = Nearest<ADNIMirror>(World, DNIHollow::SunspotCentre, 300.0);
		if (!Mirror)
		{
			Mirror = Cast<ADNIMirror>(Build(World, DNIItems::MirrorMount, { M, FIntPoint(M.X + 1, M.Y), FIntPoint(M.X, M.Y - 1) }, 0, Log));
		}
		// The splitter upstream of the Mirror.
		ADNIBeamSplitter* Split = Nearest<ADNIBeamSplitter>(World, DNIHollow::SunspotCentre, 400.0);
		if (!Split)
		{
			Split = Cast<ADNIBeamSplitter>(Build(World, DNIItems::Splitter, { FIntPoint(M.X - 1, M.Y), FIntPoint(M.X - 2, M.Y) }, 0, Log));
		}
		// The generator, and the splitter's turned half onto its panel.
		const FIntPoint G = GeneratorCell(Args);
		ADNISolarGenerator* Gen = Nearest<ADNISolarGenerator>(World, DNIHollow::CellCentre(G) + FVector(50.0, 50.0, 0.0), 150.0);
		if (!Gen)
		{
			Gen = Cast<ADNISolarGenerator>(Build(World, DNIItems::SolarGenerator, { G }, 0, Log));
		}
		// Harvester beside the middle bed, facing +X; a pylon only if the generator cannot reach it.
		ADNIHarvester* Harv = Nearest<ADNIHarvester>(World, DNIHollow::CellCentre(FIntPoint(Mid.X + 1, Mid.Y)), 60.0);
		if (!Harv)
		{
			Harv = Cast<ADNIHarvester>(Build(World, DNIItems::Harvester, { FIntPoint(Mid.X + 1, Mid.Y) }, 0, Log));
		}
		if (Harv && Gen && !Nearest<ADNIPowerPylon>(World, (Harv->GetActorLocation() + Gen->GetActorLocation()) * 0.5, 600.0))
		{
			const FIntPoint H = DNIHollow::CellOf(Harv->GetActorLocation());
			const int32 Toward = H.Y < G.Y ? -1 : 1;
			TArray<FIntPoint> Cells;
			for (const int32 Along : { 3, 2 })
			{
				for (const int32 Side : { 1, 2, 0, -1 })
				{
					Cells.Add(FIntPoint(G.X + Side, G.Y + Toward * Along));
				}
			}
			Build(World, DNIItems::PowerPylon, Cells, 0, Log);
		}
		// Belt out of the harvester's face to the chute.
		if (Harv)
		{
			const FIntPoint H = DNIHollow::CellOf(Harv->GetActorLocation());
			const FIntPoint Out(H.X + 1, H.Y);
			FDNIBuildPlan Plan = Builds->PlanBelt(FIntVector(Out.X, Out.Y, 0), DNIHollow::SellChuteCell, 0, 1, 0, Pawn);
			Builds->Price(Plan, Pawn);
			const TArray<AActor*> Laid = Builds->Build(Plan, Pawn);
			for (AActor* A : Laid)
			{
				A->Tags.Add(Tag);
			}
			Log += FString::Printf(TEXT("  belt: %d of %d pieces laid (%s)\n"), Laid.Num(), Plan.Pieces.Num(), *Plan.Note.ToString());
		}
		UE_LOG(LogDNI, Display, TEXT("%s"), *Log);
		FFileHelper::SaveStringToFile(Log, *(FPaths::ProjectSavedDir() / TEXT("flow_chain.txt")), FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
		// Aim once the light has arrived (an optic turns its beam from the light it gets; a splitter auto-aims on first light).
		FTimerHandle Later;
		World->GetTimerManager().SetTimer(Later, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]() { if (WeakWorld.IsValid()) { Aim(WeakWorld.Get()); } }), 3.f, false);
	}

	void Clear(UWorld* World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->Tags.Contains(Tag))
			{
				It->Destroy();
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs ChainCommand(TEXT("dni.Flow.Chain"), TEXT("dni.Flow.Chain [genX genY]: builds the beds -> mirror -> splitter -> generator -> harvester -> belt -> chute chain through the build code."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Chain));
	FAutoConsoleCommandWithWorld StatusCommand(TEXT("dni.Flow.Status"), TEXT("dni.Flow.Status: the chain, link by link, to the log and Saved/flow_chain.txt."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Status));
	FAutoConsoleCommandWithWorld AimCommand(TEXT("dni.Flow.Aim"), TEXT("dni.Flow.Aim: aim the Mirror at the beds and the splitter at the generator."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Aim));
	FAutoConsoleCommandWithWorld ClearCommand(TEXT("dni.Flow.Clear"), TEXT("dni.Flow.Clear: removes what dni.Flow.Chain built."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&Clear));
}
