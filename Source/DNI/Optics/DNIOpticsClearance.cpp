// OPTICS (siblings brief, milestone 1 "the blocker"): dni.Optics.Clearance [TX TY TZ]
// On the map that is loaded (the proof map is /Game/Maps/Valley), checks the REAL rays of the ridge collector nearest the target:
//   1. incoming: is each of 20 points on the glass in direct sun (the solver's sun, physics on the LightBeam channel + heightfield)?
//   2. outgoing: does a ray from each of those 20 glass points reach the target, or what does it hit first and how far short?
//   3. the terrain profile under the beam (centre and the glass's lowest edge): lowest clearance and where;
//   4. candidates: the same profile from spots stepped forward from the collector towards the target, on masts of several heights,
//      so TERRAIN gets the exact spot and height that clears (beams still hit terrain: nothing here turns any collision off).
//   5. the sun path: which part of the arc the glass is in sun for.
// Default target: FARM's Beds marker. Writes Saved/optics_clearance.txt (first line = the map; anything but Valley says TEST MAP).
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Core/DNITypes.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Optics/DNIRidgeCollector.h"
#include "Optics/DNIValleyHeightfield.h"
#include "Story/DNIValley.h"

namespace DNIOpticsClearance
{
	struct FCtx
	{
		UWorld* World = nullptr;
		const UDNIOpticsSubsystem* Optics = nullptr;
		FCollisionQueryParams Params;
		TArray<FString> Lines;

		void Say(const FString& Line)
		{
			Lines.Add(Line);
			UE_LOG(LogTemp, Display, TEXT("Clearance %s"), *Line);
		}

		/** Highest blocking surface under (X, Y) between Top and Bottom, or NaN. Houses and trees count: they block light too. */
		double GroundAt(double X, double Y, double Top, double Bottom) const
		{
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, FVector(X, Y, Top), FVector(X, Y, Bottom), DNI_LightBeam, Params))
			{
				return Hit.ImpactPoint.Z;
			}
			return TNumericLimits<double>::Lowest();
		}

		/** Lowest (line - ground) over the line From -> To, skipping SkipEnds cm at both ends; where it is (distance from From). */
		double Profile(const FVector& From, const FVector& To, double SkipEnds, double& AtDistance, double Step = 500.0) const
		{
			const double Length = FVector::Dist(From, To);
			double Lowest = TNumericLimits<double>::Max();
			AtDistance = 0.0;
			for (double D = SkipEnds; D <= Length - SkipEnds; D += Step)
			{
				const FVector P = FMath::Lerp(From, To, D / Length);
				const double G = GroundAt(P.X, P.Y, P.Z + 20000.0, P.Z - 50000.0);
				if (G == TNumericLimits<double>::Lowest())
				{
					continue;
				}
				if (P.Z - G < Lowest)
				{
					Lowest = P.Z - G;
					AtDistance = D;
				}
			}
			return Lowest;
		}

		bool SunBlocked(const FVector& From, const FVector& Sun) const
		{
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, From, From - Sun * 3000000.0, DNI_LightBeam, Params))
			{
				return true;
			}
			const FDNIValleyHeightfield& Field = Optics->GetHeightfield();
			double At = 0.0;
			return Field.IsValid() && Field.FirstBlock(From, -Sun, Optics->HeightfieldSkip, 3000000.0, Optics->HeightfieldMargin, At);
		}
	};

	FVector SunAt(double BearingDeg, double ElevationDeg)
	{
		const double B = FMath::DegreesToRadians(BearingDeg), E = FMath::DegreesToRadians(ElevationDeg);
		return -FVector(FMath::Sin(B) * FMath::Cos(E), -FMath::Cos(B) * FMath::Cos(E), FMath::Sin(E));
	}

	void Run(const TArray<FString>& Args, UWorld* World)
	{
		const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(World);
		if (!World || !Optics)
		{
			return;
		}
		FCtx C;
		C.World = World;
		C.Optics = Optics;
		C.Params = FCollisionQueryParams(SCENE_QUERY_STAT(DNIClearance), true);
		const FString Map = World->GetOutermost()->GetName();
		C.Say(FString::Printf(TEXT("MAP %s%s"), *Map, Map.EndsWith(TEXT("/Valley")) ? TEXT("") : TEXT("   TEST MAP: DOES NOT COUNT")));

		FVector Target = FVector::ZeroVector;
		if (Args.Num() >= 3)
		{
			Target = FVector(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]), FCString::Atod(*Args[2]));
		}
		else if (const UDNIValleyFarm* Valley = UDNIValleyFarm::Get(World))
		{
			Target = Valley->GetSpot(DNIValley::Beds).GetLocation();
		}
		if (Target.IsNearlyZero())
		{
			for (TActorIterator<ADNIValleyMarker> It(World); It; ++It)
			{
				if (It->GetName().Contains(TEXT("Beds")))
				{
					Target = It->GetActorLocation();
				}
			}
		}
		// Onto the real ground (or the bed top) under the target.
		const double TargetGround = C.GroundAt(Target.X, Target.Y, Target.Z + 1000.0, Target.Z - 3000.0);
		if (TargetGround != TNumericLimits<double>::Lowest())
		{
			Target.Z = TargetGround + 20.0;
		}
		ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World, Target);
		if (!Collector)
		{
			C.Say(TEXT("FAIL no ridge collector in this map"));
			FFileHelper::SaveStringToFile(FString::Join(C.Lines, TEXT("\n")) + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("optics_clearance.txt")));
			return;
		}
		C.Params.AddIgnoredActor(Collector);
		const FVector Sun = Optics->GetSunDirection();
		const FVector ToSun = -Sun;
		const double SunEl = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToSun.Z, -1.0, 1.0)));
		const double SunBearing = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(ToSun.X, -ToSun.Y)) + 360.0, 360.0);
		const FVector Pivot = Collector->GetPivotLocation();
		const FVector Out = (Target - Pivot).GetSafeNormal();
		const FVector Normal = (Out - Sun).GetSafeNormal();
		const FRotator Pose = Normal.Rotation();
		const FVector Right = FRotationMatrix(Pose).GetUnitAxis(EAxis::Y);
		const FVector Up = FRotationMatrix(Pose).GetUnitAxis(EAxis::Z);
		const double Distance = FVector::Dist(Pivot, Target);
		const double Drop = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Out.Z, -1.0, 1.0)));
		const double Base = C.GroundAt(Collector->GetActorLocation().X, Collector->GetActorLocation().Y, Pivot.Z + 2000.0, Pivot.Z - 5000.0);
		C.Say(FString::Printf(TEXT("collector %s at (%.1f, %.1f) m, ground Z %.2f m, glass centre Z %.2f m (mast %.1f m), glass %.0f x %.0f m"),
			*Collector->GetName(), Collector->GetActorLocation().X / 100.0, Collector->GetActorLocation().Y / 100.0, Base / 100.0, Pivot.Z / 100.0,
			Collector->PivotHeight / 100.0, Collector->GlassHalfSize.X / 50.0, Collector->GlassHalfSize.Y / 50.0));
		C.Say(FString::Printf(TEXT("target (%.1f, %.1f, %.2f) m: %.0f m away, beam drops %.1f deg"), Target.X / 100.0, Target.Y / 100.0, Target.Z / 100.0, Distance / 100.0, Drop));
		C.Say(FString::Printf(TEXT("sun: bearing %.1f, elevation %.1f deg (travel %s); glass tilt %.1f deg from vertical; sun on the glass at %.1f deg incidence"),
			SunBearing, SunEl, *Sun.ToCompactString(), FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FMath::Abs(Normal.Z), 0.0, 1.0))),
			FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(-(Sun | Normal), -1.0, 1.0)))));

		// 1 + 2: 20 points on the glass.
		int32 Lit = 0, Reach = 0, Total = 0;
		TMap<FString, int32> Blockers;
		double WorstShort = 0.0;
		for (int32 iu = 0; iu < 5; ++iu)
		{
			for (int32 iv = 0; iv < 4; ++iv)
			{
				const double U = -0.9 + 1.8 * iu / 4.0, V = -0.9 + 1.8 * iv / 3.0;
				const FVector G = Pivot + Right * (U * Collector->GlassHalfSize.X) + Up * (V * Collector->GlassHalfSize.Y) + Normal * 5.0;
				++Total;
				Lit += C.SunBlocked(G, Sun) ? 0 : 1;
				FHitResult Hit;
				const FVector Dir = (Target - G).GetSafeNormal();
				const FVector End = Target - Dir * 100.0;
				if (World->LineTraceSingleByChannel(Hit, G, End, DNI_LightBeam, C.Params))
				{
					const FString Name = Hit.GetActor() ? Hit.GetActor()->GetName() : FString(TEXT("?"));
					Blockers.FindOrAdd(FString::Printf(TEXT("%s (%.0f m from the glass, %.0f m short)"), *Name, Hit.Distance / 100.0, (FVector::Dist(G, End) - Hit.Distance) / 100.0))++;
					WorstShort = FMath::Max(WorstShort, FVector::Dist(G, End) - Hit.Distance);
				}
				else
				{
					++Reach;
				}
			}
		}
		C.Say(FString::Printf(TEXT("%s incoming: %d / %d glass points in direct sun"), Lit == Total ? TEXT("PASS") : Lit > 0 ? TEXT("PART") : TEXT("FAIL"), Lit, Total));
		C.Say(FString::Printf(TEXT("%s outgoing: %d / %d glass points see the target"), Reach == Total ? TEXT("PASS") : Reach > 0 ? TEXT("PART") : TEXT("FAIL"), Reach, Total));
		for (const TPair<FString, int32>& B : Blockers)
		{
			C.Say(FString::Printf(TEXT("     %d blocked by %s"), B.Value, *B.Key));
		}
		// 3: the terrain profile.
		double At = 0.0;
		const double Centre = C.Profile(Pivot, Target, 300.0, At);
		C.Say(FString::Printf(TEXT("profile, glass centre -> target: lowest clearance %.2f m, %.0f m out from the glass"), Centre / 100.0, At / 100.0));
		const FVector LowEdge = Pivot - Up * Collector->GlassHalfSize.Y * FMath::Sign(Up.Z);
		const double Edge = C.Profile(LowEdge, Target, 300.0, At);
		C.Say(FString::Printf(TEXT("profile, glass lowest edge (Z %.2f m) -> target: lowest clearance %.2f m, %.0f m out"), LowEdge.Z / 100.0, Edge / 100.0, At / 100.0));

		// 4: candidates.
		const FVector Ahead = FVector(Target.X - Pivot.X, Target.Y - Pivot.Y, 0.0).GetSafeNormal();
		const double Masts[] = { 380.0, 600.0, 800.0, 1000.0, 1200.0, 1500.0, 2000.0 };
		C.Say(TEXT("candidates (step = metres forward of the collector towards the target, along the ground; clearance = the glass's lowest edge):"));
		FString Best;
		for (int32 Step = 0; Step <= 12; Step += 2)
		{
			const FVector Spot = Collector->GetActorLocation() + Ahead * (Step * 100.0);
			const double Ground = C.GroundAt(Spot.X, Spot.Y, Pivot.Z + 3000.0, Pivot.Z - 10000.0);
			if (Ground == TNumericLimits<double>::Lowest())
			{
				continue;
			}
			FString Row = FString::Printf(TEXT("  +%2d m (%.1f, %.1f) ground %.2f m:"), Step, Spot.X / 100.0, Spot.Y / 100.0, Ground / 100.0);
			for (const double Mast : Masts)
			{
				const FVector P(Spot.X, Spot.Y, Ground + Mast);
				const FVector O = (Target - P).GetSafeNormal();
				const FVector N = (O - Sun).GetSafeNormal();
				const FVector UpN = FRotationMatrix(N.Rotation()).GetUnitAxis(EAxis::Z);
				const FVector Low = P - UpN * Collector->GlassHalfSize.Y * FMath::Sign(UpN.Z);
				double Where = 0.0;
				const double Clear = C.Profile(Low, Target, 300.0, Where, 1000.0);
				const bool bSun = !C.SunBlocked(P + N * 5.0, Sun);
				Row += FString::Printf(TEXT("  %4.1fm=%+.1f%s"), Mast / 100.0, Clear / 100.0, bSun ? TEXT("") : TEXT("(shade)"));
				if (Best.IsEmpty() && bSun && Clear >= 200.0)
				{
					Best = FString::Printf(TEXT("RECOMMEND: actor at (%.1f, %.1f) m, ground %.2f m, PivotHeight %.0f cm: lowest glass edge clears everything under the beam by %.1f m, glass in sun"),
						Spot.X / 100.0, Spot.Y / 100.0, Ground / 100.0, Mast, Clear / 100.0);
				}
			}
			C.Say(Row);
		}
		C.Say(Best.IsEmpty() ? FString(TEXT("RECOMMEND: none of the candidates clears by 2 m")) : Best);

		// 5: the sun path. Which bearings keep the glass lit (the arc's own elevation at each bearing).
		FString Arc = TEXT("sun arc (bearing:elevation lit?):");
		for (double B = 140.0; B <= 220.0; B += 10.0)
		{
			const double E = Optics->GetArcElevation(B);
			const FVector S = SunAt(B, E);
			const FVector N = (Out - S).GetSafeNormal();
			Arc += FString::Printf(TEXT(" %.0f:%.1f%s"), B, E, (E > 0.0 && !C.SunBlocked(Pivot + N * 5.0, S)) ? TEXT("+") : TEXT("-"));
		}
		C.Say(Arc);
		FFileHelper::SaveStringToFile(FString::Join(C.Lines, TEXT("\n")) + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("optics_clearance.txt")));
	}

	FAutoConsoleCommandWithWorldAndArgs Command(TEXT("dni.Optics.Clearance"),
		TEXT("dni.Optics.Clearance [TX TY TZ]: the ridge collector's real incoming/outgoing rays, terrain clearance and mast candidates (Saved/optics_clearance.txt)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
