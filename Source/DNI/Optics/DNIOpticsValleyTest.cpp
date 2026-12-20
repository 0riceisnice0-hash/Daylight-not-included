// dni.Optics.ValleyTest: the valley-scale optics checks, in code, on any map (no Valley map needed). Builds a stand-in valley far from
// everything (a 450 m ridge, a town floor 0.6-1.6 km away, all real size), runs the checks, removes it, and writes
// Saved/optics_valley_selftest.txt (one PASS/FAIL line per check, with the numbers). Run: sh tools/optics_selftest.sh
//   1 ridge beam -> receiver in town (credit, patch size, ray end = beam report = credit, visible beam along the same rays)
//   2 a placed mirror in town redirects it precisely onto a second receiver; 2b the hand mirror does the same
//   3 an obstacle (a house wall) cuts it off; removed, the light comes back
//   4 streaming: the heightfield does not block a clear route; a spur blocks; the spur streamed out (collision off) STILL blocks;
//     the ridge under the collector streamed out: the beam still arrives; the collector is never spatially unloaded
//   5 sun moves 2 degrees: perfect drive holds the patch, rusty drive creeps a little, fixed glass loses it
//   6 ridge in shadow: no light, and it says so
//   7 splitter: a limited beam split between two receivers
//   8 time per solve at valley scale
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Optics/DNIBeamSplitter.h"
#include "Optics/DNIBeamVisuals.h"
#include "Optics/DNIHandMirrorComponent.h"
#include "Optics/DNIMirror.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIRidgeCollector.h"
#include "Optics/DNIValleyHeightfield.h"
#include "Player/DNIArt.h"

namespace
{
	const FName TestTag(TEXT("DNIValleyTest"));
	/** Far from any map's own content (the cave sits within ~1 km of zero). Sun is to the south (+Y), so its rays leave the world. */
	const FVector Base(-600000.0, 400000.0, -300000.0);

	struct FValleyTest
	{
		UWorld* World = nullptr;
		UDNIOpticsSubsystem* Optics = nullptr;
		TArray<AActor*> Made;
		TArray<FString> Lines;
		int32 Passed = 0;
		int32 Failed = 0;

		void Check(const TCHAR* Name, bool bOk, const FString& Detail)
		{
			(bOk ? Passed : Failed)++;
			const FString Line = FString::Printf(TEXT("%s %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), Name, *Detail);
			Lines.Add(Line);
			UE_LOG(LogDNI, Display, TEXT("ValleyTest %s"), *Line);
		}
		void Note(const FString& Text)
		{
			Lines.Add(TEXT("  ") + Text);
			UE_LOG(LogDNI, Display, TEXT("ValleyTest   %s"), *Text);
		}

		AStaticMeshActor* Block(const FVector& Centre, const FVector& Extent, bool bTerrain)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Base + Centre, FRotator::ZeroRotator, Params);
			Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			DNIArt::SetMesh(Actor->GetStaticMeshComponent(), DNIArt::Shape(TEXT("Cube")));
			Actor->SetActorScale3D(Extent / 50.0);
			Actor->Tags.Add(TestTag);
			if (bTerrain)
			{
				Actor->Tags.Add(TEXT("DNITerrain"));
			}
			Made.Add(Actor);
			return Actor;
		}

		/** A receiver: an opaque light box with no collision, credited to an empty actor. */
		AActor* Receiver(const FVector& Centre, const FVector& Extent)
		{
			FActorSpawnParameters Params;
			AActor* Owner = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Base + Centre), Params);
			Owner->Tags.Add(TestTag);
			FDNILightVolume Volume;
			Volume.Transform = FTransform(Base + Centre);
			Volume.Extent = Extent;
			Volume.Absorb = 1.f;
			Optics->RegisterVolume(Owner, Volume);
			Made.Add(Owner);
			return Owner;
		}

		template <class T>
		T* Spawn(const FVector& At, double Yaw = 0.0)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			T* Actor = World->SpawnActor<T>(T::StaticClass(), FTransform(FRotator(0.0, Yaw, 0.0), Base + At), Params);
			if (Actor)
			{
				Actor->Tags.Add(TestTag);
				Made.Add(Actor);
			}
			return Actor;
		}

		void Solve()
		{
			Optics->SolveNow();
		}

		void Remove(AActor* Actor)
		{
			if (Actor)
			{
				Optics->UnregisterOwner(Actor);
				Made.Remove(Actor);
				Actor->Destroy();
			}
		}

		void Clear()
		{
			for (AActor* Actor : Made)
			{
				if (IsValid(Actor))
				{
					Optics->UnregisterOwner(Actor);
					Actor->Destroy();
				}
			}
			Made.Reset();
		}
	};

	/** Furthest ray end of Optic's beam from Point, and how many ends are within Radius. */
	void Spread(const UDNIOpticsSubsystem* Optics, const AActor* Optic, const FVector& Point, double Radius, double& OutMax, int32& OutInside, int32& OutAll)
	{
		const FDNIBeamReport Report = Optics->ReportBeam(Optic, 0);
		OutMax = 0.0;
		OutInside = 0;
		OutAll = Report.Ends.Num();
		for (const FVector& End : Report.Ends)
		{
			const double D = FVector::Dist2D(End, Point);
			OutMax = FMath::Max(OutMax, D);
			OutInside += D <= Radius ? 1 : 0;
		}
	}

	void Run(UWorld* World)
	{
		FValleyTest T;
		T.World = World;
		T.Optics = UDNIOpticsSubsystem::Get(World);
		if (!World || !T.Optics)
		{
			UE_LOG(LogDNI, Warning, TEXT("dni.Optics.ValleyTest: no game world"));
			return;
		}
		UDNIOpticsSubsystem* Optics = T.Optics;
		const bool bHadExternalSun = Optics->HasExternalSun();
		const FDNIValleyHeightfield SavedField = Optics->GetHeightfield();
		Optics->GetMutableHeightfield().Reset();
		Optics->ClearSunDirection();
		T.Lines.Add(FString::Printf(TEXT("dni.Optics.ValleyTest %s  map %s"), *FDateTime::Now().ToString(), *World->GetMapName()));

		// ---------------------------------------------------------------- the stand-in valley (Y = south, the sun is south and 7 deg up)
		// Ridge: 450 m high, its south face at Y = 0. Town floor: z 0, from 600 m to 1.6 km south of the ridge.
		AStaticMeshActor* Ridge = T.Block(FVector(0.0, -20000.0, 22500.0), FVector(30000.0, 20000.0, 22500.0), true);
		T.Block(FVector(0.0, 60000.0, -500.0), FVector(50000.0, 60000.0, 500.0), true);
		T.Block(FVector(0.0, 160000.0, -500.0), FVector(50000.0, 40000.0, 500.0), true);
		ADNIRidgeCollector* Collector = T.Spawn<ADNIRidgeCollector>(FVector(0.0, -1200.0, 45000.0), 90.0);
		Collector->Tracking = 1.f;
		const FVector TargetA = Base + FVector(0.0, 110000.0, 50.0);
		AActor* RecA = T.Receiver(FVector(0.0, 110000.0, 50.0), FVector(100.0, 100.0, 50.0));
		Collector->SetTarget(TargetA, true);
		T.Solve();
		T.Solve();
		T.Note(FString::Printf(TEXT("collector glass at %s, %.0f m from the target, sun %s, valley scale %d"),
			*(Collector->GetPivotLocation() - Base).ToCompactString(), FVector::Dist(Collector->GetPivotLocation(), TargetA) / 100.0,
			*Optics->GetSunDirection().ToCompactString(), Optics->IsValleyScale()));

		// ---------------------------------------------------------------- 1 ridge -> town
		const float CreditA = Optics->GetCredit(RecA);
		const FDNIBeamReport ReportA = Optics->ReportBeam(Collector, 0);
		double MaxOff;
		int32 Inside, All;
		Spread(Optics, Collector, TargetA, 100.0, MaxOff, Inside, All);
		float FedA = 0.f;
		for (const TPair<TWeakObjectPtr<UObject>, float>& Fed : ReportA.Fed)
		{
			FedA += Fed.Key.Get() == RecA ? Fed.Value : 0.f;
		}
		T.Check(TEXT("1 ridge beam reaches a receiver in town"), CreditA > 0.6f && Inside == All && All > 0,
			FString::Printf(TEXT("credit %.3f (beam leaving %.3f, %.0f m), %d of %d rays inside the 2 x 2 m receiver, furthest ray end %.0f cm off"),
				CreditA, ReportA.Leaving, FVector::Dist(ReportA.Origin, ReportA.Landing) / 100.0, Inside, All, MaxOff));
		T.Check(TEXT("1b ray ends, beam report and credit agree"),
			FVector::Dist(ReportA.Landing, TargetA) < 60.0 && FMath::Abs(FedA - CreditA) < 0.001f && FMath::Abs(ReportA.Arriving - CreditA) < 0.01f,
			FString::Printf(TEXT("report lands %.0f cm from the aim point; report arriving %.3f, report feeds the receiver %.3f, receiver credited %.3f"),
				FVector::Dist(ReportA.Landing, TargetA), ReportA.Arriving, FedA, CreditA));
		{
			// The drawn beam is built from the same segments: inside along its axis, not 5 m beside it.
			const ADNIBeamVisuals* Visuals = nullptr;
			for (TActorIterator<ADNIBeamVisuals> It(World); It; ++It)
			{
				Visuals = *It;
			}
			if (Visuals)
			{
				int32 In = 0;
				for (double F : { 0.25, 0.5, 0.75, 0.97 })
				{
					In += Visuals->IsInBeam(FMath::Lerp(ReportA.Origin, ReportA.Landing, F)) ? 1 : 0;
				}
				const FVector Side = FVector::CrossProduct(ReportA.Direction, FVector::UpVector).GetSafeNormal() * 500.0;
				const bool bBeside = Visuals->IsInBeam(FMath::Lerp(ReportA.Origin, ReportA.Landing, 0.5) + Side);
				T.Check(TEXT("1c the visible beam follows the same rays"), In == 4 && !bBeside,
					FString::Printf(TEXT("%d of 4 points on the ray axis are inside the drawn beam; 5 m beside it: %s"), In, bBeside ? TEXT("inside (wrong)") : TEXT("outside")));
			}
			else
			{
				T.Note(TEXT("1c skipped: no ADNIBeamVisuals in this world"));
			}
		}
		Collector->SetTarget(TargetA + FVector(300.0, 0.0, 0.0), true);
		T.Solve();
		const float Off3m = Optics->GetCredit(RecA);
		Collector->SetTarget(TargetA, true);
		T.Solve();
		T.Check(TEXT("1d aimed 3 m beside the receiver, it gets nothing"), Off3m < 0.01f, FString::Printf(TEXT("credit %.4f"), Off3m));

		// ---------------------------------------------------------------- 3 obstacle
		{
			// A house-sized wall 40 m before the target, across the beam.
			const FVector Along = (TargetA - Collector->GetPivotLocation()).GetSafeNormal();
			const FVector At = TargetA - Along * 4000.0;
			AStaticMeshActor* Wall = T.Block(At - Base, FVector(500.0, 50.0, 800.0), false);
			T.Solve();
			const float Blocked = Optics->GetCredit(RecA);
			T.Remove(Wall);
			T.Solve();
			const float Back = Optics->GetCredit(RecA);
			T.Check(TEXT("3 an obstacle cuts the beam off"), Blocked < 0.01f && Back > 0.6f,
				FString::Printf(TEXT("wall in the way: %.4f; wall gone: %.3f"), Blocked, Back));
		}

		// ---------------------------------------------------------------- 2 a placed mirror redirects precisely
		{
			ADNIMirror* Mirror = T.Spawn<ADNIMirror>(FVector(0.0, 110000.0 - 400.0, 0.0), 0.0);
			const FVector Glass = Mirror->GetPivotLocation();
			Collector->SetTarget(Glass, true);
			AActor* RecB = T.Receiver(FVector(800.0, 110000.0 - 400.0, 25.0), FVector(50.0, 50.0, 25.0));
			const FVector TargetB = Base + FVector(800.0, 110000.0 - 400.0, 25.0);
			for (int32 Pass = 0; Pass < 4; ++Pass)
			{
				T.Solve();
				const FDNIBeamReport R = Optics->ReportBeam(Mirror, 0);
				Mirror->AimBeam(0, TargetB - (R.bValid ? R.Origin : Glass));
			}
			T.Solve();
			const FDNIBeamReport R = Optics->ReportBeam(Mirror, 0);
			const float CreditB = Optics->GetCredit(RecB);
			T.Check(TEXT("2 a mirror in town redirects the ridge beam precisely"), CreditB > 0.45f && FVector::Dist2D(R.Landing, TargetB) < 30.0,
				FString::Printf(TEXT("caught %.3f of the beam, sent %.3f; lands %.0f cm from the aim point 8 m away; the 1 x 1 m receiver gets %.3f"),
					Optics->ReportBeam(Collector, 0).Arriving, R.Leaving, FVector::Dist2D(R.Landing, TargetB), CreditB));
			T.Remove(Mirror);
			T.Remove(RecB);
		}

		// ---------------------------------------------------------------- 2b the hand mirror
		{
			AActor* Holder = T.Spawn<AActor>(FVector(0.0, 110000.0 - 600.0, 150.0));
			UDNIHandMirrorComponent* Hand = NewObject<UDNIHandMirrorComponent>(Holder, TEXT("TestHandMirror"));
			Holder->SetRootComponent(Hand);
			Hand->RegisterComponent();
			const FVector HandAt = Base + FVector(0.0, 110000.0 - 600.0, 150.0);
			const FVector TargetC = Base + FVector(-500.0, 110000.0 - 600.0, 25.0);
			AActor* RecC = T.Receiver(FVector(-500.0, 110000.0 - 600.0, 25.0), FVector(50.0, 50.0, 25.0));
			Collector->SetTarget(HandAt, true);
			Hand->SetRaised(true);
			for (int32 Pass = 0; Pass < 60; ++Pass)
			{
				Hand->Hold(HandAt, TargetC, FVector::UpVector);
				T.Solve();
			}
			const FDNIBeamReport R = Optics->ReportBeam(Holder, 0);
			const float CreditC = Optics->GetCredit(RecC);
			T.Check(TEXT("2b the hand mirror puts the ridge patch on a bed 5 m away"), CreditC > 0.25f && R.bValid && FVector::Dist2D(R.Landing, TargetC) < 35.0,
				FString::Printf(TEXT("glass catches %.3f; sends %.3f; patch centre %.0f cm from the aim point; the 1 x 1 m bed gets %.3f"),
					Hand->GetReceivedPower(), R.Leaving, R.bValid ? FVector::Dist2D(R.Landing, TargetC) : -1.0, CreditC));
			Hand->SetRaised(false);
			T.Remove(Holder);
			T.Remove(RecC);
		}
		Collector->SetTarget(TargetA, true);
		T.Solve();

		// ---------------------------------------------------------------- 7 splitter
		{
			ADNIBeamSplitter* Splitter = T.Spawn<ADNIBeamSplitter>(FVector(0.0, 110000.0 - 1000.0, 0.0), 90.0);
			T.Solve();
			const FVector Head = Splitter->GetHeadLocation(0);
			Collector->SetTarget(Head, true);
			T.Solve();
			T.Solve();
			const FDNIBeamReport Pass = Optics->ReportBeam(Splitter, 0);
			const FDNIBeamReport Turn = Optics->ReportBeam(Splitter, 1);
			const float In = Optics->ReportBeam(Collector, 0).Arriving;
			T.Check(TEXT("7 a splitter shares a limited beam in two"), Pass.Leaving > 0.3f * In && Turn.Leaving > 0.3f * In && Pass.Leaving + Turn.Leaving <= In + 0.001f,
				FString::Printf(TEXT("arrives %.3f; straight on %.3f (lands %.0f m away), turned %.3f (lands %.0f m away)"),
					In, Pass.Leaving, FVector::Dist(Pass.Origin, Pass.Landing) / 100.0, Turn.Leaving, FVector::Dist(Turn.Origin, Turn.Landing) / 100.0));
			T.Remove(Splitter);
			Collector->SetTarget(TargetA, true);
			T.Solve();
		}

		// ---------------------------------------------------------------- 4 streaming
		{
			FDNIValleyHeightfield& Field = Optics->GetMutableHeightfield();
			const auto Bake = [&]()
			{
				Field.Allocate(FBox2D(FVector2D(Base.X - 30000.0, Base.Y - 30000.0), FVector2D(Base.X + 30000.0, Base.Y + 200000.0)), 1000.0);
				int32 Cursor = 0;
				Field.SampleLoaded(World, 10000000, Cursor);
				Field.Source = TEXT("test");
			};
			Bake();
			T.Solve();
			const float Clear = Optics->GetCredit(RecA);
			T.Check(TEXT("4a the heightfield does not block a clear route"), Clear > 0.6f,
				FString::Printf(TEXT("%d x %d samples at 10 m; credit %.3f"), Field.SizeX, Field.SizeY, Clear));

			// A spur 30 m high across the valley halfway down (the beam passes it ~100 m up? no: put it where the beam is low).
			const FVector Along = (TargetA - Collector->GetPivotLocation()).GetSafeNormal();
			const FVector Mid = TargetA - Along * 30000.0;     // 300 m before the target, the beam is ~120 m up
			const double SpurTop = Mid.Z - Base.Z + 2000.0;
			AStaticMeshActor* Spur = T.Block(FVector(Mid.X - Base.X, Mid.Y - Base.Y, SpurTop * 0.5), FVector(20000.0, 3000.0, SpurTop * 0.5), true);
			Bake();
			T.Solve();
			const float Loaded = Optics->GetCredit(RecA);
			Spur->SetActorEnableCollision(false);
			T.Solve();
			const float Unloaded = Optics->GetCredit(RecA);
			Field.Reset();
			T.Solve();
			const float NoField = Optics->GetCredit(RecA);
			T.Check(TEXT("4b terrain streamed out still blocks the beam"), Loaded < 0.01f && Unloaded < 0.01f,
				FString::Printf(TEXT("spur loaded: %.4f; spur's collision gone (streamed out): %.4f; and without the heightfield it would wrongly be %.3f"), Loaded, Unloaded, NoField));
			T.Remove(Spur);
			Bake();

			// The ridge under the collector streams out: the collector and its beam stay.
			Ridge->SetActorEnableCollision(false);
			T.Solve();
			const float RidgeGone = Optics->GetCredit(RecA);
			Ridge->SetActorEnableCollision(true);
			T.Check(TEXT("4c the ridge streamed out: the beam still arrives"), RidgeGone > 0.6f && !Collector->GetIsSpatiallyLoaded(),
				FString::Printf(TEXT("credit %.3f; collector spatially loaded: %s (must be no); it is also a streaming source"),
					RidgeGone, Collector->GetIsSpatiallyLoaded() ? TEXT("yes") : TEXT("no")));
			Field.Reset();
		}

		// ---------------------------------------------------------------- 5 the sun moves
		{
			const FVector Sun0 = Optics->GetSunDirection();
			const FVector Sun2 = FQuat(FVector::UpVector, FMath::DegreesToRadians(2.0)).RotateVector(Sun0);
			double Moved[3];
			const float Drives[3] = { 1.f, 0.95f, 0.f };
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Collector->Tracking = Drives[Index];
				Optics->SetSunDirection(Sun0);
				Collector->SetTarget(TargetA, true);
				T.Solve();
				const FVector Before = Optics->ReportBeam(Collector, 0).Landing;
				Optics->SetSunDirection(Sun2);
				Collector->Tick(0.f);
				T.Solve();
				Moved[Index] = FVector::Dist2D(Optics->ReportBeam(Collector, 0).Landing, Before);
			}
			Optics->ClearSunDirection();
			Collector->Tracking = 1.f;
			Collector->SetTarget(TargetA, true);
			T.Solve();
			T.Check(TEXT("5 the sun moves 2 degrees"), Moved[0] < 20.0 && Moved[1] > Moved[0] && Moved[1] < 0.2 * Moved[2] && Moved[2] > 1000.0,
				FString::Printf(TEXT("patch moved: perfect drive %.0f cm, rusty drive (0.95) %.0f cm, fixed glass %.0f cm (real sun: 2 degrees = 8 minutes)"),
					Moved[0], Moved[1], Moved[2]));
		}

		// ---------------------------------------------------------------- 6 shadow
		{
			// A peak to the south, between the ridge and the sun, well above the beam.
			AStaticMeshActor* Peak = T.Block(FVector(0.0, 250000.0, 100000.0), FVector(40000.0, 5000.0, 30000.0), false);
			T.Solve();
			const float Shaded = Optics->GetCredit(RecA);
			const float Lit = Collector->GetSunlit();
			const FString Title = Collector->GetAimTitle().ToString();
			T.Remove(Peak);
			T.Solve();
			T.Check(TEXT("6 the ridge in shadow sends nothing and says so"), Shaded < 0.001f && Lit == 0.f && Title.Contains(TEXT("shadow")),
				FString::Printf(TEXT("credit %.4f, sunlit %.2f, aim title \"%s\"; sun back: %.3f"), Shaded, Lit, *Title, Optics->GetCredit(RecA)));
		}

		// ---------------------------------------------------------------- 8 cost
		{
			const double Start = FPlatformTime::Seconds();
			for (int32 Index = 0; Index < 20; ++Index)
			{
				T.Solve();
			}
			const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0 / 20.0;
			T.Check(TEXT("8 one valley solve is cheap"), Ms < 4.0, FString::Printf(TEXT("%.2f ms per solve (%d segments) with the map's own light as well"), Ms, Optics->GetLastSegments().Num()));
		}

		T.Clear();
		Optics->GetMutableHeightfield() = SavedField;
		if (!bHadExternalSun)
		{
			Optics->ClearSunDirection();
		}
		Optics->SolveNow();
		T.Lines.Add(FString::Printf(TEXT("RESULT %d passed, %d failed"), T.Passed, T.Failed));
		UE_LOG(LogDNI, Display, TEXT("ValleyTest RESULT %d passed, %d failed"), T.Passed, T.Failed);
		FFileHelper::SaveStringToFile(FString::Join(T.Lines, TEXT("\n")) + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("optics_valley_selftest.txt")));
	}

	FAutoConsoleCommandWithWorldAndArgs ValleyTest(TEXT("dni.Optics.ValleyTest"),
		TEXT("Valley-scale optics checks on a stand-in valley built far away; writes Saved/optics_valley_selftest.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { Run(World); }));
}
