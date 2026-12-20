// Console commands for tests and proof pictures (tools/shots.sh "exec" lines). Not for players.
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Player/DNIArt.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Factory/DNIStructures.h"
#include "Optics/DNIAimModeComponent.h"
#include "Optics/DNIAimable.h"
#include "Optics/DNIBeamSplitter.h"
#include "Optics/DNIDiffuser.h"
#include "Optics/DNILens.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticStand.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIPrism.h"
#include "Optics/DNIRidgeCollector.h"

namespace
{
	UClass* OpticClass(const FString& Name)
	{
		if (Name.Equals(TEXT("Mirror"), ESearchCase::IgnoreCase)) { return ADNIMirror::StaticClass(); }
		if (Name.Equals(TEXT("Splitter"), ESearchCase::IgnoreCase) || Name.Equals(TEXT("BeamSplitter"), ESearchCase::IgnoreCase)) { return ADNIBeamSplitter::StaticClass(); }
		if (Name.Equals(TEXT("Prism"), ESearchCase::IgnoreCase)) { return ADNIPrism::StaticClass(); }
		if (Name.Equals(TEXT("Diffuser"), ESearchCase::IgnoreCase)) { return ADNIDiffuser::StaticClass(); }
		if (Name.Equals(TEXT("Lens"), ESearchCase::IgnoreCase)) { return ADNILens::StaticClass(); }
		return nullptr;
	}

	TArray<ADNIOpticStand*> Optics(UWorld* World)
	{
		TArray<ADNIOpticStand*> Out;
		for (TActorIterator<ADNIOpticStand> It(World); It; ++It)
		{
			Out.Add(*It);
		}
		return Out;
	}

	double Arg(const TArray<FString>& Args, int32 Index, double Default = 0.0)
	{
		return Args.IsValidIndex(Index) ? FCString::Atod(*Args[Index]) : Default;
	}

	/** dni.Optics.Spawn Class CellX CellY [Level] [Yaw]: on the centre of a grid cell. Then a solve and the placement auto-aim. */
	FAutoConsoleCommandWithWorldAndArgs Spawn(TEXT("dni.Optics.Spawn"),
		TEXT("dni.Optics.Spawn Mirror|Splitter|Prism|Diffuser|Lens CellX CellY [Level] [Yaw]: place an optic as if built (auto-aims if lit)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() >= 3 && World && Args[0].Equals(TEXT("Scaffold"), ESearchCase::IgnoreCase))
			{
				// A scaffold to stand an optic on (one level up); removed by dni.Optics.Clear.
				const FVector At((Arg(Args, 1) + 0.5) * 100.0, (Arg(Args, 2) + 0.5) * 100.0, Arg(Args, 3) * 100.0);
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AActor* Made = World->SpawnActor<ADNIScaffold>(ADNIScaffold::StaticClass(), At, FRotator::ZeroRotator, Params))
				{
					Made->Tags.Add(TEXT("DNIOpticsTest"));
					UE_LOG(LogDNI, Display, TEXT("dni.Optics.Spawn: scaffold at %s"), *At.ToCompactString());
				}
				return;
			}
			UClass* Class = Args.Num() >= 3 ? OpticClass(Args[0]) : nullptr;
			if (!Class || !World)
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Optics.Spawn: Class CellX CellY [Level] [Yaw]"));
				return;
			}
			const FVector At((Arg(Args, 1) + 0.5) * 100.0, (Arg(Args, 2) + 0.5) * 100.0, Arg(Args, 3) * 100.0);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ADNIOpticStand* Optic = World->SpawnActor<ADNIOpticStand>(Class, At, FRotator(0.0, Arg(Args, 4), 0.0), Params);
			if (Optic)
			{
				APlayerController* PC = World->GetFirstPlayerController();
				Optic->OnPlaced(PC ? PC->GetPawn() : nullptr);
				UE_LOG(LogDNI, Display, TEXT("dni.Optics.Spawn: %s #%d at %s"), *Optic->GetName(), Optics(World).Num() - 1, *At.ToCompactString());
			}
		}));

	/** dni.Optics.AimAt Index X Y Z: aim optic #Index (spawn order) so its beam goes to the point. */
	FAutoConsoleCommandWithWorldAndArgs AimAt(TEXT("dni.Optics.AimAt"),
		TEXT("dni.Optics.AimAt Index X Y Z: aim optic #Index at a world point (from where the light leaves it)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			TArray<ADNIOpticStand*> All = Optics(World);
			const int32 Index = static_cast<int32>(Arg(Args, 0, -1));
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!All.IsValidIndex(Index) || Args.Num() < 4 || !Solver)
			{
				return;
			}
			ADNIOpticStand* Optic = All[Index];
			const FVector Target(Arg(Args, 1), Arg(Args, 2), Arg(Args, 3));
			// Twice, the second from where the light really leaves after the first turn.
			for (int32 Pass = 0; Pass < 3; ++Pass)
			{
				const FDNIBeamReport Report = Solver->ReportBeam(Optic, Optic->GetAimHead());
				const FVector From = Report.bValid ? Report.Origin : Optic->GetHeadLocation(Optic->GetAimHead());
				Optic->AimBeam(Optic->GetAimHead(), Target - From);
				Solver->SolveNow();
			}
		}));

	/**
	 * dni.Optics.Collector Spawn X Y Z [Yaw]       a ridge collector with its foot at the point (and a yard control post nowhere: use Control)
	 * dni.Optics.Collector Control X Y Z [Yaw]     a yard control post
	 * dni.Optics.Collector Aim X Y Z [instant]     send the nearest-to-the-player collector's patch there (motor, or at once)
	 * dni.Optics.Collector AimPlayer [instant]     ... to where the player looks
	 * dni.Optics.Collector Tracking T              clock drive 0..1 on every collector
	 * dni.Optics.Collector Info                    log every collector: glass, goal, sunlit, landing, power arriving
	 */
	FAutoConsoleCommandWithWorldAndArgs CollectorCmd(TEXT("dni.Optics.Collector"),
		TEXT("dni.Optics.Collector Spawn|Control X Y Z [Yaw] | Aim X Y Z [instant] | AimPlayer [instant] | Tracking T | Info"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!World || !Solver || Args.Num() < 1)
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Optics.Collector Spawn|Control X Y Z [Yaw] | Aim X Y Z [instant] | AimPlayer [instant] | Tracking T | Info"));
				return;
			}
			const FString Verb = Args[0];
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			const FVector Near = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (Verb.Equals(TEXT("Spawn"), ESearchCase::IgnoreCase) || Verb.Equals(TEXT("Control"), ESearchCase::IgnoreCase))
			{
				const FVector At(Arg(Args, 1), Arg(Args, 2), Arg(Args, 3));
				const FRotator Rot(0.0, Arg(Args, 4, 90.0), 0.0);
				AActor* Made = Verb.Equals(TEXT("Spawn"), ESearchCase::IgnoreCase)
					? static_cast<AActor*>(World->SpawnActor<ADNIRidgeCollector>(ADNIRidgeCollector::StaticClass(), At, Rot, Params))
					: static_cast<AActor*>(World->SpawnActor<ADNICollectorControl>(ADNICollectorControl::StaticClass(), At, Rot, Params));
				if (Made)
				{
					Made->Tags.Add(TEXT("DNIOpticsTest"));
					UE_LOG(LogDNI, Display, TEXT("dni.Optics.Collector: %s at %s"), *Made->GetName(), *At.ToCompactString());
				}
				return;
			}
			if (Verb.Equals(TEXT("Tracking"), ESearchCase::IgnoreCase))
			{
				for (TActorIterator<ADNIRidgeCollector> It(World); It; ++It)
				{
					It->SetTracking(static_cast<float>(Arg(Args, 1, 1.0)));
				}
				return;
			}
			if (Verb.Equals(TEXT("Info"), ESearchCase::IgnoreCase))
			{
				for (TActorIterator<ADNIRidgeCollector> It(World); It; ++It)
				{
					const FDNIBeamReport Report = Solver->ReportBeam(*It, 0);
					UE_LOG(LogDNI, Display, TEXT("dni.Optics.Collector %s: glass %s goal %s (%.0f m) slewing %d sunlit %.2f; leaves %.3f, lands %s (%.0f cm from goal), arrives %.3f; sun %s"),
						*It->GetName(), *It->GetPivotLocation().ToCompactString(), *It->GetGoal().ToCompactString(),
						FVector::Dist(It->GetPivotLocation(), It->GetGoal()) / 100.0, It->IsSlewing(), It->GetSunlit(), Report.Leaving,
						*Report.Landing.ToCompactString(), FVector::Dist(Report.Landing, It->GetGoal()), Report.Arriving, *Solver->GetSunDirection().ToCompactString());
					// A fixed glass turns the outgoing beam by the same angle the sun moves; a drive takes Tracking of that away.
					const double CmPerMin = FVector::Dist(It->GetPivotLocation(), It->GetGoal()) * FMath::DegreesToRadians(Solver->GetSunRate()) * (1.0 - It->Tracking);
					UE_LOG(LogDNI, Display, TEXT("dni.Optics.Collector %s: tracking %.2f, sun bearing %.3f moving %.4f deg/min -> the patch walks ~%.0f cm a minute (%.1f min per 40 cm)"),
						*It->GetName(), It->Tracking, Solver->GetSunBearing(), Solver->GetSunRate(), CmPerMin, CmPerMin > 0.01 ? 40.0 / CmPerMin : 9999.0);
				}
				return;
			}
			ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World, Near);
			if (!Collector)
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Optics.Collector: no ridge collector in this world"));
				return;
			}
			if (Verb.Equals(TEXT("Aim"), ESearchCase::IgnoreCase) && Args.Num() >= 4)
			{
				Collector->SetTarget(FVector(Arg(Args, 1), Arg(Args, 2), Arg(Args, 3)), Arg(Args, 4) != 0.0);
			}
			else if (Verb.Equals(TEXT("AimPlayer"), ESearchCase::IgnoreCase) && PC)
			{
				FVector Eye;
				FRotator Look;
				PC->GetPlayerViewPoint(Eye, Look);
				FCollisionQueryParams Query(SCENE_QUERY_STAT(DNICollectorCmd), true, Pawn);
				FHitResult Hit;
				if (World->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * 600000.0, ECC_Visibility, Query))
				{
					Collector->SetTarget(Hit.ImpactPoint, Arg(Args, 1) != 0.0);
				}
			}
			Solver->SolveNow();
		}));

	/**
	 * dni.Optics.Block Generator|Player|X Y Z [Clear]: stand a 2 x 2 m timber board (real collision, blocks light) in the beam that
	 * reaches the nearest solar generator (or what the player looks at, or a point), 1.5 m in front of where the light lands, square to
	 * it. "dni.Optics.Block Clear" takes the boards away. For the playable proof: a physical obstruction, not a re-aim.
	 */
	FAutoConsoleCommandWithWorldAndArgs BlockCmd(TEXT("dni.Optics.Block"), TEXT("dni.Optics.Block Generator | Player | X Y Z | Clear"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!World || !Solver || Args.Num() < 1)
			{
				return;
			}
			if (Args[0].Equals(TEXT("Clear"), ESearchCase::IgnoreCase))
			{
				for (TActorIterator<AActor> It(World); It; ++It)
				{
					if (It->ActorHasTag(TEXT("DNIBeamBlock")))
					{
						It->Destroy();
					}
				}
				Solver->RequestSolve();
				return;
			}
			APlayerController* PC = World->GetFirstPlayerController();
			FVector Target = FVector::ZeroVector;
			if (Args[0].Equals(TEXT("Generator"), ESearchCase::IgnoreCase))
			{
				const FVector Near = PC && PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : FVector::ZeroVector;
				double Best = UE_BIG_NUMBER;
				for (TActorIterator<AActor> It(World); It; ++It)
				{
					if (It->GetClass()->GetName().Contains(TEXT("SolarGenerator")) && FVector::DistSquared(It->GetActorLocation(), Near) < Best)
					{
						Best = FVector::DistSquared(It->GetActorLocation(), Near);
						Target = It->GetActorLocation() + FVector(0.0, 0.0, 120.0);
					}
				}
			}
			else if (Args[0].Equals(TEXT("Player"), ESearchCase::IgnoreCase) && PC)
			{
				FVector Eye;
				FRotator Look;
				PC->GetPlayerViewPoint(Eye, Look);
				FHitResult Hit;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(DNIBlockCmd), true, PC->GetPawn());
				if (World->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * 100000.0, ECC_Visibility, Query))
				{
					Target = Hit.ImpactPoint;
				}
			}
			else if (Args.Num() >= 3)
			{
				Target = FVector(Arg(Args, 0), Arg(Args, 1), Arg(Args, 2));
			}
			if (Target.IsZero())
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Optics.Block: nothing to block"));
				return;
			}
			// The beam ending nearest the target: back 1.5 m along it.
			FVector Incoming = FVector::ZeroVector, Landing = Target;
			double Best = 600.0;
			for (const FDNIBeamSegment& Segment : Solver->GetLastSegments())
			{
				const double D = FVector::Dist(Segment.End, Target);
				if (Segment.bHit && D < Best && Segment.Power.GetLuminance() > 0.f)
				{
					Best = D;
					Incoming = (Segment.End - Segment.Start).GetSafeNormal();
					Landing = Segment.End;
				}
			}
			if (Incoming.IsZero())
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Optics.Block: no beam lands within 6 m of %s"), *Target.ToCompactString());
				return;
			}
			const FVector At = Landing - Incoming * 150.0;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FTransform Place(FRotationMatrix::MakeFromX(Incoming).ToQuat(), At, FVector(0.04, 2.0, 2.0));
			AStaticMeshActor* Board = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Place, Params);
			if (Board)
			{
				Board->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				DNIArt::SetMesh(Board->GetStaticMeshComponent(), DNIArt::Shape(TEXT("Cube")));
				Board->Tags.Add(TEXT("DNIBeamBlock"));
				UE_LOG(LogDNI, Display, TEXT("dni.Optics.Block: board at %s across the beam landing at %s"), *At.ToCompactString(), *Landing.ToCompactString());
			}
			Solver->RequestSolve();
		}));

	/** dni.Optics.Bench [N]: time N solves (default 30) on this map and log ms per solve and segments. */
	FAutoConsoleCommandWithWorldAndArgs Bench(TEXT("dni.Optics.Bench"), TEXT("dni.Optics.Bench [N]: time N solves, log ms per solve."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!Solver)
			{
				return;
			}
			const int32 Count = FMath::Clamp(static_cast<int32>(Arg(Args, 0, 30.0)), 1, 1000);
			const double Start = FPlatformTime::Seconds();
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Solver->SolveNow();
			}
			UE_LOG(LogDNI, Display, TEXT("dni.Optics.Bench: %.2f ms per solve, %d segments, valley scale %d"),
				(FPlatformTime::Seconds() - Start) * 1000.0 / Count, Solver->GetLastSegments().Num(), Solver->IsValleyScale());
		}));

	/** dni.Optics.Clear: remove every placed optic. */
	/** Pictures only: un-pause the game (a menu left open by an earlier picture request freezes the camera). */
	FAutoConsoleCommandWithWorldAndArgs Unpause(TEXT("dni.Optics.Unpause"), TEXT("Pictures: un-pause the game so view cameras move."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (World && UGameplayStatics::IsGamePaused(World))
			{
				UGameplayStatics::SetGamePaused(World, false);
				UE_LOG(LogDNI, Display, TEXT("dni.Optics.Unpause: the game was paused; un-paused"));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs Clear(TEXT("dni.Optics.Clear"), TEXT("Remove every placed optic."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			for (ADNIOpticStand* Optic : Optics(World))
			{
				Optic->Destroy();
			}
			// And the scaffolds dni.Optics.Spawn Scaffold put up.
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->Tags.Contains(TEXT("DNIOpticsTest")))
				{
					It->Destroy();
				}
			}
		}));

	/** dni.Optics.Aim Index: enter aim mode on optic #Index as the player would with E. */
	FAutoConsoleCommandWithWorldAndArgs EnterAim(TEXT("dni.Optics.Aim"), TEXT("dni.Optics.Aim Index: enter aim mode on optic #Index. dni.Optics.Aim -1 leaves it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return;
			}
			UDNIAimModeComponent* Aim = Pawn->FindComponentByClass<UDNIAimModeComponent>();
			if (!Aim)
			{
				// PLAYER has not added it yet: a temporary one, so the pictures can be taken.
				Aim = NewObject<UDNIAimModeComponent>(Pawn, TEXT("AimModeForTests"));
				Aim->RegisterComponent();
			}
			TArray<ADNIOpticStand*> All = Optics(World);
			const int32 Index = static_cast<int32>(Arg(Args, 0, -1));
			if (All.IsValidIndex(Index))
			{
				Aim->Begin(All[Index]);
			}
			else
			{
				Aim->End(true);
			}
		}));

	/** dni.Optics.Look DX DY [Precision]: feed aim mode a mouse movement. */
	FAutoConsoleCommandWithWorldAndArgs Look(TEXT("dni.Optics.Look"), TEXT("dni.Optics.Look DX DY [1 = precision]: turn the aim-mode view."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			UDNIAimModeComponent* Aim = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIAimModeComponent>() : nullptr;
			if (Aim)
			{
				Aim->AddLook(FVector2D(Arg(Args, 0), Arg(Args, 1)), Arg(Args, 2) > 0.5);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs Snap(TEXT("dni.Optics.Snap"), TEXT("Aim mode: Q, snap to the cell under the crosshair."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			if (UDNIAimModeComponent* Aim = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIAimModeComponent>() : nullptr)
			{
				Aim->Snap();
			}
		}));

	/** dni.Optics.Report: log every optic's beams (landing, leaving, arriving, fed) and every credited receiver. */
	FAutoConsoleCommandWithWorldAndArgs Report(TEXT("dni.Optics.Report"), TEXT("Log every optic's beams and every receiver's credit."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!Solver)
			{
				return;
			}
			Solver->SolveNow();
			int32 Index = 0;
			float SourceArrived = 0.f;
			int32 Rays = 0;
			for (const FDNIBeamSegment& Segment : Solver->GetLastSegments())
			{
				if (Segment.Bounce == 0)
				{
					SourceArrived += Segment.Arrived.GetLuminance();
					++Rays;
				}
			}
			UE_LOG(LogDNI, Display, TEXT("[Optics] %d segments; source: %d rays, %.4f arrives at their ends"), Solver->GetLastSegments().Num(), Rays, SourceArrived);
			// What the rays of a beam end on, by power: "Actor.Component 0.42, ..." (finds unexpected blockers).
			const auto EndsOn = [Solver](const AActor* Emitter, int32 Head)
			{
				TMap<FString, float> On;
				for (const FDNIBeamSegment& Segment : Solver->GetLastSegments())
				{
					if (Segment.Emitter.Get() == Emitter && Segment.Head == Head && (Emitter || Segment.Bounce == 0))
					{
						const FString Name = Segment.bHit ? FString::Printf(TEXT("%s.%s"), *GetNameSafe(Segment.HitActor.Get()), *GetNameSafe(Segment.HitComponent.Get())) : FString(TEXT("(nothing)"));
						On.FindOrAdd(Name) += Segment.Power.GetLuminance();
					}
				}
				On.ValueSort([](float A, float B) { return A > B; });
				FString Out;
				int32 Shown = 0;
				for (const TPair<FString, float>& It : On)
				{
					Out += FString::Printf(TEXT("%s%s %.3f"), Shown ? TEXT(", ") : TEXT(""), *It.Key, It.Value);
					if (++Shown == 4)
					{
						break;
					}
				}
				return Out;
			};
			for (const FDNIBeamSegment& Segment : Solver->GetLastSegments())
			{
				if (Segment.Bounce == 0)
				{
					UE_LOG(LogDNI, Display, TEXT("[Optics] source rays end on: %s"), *EndsOn(Segment.Emitter.Get(), Segment.Head));
					break;
				}
			}
			for (ADNIOpticStand* Optic : Optics(World))
			{
				for (int32 Head = 0; Head < 4; ++Head)
				{
					const FDNIBeamReport Beam = Solver->ReportBeam(Optic, Head);
					if (!Beam.bValid)
					{
						continue;
					}
					UE_LOG(LogDNI, Display, TEXT("[Optics] #%d %s head %d: leaves %.4f from %s dir %s, lands %s (%.1f m), arrives %.4f, feeds %d"),
						Index, *Optic->GetClass()->GetName(), Head, Beam.Leaving, *Beam.Origin.ToCompactString(), *Beam.Direction.ToCompactString(),
						*Beam.Landing.ToCompactString(), FVector::Dist(Beam.Origin, Beam.Landing) / 100.0, Beam.Arriving, Beam.Fed.Num());
					UE_LOG(LogDNI, Display, TEXT("[Optics] #%d head %d rays end on: %s"), Index, Head, *EndsOn(Optic, Head));
				}
				++Index;
			}
		}));
}

namespace
{
	/** dni.Sun [Info | Bearing B | Minutes M]: the valley sun (OPTICS owns it). Tests and tuning only. */
	FAutoConsoleCommandWithWorldAndArgs SunCommand(TEXT("dni.Sun"),
		TEXT("dni.Sun [Info | Bearing B | Minutes M]: the valley sun on its SE->SW arc (game clock; dni.Sun.Rate = deg/min)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!Solver)
			{
				return;
			}
			const FString Verb = Args.Num() > 0 ? Args[0] : FString(TEXT("Info"));
			if (Verb.Equals(TEXT("Bearing"), ESearchCase::IgnoreCase) && Args.Num() > 1)
			{
				Solver->SetSunBearing(Arg(Args, 1, 180.0));
			}
			else if (Verb.Equals(TEXT("Minutes"), ESearchCase::IgnoreCase) && Args.Num() > 1)
			{
				Solver->SetSunBearing(Solver->SunStartBearing + Arg(Args, 1, 0.0) * Solver->SunDegPerMinute);
			}
			const double B = Solver->GetSunBearing();
			UE_LOG(LogDNI, Display, TEXT("dni.Sun: bearing %.3f, elevation %.2f deg, %.1f minutes on the clock, %.4f deg/min, travel %s"),
				B, Solver->GetArcElevation(B), Solver->GetSunMinutes(), Solver->GetSunRate(), *Solver->GetSunDirection().ToCompactString());
		}));

	/** dni.Optics.Mark Here | X Y Z | Clear: the farmer's target mark (SIBLINGS binds the real key to MarkFromView). */
	FAutoConsoleCommandWithWorldAndArgs MarkCommand(TEXT("dni.Optics.Mark"),
		TEXT("dni.Optics.Mark Here | X Y Z | Clear: put the target mark where the player looks (60 m), at a point, or take it away."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNIOpticsSubsystem* Solver = UDNIOpticsSubsystem::Get(World);
			if (!Solver)
			{
				return;
			}
			if (Args.Num() >= 3)
			{
				Solver->SetTargetMark(FVector(Arg(Args, 0), Arg(Args, 1), Arg(Args, 2)));
			}
			else if (Args.Num() > 0 && Args[0].Equals(TEXT("Clear"), ESearchCase::IgnoreCase))
			{
				Solver->ClearTargetMark();
			}
			else if (!Solver->MarkFromView(World ? World->GetFirstPlayerController() : nullptr))
			{
				UE_LOG(LogDNI, Warning, TEXT("dni.Optics.Mark: nothing within 60 m in view"));
			}
			UE_LOG(LogDNI, Display, TEXT("dni.Optics.Mark: %s"), Solver->HasTargetMark() ? *Solver->GetTargetMark().ToCompactString() : TEXT("none"));
		}));
}
