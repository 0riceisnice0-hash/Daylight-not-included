// dni.Optics.ValleyTest: the valley-scale optics checks, in code, on any map (no Valley map needed). Builds a stand-in valley far from
// everything (a 450 m ridge, a town floor 0.6-2 km away, all real size), runs the checks, removes it, and writes
// Saved/optics_valley_selftest.txt (one PASS/FAIL line per check, with the numbers). Run: sh tools/optics_selftest.sh
// The steps run a few frames apart: new or moved collision is only seen by traces after the physics scene has updated.
//   1 ridge beam -> receiver in town (credit; ray ends = beam report = credit; the visible beam along the same rays; 8 m off = nothing)
//   2 a placed mirror in town redirects it precisely onto a second receiver; 2b the hand mirror does the same
//   3 an obstacle (a house wall) cuts it off; removed, the light comes back
//   4 streaming (SIMULATED: our Valley map has no World Partition): the heightfield does not block a clear route; a spur blocks; the
//     spur streamed out (collision off) STILL blocks; the ridge under the collector streamed out: the beam still arrives
//   5 sun moves 2 degrees: perfect drive holds the patch, rusty drive creeps a little, fixed glass loses it
//   6 ridge in shadow: no light, and it says so
//   7 splitter: a limited beam split between two receivers
//   8 time per solve at valley scale
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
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

	struct FValleyTest : public TSharedFromThis<FValleyTest>
	{
		TWeakObjectPtr<UWorld> WorldPtr;
		UWorld* World = nullptr;
		UDNIOpticsSubsystem* Optics = nullptr;
		TArray<TWeakObjectPtr<AActor>> Made;
		TArray<FString> Lines;
		int32 Passed = 0;
		int32 Failed = 0;
		TArray<TFunction<void()>> Steps;
		int32 Next = 0;
		int32 Wait = 0;

		// The stand-in valley and what the steps share.
		bool bHadExternalSun = false;
		FDNIValleyHeightfield SavedField;
		AStaticMeshActor* Ridge = nullptr;
		ADNIRidgeCollector* Collector = nullptr;
		AActor* RecA = nullptr;
		FVector TargetA = FVector::ZeroVector;
		AActor* Temp = nullptr;
		AActor* Temp2 = nullptr;
		UDNIHandMirrorComponent* Hand = nullptr;
		float Numbers[8] = {};
		FVector Sun0 = FVector::ZeroVector;
		double Moved[3] = {};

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
			const FTransform At(FRotator::ZeroRotator, Base + Centre, Extent / 50.0);
			AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), At, Params);
			Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			DNIArt::SetMesh(Actor->GetStaticMeshComponent(), DNIArt::Shape(TEXT("Cube")));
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
			AActor* Owner = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Base + Centre));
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

		void Solve() { Optics->SolveNow(); }
		float Credit(const UObject* Owner) const { return Optics->GetCredit(Owner); }

		void Remove(AActor*& Actor)
		{
			if (Actor)
			{
				Optics->UnregisterOwner(Actor);
				Made.Remove(Actor);
				Actor->Destroy();
				Actor = nullptr;
			}
		}

		void BakeField()
		{
			FDNIValleyHeightfield& Field = Optics->GetMutableHeightfield();
			Field.Allocate(FBox2D(FVector2D(Base.X - 30000.0, Base.Y - 30000.0), FVector2D(Base.X + 30000.0, Base.Y + 200000.0)), 1000.0);
			int32 Cursor = 0;
			// Only the stand-in's own height range: the map's real terrain (if any) is kilometres above it.
			Field.SampleLoaded(World, 10000000, Cursor, Base.Z + 100000.0, Base.Z - 10000.0);
			Field.Source = TEXT("test");
		}

		void Finish()
		{
			for (const TWeakObjectPtr<AActor>& Actor : Made)
			{
				if (AActor* Live = Actor.Get())
				{
					Optics->UnregisterOwner(Live);
					Live->Destroy();
				}
			}
			Made.Reset();
			Optics->GetMutableHeightfield() = SavedField;
			Optics->SetTestSun(FVector::ZeroVector);
			if (!bHadExternalSun)
			{
				Optics->ClearSunDirection();
			}
			Optics->SolveNow();
			Lines.Add(FString::Printf(TEXT("RESULT %d passed, %d failed"), Passed, Failed));
			UE_LOG(LogDNI, Display, TEXT("ValleyTest RESULT %d passed, %d failed"), Passed, Failed);
			FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")) + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("optics_valley_selftest.txt")));
		}

		/** One step per few frames. */
		bool Tick()
		{
			if (!WorldPtr.IsValid())
			{
				return false;
			}
			if (Wait-- > 0)
			{
				return true;
			}
			if (Next >= Steps.Num())
			{
				Finish();
				return false;
			}
			Steps[Next++]();
			Wait = 3;
			return true;
		}

		void Build();
	};

	void FValleyTest::Build()
	{
		FValleyTest& T = *this;

		// ---------------------------------------------------------------- the stand-in valley (Y = south, the sun is south and 7 deg up)
		Steps.Add([&T]()
		{
			T.bHadExternalSun = T.Optics->HasExternalSun();
			T.SavedField = T.Optics->GetHeightfield();
			T.Optics->GetMutableHeightfield().Reset();
			// A fixed sun for the whole test (the real map's look pushes its own every frame): south, 7 degrees up.
			T.Optics->SetTestSun(FVector(0.0, -FMath::Cos(FMath::DegreesToRadians(7.0)), -FMath::Sin(FMath::DegreesToRadians(7.0))));
			T.Lines.Add(FString::Printf(TEXT("dni.Optics.ValleyTest %s  map %s"), *FDateTime::Now().ToString(), *T.World->GetMapName()));
			// Ridge: 450 m high, its south face at Y = 0. Town floor: z 0, from the ridge's foot to 2 km south.
			T.Ridge = T.Block(FVector(0.0, -20000.0, 22500.0), FVector(30000.0, 20000.0, 22500.0), true);
			T.Block(FVector(0.0, 60000.0, -500.0), FVector(50000.0, 60000.0, 500.0), true);
			T.Block(FVector(0.0, 160000.0, -500.0), FVector(50000.0, 40000.0, 500.0), true);
			T.Collector = T.Spawn<ADNIRidgeCollector>(FVector(0.0, -300.0, 45000.0), 90.0);   // 3 m from the lip: set further back, a beam going down 22 deg hits the terrace itself
			T.Collector->Tracking = 1.f;
			T.TargetA = Base + FVector(0.0, 110000.0, 10.0);
			// 4 x 8 m, 10 cm deep: the whole patch, core and halo, at its slant. Aimed at the middle of its top.
			T.RecA = T.Receiver(FVector(0.0, 110000.0, 5.0), FVector(200.0, 400.0, 5.0));
			T.Collector->SetTarget(T.TargetA, true);
		});

		// ---------------------------------------------------------------- 1 ridge -> town
		Steps.Add([&T]()
		{
			T.Solve();
			T.Solve();
			UDNIOpticsSubsystem* Optics = T.Optics;
			T.Note(FString::Printf(TEXT("collector glass at %s (rel.), %.0f m from the target, sun %s, valley scale %d, sunlit %.2f"),
				*(T.Collector->GetPivotLocation() - Base).ToCompactString(), FVector::Dist(T.Collector->GetPivotLocation(), T.TargetA) / 100.0,
				*Optics->GetSunDirection().ToCompactString(), Optics->IsValleyScale(), T.Collector->GetSunlit()));
			const float CreditA = T.Credit(T.RecA);
			const FDNIBeamReport Report = Optics->ReportBeam(T.Collector, 0);
			{
				// Diagnostics: where the first few collector rays end and on what; the stand-in ridge's real bounds.
				FVector Origin, Extent;
				T.Ridge->GetActorBounds(false, Origin, Extent);
				T.Note(FString::Printf(TEXT("ridge bounds centre %s extent %s (rel.)"), *(Origin - Base).ToCompactString(), *Extent.ToCompactString()));
				int32 Shown = 0;
				for (const FDNIBeamSegment& Segment : Optics->GetLastSegments())
				{
					if (Segment.Emitter.Get() == T.Collector && Shown < 4 && (Shown == 0 || Segment.Start.Z > 0.0))
					{
						++Shown;
						T.Note(FString::Printf(TEXT("ray %s -> %s dir %s hit %s.%s"), *(Segment.Start - Base).ToCompactString(), *(Segment.End - Base).ToCompactString(),
							*(Segment.End - Segment.Start).GetSafeNormal().ToCompactString(), *GetNameSafe(Segment.HitActor.Get()), *GetNameSafe(Segment.HitComponent.Get())));
					}
				}
			}
			float FedA = 0.f;
			for (const TPair<TWeakObjectPtr<UObject>, float>& Fed : Report.Fed)
			{
				FedA += Fed.Key.Get() == T.RecA ? Fed.Value : 0.f;
			}
			// Patch size on the ground: how far the ray ends spread, and the core (the nearest 60% of the rays).
			TArray<double> Off;
			for (const FVector& End : Report.Ends)
			{
				Off.Add(FVector::Dist2D(End, T.TargetA));
			}
			Off.Sort();
			const double Core = Off.Num() ? Off[FMath::Min(Off.Num() - 1, Off.Num() * 6 / 10)] : -1.0;
			const double Outer = Off.Num() ? Off.Last() : -1.0;
			T.Check(TEXT("1 ridge beam reaches a receiver in town"), CreditA > 0.6f,
				FString::Printf(TEXT("credit %.3f of a leaving %.3f over %.0f m; on the ground 60%% of the rays land within %.0f cm of the aim point, all within %.0f cm"),
					CreditA, Report.Leaving, FVector::Dist(Report.Origin, Report.Landing) / 100.0, Core, Outer));
			T.Check(TEXT("1b ray ends, beam report and credit agree"),
				FVector::Dist(Report.Landing, T.TargetA) < 60.0 && FMath::Abs(FedA - CreditA) < 0.001f && FMath::Abs(Report.Arriving - CreditA) < 0.01f,
				FString::Printf(TEXT("report lands %.0f cm from the aim point; report arriving %.3f, report feeds the receiver %.3f, receiver credited %.3f"),
					FVector::Dist(Report.Landing, T.TargetA), Report.Arriving, FedA, CreditA));
			const ADNIBeamVisuals* Visuals = nullptr;
			for (TActorIterator<ADNIBeamVisuals> It(T.World); It; ++It)
			{
				Visuals = *It;
			}
			if (Visuals)
			{
				// The drawn beam is built from the same segments: inside along its axis, not 5 m beside it.
				int32 In = 0;
				for (double F : { 0.25, 0.5, 0.75, 0.97 })
				{
					In += Visuals->IsInBeam(FMath::Lerp(Report.Origin, Report.Landing, F)) ? 1 : 0;
				}
				const FVector Side = FVector::CrossProduct(Report.Direction, FVector::UpVector).GetSafeNormal() * 500.0;
				const bool bBeside = Visuals->IsInBeam(FMath::Lerp(Report.Origin, Report.Landing, 0.5) + Side);
				T.Check(TEXT("1c the visible beam follows the same rays"), In == 4 && !bBeside,
					FString::Printf(TEXT("%d of 4 points on the ray axis are inside the drawn beam; 5 m beside it: %s"), In, bBeside ? TEXT("inside (wrong)") : TEXT("outside")));
			}
			else
			{
				T.Note(TEXT("1c skipped: no ADNIBeamVisuals in this world"));
			}
			T.Collector->SetTarget(T.TargetA + FVector(800.0, 0.0, 0.0), true);
			T.Solve();
			const float Off8m = T.Credit(T.RecA);
			T.Collector->SetTarget(T.TargetA, true);
			T.Solve();
			T.Check(TEXT("1d aimed 8 m beside the receiver, it gets nothing"), Off8m < 0.01f, FString::Printf(TEXT("credit %.4f"), Off8m));

			// Next: a house-sized wall 40 m before the target, across the beam.
			const FVector Along = (T.TargetA - T.Collector->GetPivotLocation()).GetSafeNormal();
			T.Temp = T.Block(T.TargetA - Along * 4000.0 - Base, FVector(500.0, 50.0, 800.0), false);
		});

		// ---------------------------------------------------------------- 3 obstacle
		Steps.Add([&T]()
		{
			T.Solve();
			T.Numbers[0] = T.Credit(T.RecA);
			T.Remove(T.Temp);
		});
		Steps.Add([&T]()
		{
			T.Solve();
			const float Back = T.Credit(T.RecA);
			T.Check(TEXT("3 an obstacle cuts the beam off"), T.Numbers[0] < 0.01f && Back > 0.6f,
				FString::Printf(TEXT("wall in the way: %.4f; wall gone: %.3f"), T.Numbers[0], Back));
			// Next: a placed mirror in town (tin tier, 1.15 m glass) and a 1 x 1 m receiver 8 m to the east of it.
			T.Temp = T.Spawn<ADNIMirror>(FVector(0.0, 109600.0, 0.0), 0.0);
			// A row of beds: 3 m along the beam (a low beam from a 1.5 m mirror stretches ~6x on flat ground), 1 m across.
			T.Temp2 = T.Receiver(FVector(800.0, 109600.0, 5.0), FVector(150.0, 50.0, 5.0));
		});

		// ---------------------------------------------------------------- 2 a placed mirror redirects precisely
		Steps.Add([&T]()
		{
			ADNIMirror* Mirror = Cast<ADNIMirror>(T.Temp);
			const FVector Glass = Mirror->GetPivotLocation();
			const FVector TargetB = Base + FVector(800.0, 109600.0, 10.0);
			T.Collector->SetTarget(Glass, true);
			for (int32 Pass = 0; Pass < 4; ++Pass)
			{
				T.Solve();
				const FDNIBeamReport R = T.Optics->ReportBeam(Mirror, 0);
				Mirror->AimBeam(0, TargetB - (R.bValid ? R.Origin : Glass));
			}
			T.Solve();
			const FDNIBeamReport R = T.Optics->ReportBeam(Mirror, 0);
			const float CreditB = T.Credit(T.Temp2);
			T.Check(TEXT("2 a mirror in town redirects the ridge beam precisely"), CreditB > 0.4f && FVector::Dist2D(R.Landing, TargetB) < 30.0,
				FString::Printf(TEXT("ridge beam arriving %.3f; the mirror sends %.3f; lands %.0f cm from the aim point 8 m away; the 3 x 1 m bed row gets %.3f"),
					T.Optics->ReportBeam(T.Collector, 0).Arriving, R.Leaving, FVector::Dist2D(R.Landing, TargetB), CreditB));
			T.Remove(T.Temp);
			T.Remove(T.Temp2);
			// Next: the hand mirror, 1.5 m up, and a 1 x 1 m bed 5 m to the west of it.
			T.Temp = T.Spawn<AActor>(FVector(0.0, 109400.0, 150.0));
			T.Hand = NewObject<UDNIHandMirrorComponent>(T.Temp, TEXT("TestHandMirror"));
			T.Temp->SetRootComponent(T.Hand);
			T.Hand->RegisterComponent();
			T.Temp2 = T.Receiver(FVector(-500.0, 109400.0, 5.0), FVector(50.0, 50.0, 5.0));
		});

		// ---------------------------------------------------------------- 2b the hand mirror
		Steps.Add([&T]()
		{
			const FVector HandAt = Base + FVector(0.0, 109400.0, 150.0);
			const FVector TargetC = Base + FVector(-500.0, 109400.0, 10.0);
			T.Collector->SetTarget(HandAt, true);
			T.Hand->SetRaised(true);
			for (int32 Pass = 0; Pass < 60; ++Pass)
			{
				T.Hand->Hold(HandAt, TargetC, FVector::UpVector);
				T.Solve();
			}
			const FDNIBeamReport R = T.Optics->ReportBeam(T.Temp, 0);
			const float CreditC = T.Credit(T.Temp2);
			const float In = T.Optics->ReportBeam(T.Collector, 0).Leaving;
			T.Check(TEXT("2b the hand mirror puts the ridge patch on a bed 5 m away"), CreditC > 0.25f && R.bValid && FVector::Dist2D(R.Landing, TargetC) < 45.0,
				FString::Printf(TEXT("the hand glass catches %.3f of %.3f; sends %.3f; patch centre %.0f cm from the aim point; the 1 x 1 m bed gets %.3f"),
					T.Hand->GetReceivedPower(), In, R.Leaving, R.bValid ? FVector::Dist2D(R.Landing, TargetC) : -1.0, CreditC));
			T.Hand->SetRaised(false);
			T.Hand = nullptr;
			T.Remove(T.Temp);
			T.Remove(T.Temp2);
			T.Collector->SetTarget(T.TargetA, true);
			// Next: a splitter in town.
			T.Temp = T.Spawn<ADNIBeamSplitter>(FVector(0.0, 109000.0, 0.0), 90.0);
		});

		// ---------------------------------------------------------------- 7 splitter
		Steps.Add([&T]()
		{
			ADNIBeamSplitter* Splitter = Cast<ADNIBeamSplitter>(T.Temp);
			T.Collector->SetTarget(Splitter->GetHeadLocation(0), true);
			T.Solve();
			T.Solve();
			const FDNIBeamReport Pass = T.Optics->ReportBeam(Splitter, 0);
			const FDNIBeamReport Turn = T.Optics->ReportBeam(Splitter, 1);
			const float In = T.Optics->ReportBeam(T.Collector, 0).Arriving;
			T.Check(TEXT("7 a splitter shares a limited beam in two"), Pass.Leaving > 0.25f * In && Turn.Leaving > 0.25f * In && Pass.Leaving + Turn.Leaving <= In + 0.001f,
				FString::Printf(TEXT("ridge beam arriving %.3f; straight on %.3f (lands %.0f m away), turned %.3f (lands %.0f m away)"),
					In, Pass.Leaving, FVector::Dist(Pass.Origin, Pass.Landing) / 100.0, Turn.Leaving, FVector::Dist(Turn.Origin, Turn.Landing) / 100.0));
			T.Remove(T.Temp);
			T.Collector->SetTarget(T.TargetA, true);
		});

		// ---------------------------------------------------------------- 4 streaming (simulated)
		Steps.Add([&T]()
		{
			T.BakeField();
			T.Solve();
			const FDNIValleyHeightfield& Field = T.Optics->GetHeightfield();
			const float Clear = T.Credit(T.RecA);
			for (const FDNIBeamSegment& Segment : T.Optics->GetLastSegments())
			{
				if (Segment.Emitter.Get() == T.Collector)
				{
					T.Note(FString::Printf(TEXT("4a first collector ray ends %.0f m out at %s on %s"), FVector::Dist(Segment.Start, Segment.End) / 100.0,
						*(Segment.End - Base).ToCompactString(), *GetNameSafe(Segment.HitActor.Get())));
					break;
				}
			}
			T.Check(TEXT("4a the heightfield does not block a clear route"), Clear > 0.6f,
				FString::Printf(TEXT("%d x %d samples at 10 m; credit %.3f"), Field.SizeX, Field.SizeY, Clear));
			// A spur across the valley 300 m before the target, its top 20 m above the beam there.
			const FVector Along = (T.TargetA - T.Collector->GetPivotLocation()).GetSafeNormal();
			const FVector Mid = T.TargetA - Along * 30000.0;
			const double Top = Mid.Z - Base.Z + 2000.0;
			T.Temp = T.Block(FVector(Mid.X - Base.X, Mid.Y - Base.Y, Top * 0.5), FVector(20000.0, 3000.0, Top * 0.5), true);
		});
		Steps.Add([&T]()
		{
			T.BakeField();
			T.Solve();
			T.Numbers[1] = T.Credit(T.RecA);
			T.Temp->SetActorEnableCollision(false);
		});
		Steps.Add([&T]()
		{
			T.Solve();
			T.Numbers[2] = T.Credit(T.RecA);
			T.Optics->GetMutableHeightfield().Reset();
			T.Solve();
			const float NoField = T.Credit(T.RecA);
			T.Check(TEXT("4b terrain streamed out still blocks the beam"), T.Numbers[1] < 0.01f && T.Numbers[2] < 0.01f && NoField > 0.6f,
				FString::Printf(TEXT("spur loaded: %.4f; spur's collision gone (as if streamed out): %.4f; the same without the heightfield: %.3f (would shine through)"),
					T.Numbers[1], T.Numbers[2], NoField));
			T.Remove(T.Temp);
		});
		Steps.Add([&T]()
		{
			T.BakeField();
			T.Ridge->SetActorEnableCollision(false);
		});
		Steps.Add([&T]()
		{
			T.Solve();
			const float RidgeGone = T.Credit(T.RecA);
			T.Ridge->SetActorEnableCollision(true);
			T.Check(TEXT("4c the ridge streamed out: the beam still arrives"), RidgeGone > 0.6f && !T.Collector->GetIsSpatiallyLoaded(),
				FString::Printf(TEXT("credit %.3f; collector spatially loaded: %s (must be no; it is also a streaming source)"),
					RidgeGone, T.Collector->GetIsSpatiallyLoaded() ? TEXT("yes") : TEXT("no")));
			T.Optics->GetMutableHeightfield().Reset();
		});

		// ---------------------------------------------------------------- 5 the sun moves
		Steps.Add([&T]()
		{
			T.Sun0 = T.Optics->GetSunDirection();
			const FVector Sun2 = FQuat(FVector::UpVector, FMath::DegreesToRadians(2.0)).RotateVector(T.Sun0);
			const float Drives[3] = { 1.f, 0.95f, 0.f };
			for (int32 Index = 0; Index < 3; ++Index)
			{
				T.Collector->Tracking = Drives[Index];
				T.Optics->SetTestSun(T.Sun0);
				T.Collector->SetTarget(T.TargetA, true);
				T.Solve();
				const FVector Before = T.Optics->ReportBeam(T.Collector, 0).Landing;
				T.Optics->SetTestSun(Sun2);
				T.Collector->Tick(0.f);
				T.Solve();
				T.Moved[Index] = FVector::Dist2D(T.Optics->ReportBeam(T.Collector, 0).Landing, Before);
			}
			T.Optics->SetTestSun(T.Sun0);
			T.Collector->Tracking = 1.f;
			T.Collector->SetTarget(T.TargetA, true);
			T.Solve();
			// A fixed mirror turns the beam by the sun's own turn; on the slanted ground the patch moves a little more than D x angle.
			const double Expect = FVector::Dist(T.Collector->GetPivotLocation(), T.TargetA) * FMath::DegreesToRadians(2.0);
			T.Check(TEXT("5 the sun moves 2 degrees"), T.Moved[0] < 20.0 && T.Moved[1] > T.Moved[0] && T.Moved[1] < 0.2 * T.Moved[2] && T.Moved[2] > 0.6 * Expect,
				FString::Printf(TEXT("patch moved: perfect drive %.0f cm, rusty drive (0.95) %.0f cm, fixed glass %.0f cm (D x angle = %.0f cm; real sun: 2 degrees = 8 minutes)"),
					T.Moved[0], T.Moved[1], T.Moved[2], Expect));
			// Next: a peak to the south between the ridge and the sun, well above the beam.
			T.Temp = T.Block(FVector(0.0, 250000.0, 100000.0), FVector(40000.0, 5000.0, 30000.0), false);
			T.Collector->RefreshSunlit();
		});

		// ---------------------------------------------------------------- 6 shadow
		Steps.Add([&T]()
		{
			T.Solve();
			T.Numbers[3] = T.Credit(T.RecA);
			T.Numbers[4] = T.Collector->GetSunlit();
			T.Lines.Add(TEXT("  aim title in shadow: ") + T.Collector->GetAimTitle().ToString());
			T.Remove(T.Temp);
			T.Collector->RefreshSunlit();
		});
		Steps.Add([&T]()
		{
			T.Solve();
			const FString& Title = T.Lines.Last();
			T.Check(TEXT("6 the ridge in shadow sends nothing and says so"), T.Numbers[3] < 0.001f && T.Numbers[4] == 0.f && Title.Contains(TEXT("shadow")),
				FString::Printf(TEXT("credit %.4f, sunlit %.2f; sun back: %.3f"), T.Numbers[3], T.Numbers[4], T.Credit(T.RecA)));
		});

		// ---------------------------------------------------------------- 8 cost
		Steps.Add([&T]()
		{
			const double Start = FPlatformTime::Seconds();
			for (int32 Index = 0; Index < 20; ++Index)
			{
				T.Solve();
			}
			const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0 / 20.0;
			T.Check(TEXT("8 one valley solve is cheap"), Ms < 6.0, FString::Printf(TEXT("%.2f ms per solve (%d segments, the map's own light included)"), Ms, T.Optics->GetLastSegments().Num()));
		});
	}

	void Start(UWorld* World)
	{
		UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(World);
		if (!World || !Optics)
		{
			UE_LOG(LogDNI, Warning, TEXT("dni.Optics.ValleyTest: no game world"));
			return;
		}
		TSharedRef<FValleyTest> Test = MakeShared<FValleyTest>();
		Test->World = World;
		Test->WorldPtr = World;
		Test->Optics = Optics;
		Test->Build();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Test](float) { return Test->Tick(); }));
		UE_LOG(LogDNI, Display, TEXT("dni.Optics.ValleyTest: %d steps, a few frames apart"), Test->Steps.Num());
	}

	FAutoConsoleCommandWithWorldAndArgs ValleyTest(TEXT("dni.Optics.ValleyTest"),
		TEXT("Valley-scale optics checks on a stand-in valley built far away; writes Saved/optics_valley_selftest.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { Start(World); }));
}
