#include "Optics/DNIOpticsSubsystem.h"

#include "CollisionQueryParams.h"
#include "Core/DNILayout2.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Optics/DNIBeamVisuals.h"
#include "Optics/DNISunSource.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

static TAutoConsoleVariable<int32> CVarBeamDebug(
	TEXT("dni.Beam.Debug"), 0, TEXT("1 = draw every solver ray."), ECVF_Cheat);

namespace
{
	template <typename InterfaceType>
	UObject* FindInterface(const FHitResult& Hit)
	{
		if (UPrimitiveComponent* Component = Hit.GetComponent(); Cast<InterfaceType>(Component))
		{
			return Component;
		}
		AActor* Actor = Hit.GetActor();
		return Cast<InterfaceType>(Actor) ? Actor : nullptr;
	}
}

bool UDNIOpticsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDNIOpticsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIOpticsSubsystem, STATGROUP_Tickables);
}

void UDNIOpticsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// A placed ADNIBeamVisuals wins, so its look can be tuned in the level.
	for (TActorIterator<ADNIBeamVisuals> It(&InWorld); It; ++It)
	{
		Visuals = *It;
		break;
	}
	if (!Visuals)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Visuals = InWorld.SpawnActor<ADNIBeamVisuals>(Params);
	}
}

void UDNIOpticsSubsystem::Deinitialize()
{
	Sources.Reset();
	Receivers.Reset();
	Received.Reset();
	Segments.Reset();
	Visuals = nullptr;
	Super::Deinitialize();
}

void UDNIOpticsSubsystem::RegisterReceiver(UObject* Receiver)
{
	if (!Cast<IDNILightReceiver>(Receiver))
	{
		UE_LOG(LogDNI, Warning, TEXT("RegisterReceiver: %s does not implement IDNILightReceiver"), *GetNameSafe(Receiver));
		return;
	}
	Receivers.AddUnique(Receiver);
	RequestSolve();
}

void UDNIOpticsSubsystem::UnregisterReceiver(UObject* Receiver)
{
	Receivers.Remove(Receiver);
	Received.Remove(Receiver);
}

void UDNIOpticsSubsystem::RegisterSource(ADNISunSource* Source)
{
	if (Source)
	{
		Sources.AddUnique(Source);
		RequestSolve();
	}
}

void UDNIOpticsSubsystem::UnregisterSource(ADNISunSource* Source)
{
	Sources.Remove(Source);
	RequestSolve();
}

FDNIReceivedLight UDNIOpticsSubsystem::GetReceivedLight(const UObject* Receiver) const
{
	const FDNIReceivedLight* Found = Received.Find(Receiver);
	return Found ? *Found : FDNIReceivedLight();
}

bool UDNIOpticsSubsystem::GetIncoming(const AActor* Actor, const UPrimitiveComponent* Component, FVector& OutDirection, float& OutPower) const
{
	struct FBeam
	{
		const AActor* Emitter;
		FVector Sum;
		float Power;
	};
	TArray<FBeam, TInlineAllocator<8>> Beams;
	OutPower = 0.f;
	for (const FDNIBeamSegment& Segment : Segments)
	{
		if (!Segment.bHit || Segment.HitActor.Get() != Actor || (Component && Segment.HitComponent.Get() != Component))
		{
			continue;
		}
		const FVector Direction = (Segment.End - Segment.Start).GetSafeNormal();
		const float Power = Segment.Power.GetLuminance();
		const AActor* Emitter = Segment.Emitter.Get();
		FBeam* Beam = Beams.FindByPredicate([&](const FBeam& Known) { return Known.Emitter == Emitter && (Known.Sum | Direction) > 0.9 * Known.Power; });
		if (!Beam)
		{
			Beam = &Beams.Add_GetRef({ Emitter, FVector::ZeroVector, 0.f });
		}
		Beam->Sum += Direction * Power;
		Beam->Power += Power;
		OutPower += Power;
	}
	const FBeam* Best = nullptr;
	for (const FBeam& Beam : Beams)
	{
		Best = !Best || Beam.Power > Best->Power ? &Beam : Best;
	}
	if (!Best)
	{
		return false;
	}
	OutDirection = Best->Sum.GetSafeNormal();
	return !OutDirection.IsZero();
}

void UDNIOpticsSubsystem::SetAiming(AActor* Emitter, bool bAiming)
{
	if (bAiming && Aimed != Emitter)
	{
		Aimed = Emitter;
		RequestSolve();
	}
	else if (!bAiming && Aimed == Emitter)
	{
		Aimed.Reset();
		RequestSolve();
	}
}

FVector UDNIOpticsSubsystem::GetSunDirection() const
{
	for (const TWeakObjectPtr<ADNISunSource>& Source : Sources)
	{
		if (Source.IsValid())
		{
			return Source->GetLightDirection();
		}
	}
	return DNICavern::SunDirection();
}

void UDNIOpticsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	TimeSinceSolve += DeltaTime;
	if (bSolveRequested || TimeSinceSolve * IdleSolveRate >= 1.f)
	{
		SolveNow();
	}
	if (Visuals)
	{
		Visuals->Animate(DeltaTime);
	}
}

void UDNIOpticsSubsystem::SolveNow()
{
	// A receiver or optic reacting to this solve may ask for another; it runs next tick.
	if (bSolving)
	{
		bSolveRequested = true;
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_OpticsSolve);
	TGuardValue<bool> Guard(bSolving, true);
	bSolveRequested = false;
	TimeSinceSolve = 0.f;
	++SolveCount;

	Trace();
	if (Visuals)
	{
		Visuals->Refresh(Segments);
	}
	Dispatch();

#if ENABLE_DRAW_DEBUG
	if (CVarBeamDebug.GetValueOnGameThread() > 0)
	{
		for (const FDNIBeamSegment& Segment : Segments)
		{
			DrawDebugLine(GetWorld(), Segment.Start, Segment.End, Segment.Bounce ? FColor::Orange : FColor::Yellow, false, 1.1f / FMath::Max(IdleSolveRate, 1.f));
		}
	}
#endif
}

void UDNIOpticsSubsystem::Trace()
{
	Segments.Reset();
	Pending.Reset();
	Received.Reset();

	for (int32 Index = Sources.Num() - 1; Index >= 0; --Index)
	{
		if (const ADNISunSource* Source = Sources[Index].Get())
		{
			Source->EmitRays(Pending);
		}
		else
		{
			Sources.RemoveAt(Index);
		}
	}

	const UWorld* World = GetWorld();

	// Breadth first: if the cap is ever reached, the sun's own rays have all been handled.
	for (int32 Next = 0; Next < Pending.Num() && Segments.Num() < MaxSegments; ++Next)
	{
		const FDNILightRay Ray = Pending[Next];

		// Complex so the light stops on the rock you see, not on a hull around it.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNILightBeam), /*bTraceComplex*/ true);
		if (const AActor* Emitter = Ray.Emitter.Get())
		{
			Params.AddIgnoredActor(Emitter);
		}

		FHitResult Hit;
		const FVector Far = Ray.Origin + Ray.Direction * MaxRayLength;
		const bool bHit = World->LineTraceSingleByChannel(Hit, Ray.Origin, Far, DNI_LightBeam, Params);

		const int32 SegmentIndex = Segments.AddDefaulted();
		{
			FDNIBeamSegment& Segment = Segments[SegmentIndex];
			Segment.Start = Ray.Origin;
			Segment.End = bHit ? FVector(Hit.ImpactPoint) : Far;
			Segment.Power = Ray.Power;
			Segment.Bounce = Ray.Bounce;
			Segment.Emitter = Ray.Emitter;
			Segment.StartRadius = Ray.BundleRadius;
			Segment.EndRadius = FMath::Max(0.f, Ray.BundleRadius + Ray.Spread * static_cast<float>(FVector::Dist(Segment.Start, Segment.End)));
			Segment.bHit = bHit;
			if (bHit)
			{
				Segment.HitNormal = Hit.ImpactNormal;
				Segment.HitActor = Hit.GetActor();
				Segment.HitComponent = Hit.GetComponent();
			}
		}
		if (!bHit)
		{
			continue;
		}

		FLinearColor Absorbed = Ray.Power;
		if (UObject* Surface = FindInterface<IDNIOpticalSurface>(Hit))
		{
			Emitted.Reset();
			Cast<IDNIOpticalSurface>(Surface)->InteractWithLight(Ray, Hit, Emitted);

			FLinearColor Sent = FLinearColor::Black;
			for (const FDNILightRay& Out : Emitted)
			{
				Sent += Out.Power;
			}
			// An optic cannot create light, whatever it claims.
			const FLinearColor Scale(
				Sent.R > Ray.Power.R ? Ray.Power.R / Sent.R : 1.f,
				Sent.G > Ray.Power.G ? Ray.Power.G / Sent.G : 1.f,
				Sent.B > Ray.Power.B ? Ray.Power.B / Sent.B : 1.f);

			for (FDNILightRay& Out : Emitted)
			{
				Out.Power *= Scale;
				Out.Direction = Out.Direction.GetSafeNormal();
				Out.Bounce = Ray.Bounce + 1;
				Out.Emitter = Hit.GetActor();
				if (Out.Bounce <= MaxBounces && !Out.Direction.IsZero() && Out.Power.GetLuminance() >= MinRayPower)
				{
					Pending.Add(Out);
					Segments[SegmentIndex].bContinues = true;
				}
				Absorbed -= Out.Power;
			}
			Absorbed = FLinearColor(FMath::Max(0.f, Absorbed.R), FMath::Max(0.f, Absorbed.G), FMath::Max(0.f, Absorbed.B));
		}

		// Something that both redirects and uses light is credited with what it kept.
		if (UObject* Receiver = FindInterface<IDNILightReceiver>(Hit))
		{
			Receivers.AddUnique(Receiver);
			FDNIReceivedLight& Light = Received.FindOrAdd(Receiver);
			Light.Power += Absorbed;
			++Light.RayCount;
		}
	}
}

void UDNIOpticsSubsystem::Dispatch()
{
	// Copied because a receiver may unregister itself or others from inside the call.
	const TArray<TWeakObjectPtr<UObject>> Targets = Receivers;
	for (const TWeakObjectPtr<UObject>& Target : Targets)
	{
		UObject* Object = Target.Get();
		if (!Object || !Receivers.Contains(Target))
		{
			continue;
		}
		Cast<IDNILightReceiver>(Object)->ReceiveLight(GetReceivedLight(Object));
	}
	Receivers.RemoveAll([](const TWeakObjectPtr<UObject>& Entry) { return !Entry.IsValid(); });
}
