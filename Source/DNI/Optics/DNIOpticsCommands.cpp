// Console commands for tests and proof pictures (tools/shots.sh "exec" lines). Not for players.
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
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
