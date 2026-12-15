// Solves where light goes. Everything visible and everything gameplay reads comes from this one solve.
#pragma once

#include "Core/DNITypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "DNIOpticsSubsystem.generated.h"

class ADNISunSource;
class ADNIBeamVisuals;
class UPrimitiveComponent;

/** One sample ray between two surfaces. A beam is many of these side by side: sum Power, do not average it. */
USTRUCT(BlueprintType)
struct FDNIBeamSegment
{
	GENERATED_BODY()

	UPROPERTY() FVector Start = FVector::ZeroVector;
	UPROPERTY() FVector End = FVector::ZeroVector;

	/** Power carried by this ray along the segment (before anything at End reflects or absorbs it). */
	UPROPERTY() FLinearColor Power = FLinearColor::Black;

	/** Radius of the whole bundle (not of this ray) at each end, cm. */
	UPROPERTY() float StartRadius = 0.f;
	UPROPERTY() float EndRadius = 0.f;

	/** 0 = straight from the sun, 1 = after one mirror. */
	UPROPERTY() int32 Bounce = 0;

	UPROPERTY() FVector HitNormal = FVector::ZeroVector;
	UPROPERTY() TWeakObjectPtr<AActor> HitActor;
	UPROPERTY() TWeakObjectPtr<UPrimitiveComponent> HitComponent;

	/** Sun source or optic this ray left from. */
	UPROPERTY() TWeakObjectPtr<AActor> Emitter;

	/** False when the ray ran out of range without touching anything. */
	UPROPERTY() bool bHit = false;

	/** True when an optic at End sent at least some of this ray onwards. */
	UPROPERTY() bool bContinues = false;
};

UCLASS(Config = Game)
class UDNIOpticsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Object must implement IDNILightReceiver. It hears from every solve from now on, lit or not. */
	void RegisterReceiver(UObject* Receiver);
	void UnregisterReceiver(UObject* Receiver);

	void RegisterSource(ADNISunSource* Source);
	void UnregisterSource(ADNISunSource* Source);

	/** Every ray segment of the last solve. Valid until the next solve. */
	TConstArrayView<FDNIBeamSegment> GetLastSegments() const { return Segments; }

	/** What a receiver got in the last solve; zero if unlit or unknown. */
	FDNIReceivedLight GetReceivedLight(const UObject* Receiver) const;

	/**
	 * Direction and total power of the light landing on an actor (one component of it, if given) in the last solve.
	 * When several beams land there, the direction is the strongest beam's. False when dark.
	 */
	bool GetIncoming(const AActor* Actor, const UPrimitiveComponent* Component, FVector& OutDirection, float& OutPower) const;

	/** Direction the sun's shaft travels, whether or not it reaches anything. */
	FVector GetSunDirection() const;

	/** Solve immediately, call every receiver, refresh the visible beam. */
	void SolveNow();

	/** Solve at the end of this frame. Cheap to call many times; optics call it when they move. */
	void RequestSolve() { bSolveRequested = true; }

	/** Says which optic a player is pointing right now. For looks only: the beam leaving it is drawn clearer. */
	void SetAiming(AActor* Emitter, bool bAiming);
	/** Null when nobody is aiming. */
	const AActor* GetAimedEmitter() const { return Aimed.Get(); }

	/** Increases by one per solve. */
	int32 GetSolveCount() const { return SolveCount; }

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Optics a ray may pass through before it is dropped. */
	UPROPERTY(Config) int32 MaxBounces = 6;

	/** Hard cap on segments per solve, whatever the optics do. */
	UPROPERTY(Config) int32 MaxSegments = 4096;

	/** Rays below this fraction of the full sun beam are dropped. One sun ray starts at about 0.008. */
	UPROPERTY(Config) float MinRayPower = 0.00002f;

	UPROPERTY(Config) float MaxRayLength = 13000.f;

	/** Solves per second when nothing has asked for one, so moved crates and doors are noticed. */
	UPROPERTY(Config) float IdleSolveRate = 12.f;

private:
	void Trace();
	void Dispatch();

	TArray<TWeakObjectPtr<ADNISunSource>> Sources;
	TArray<TWeakObjectPtr<UObject>> Receivers;
	TMap<FObjectKey, FDNIReceivedLight> Received;
	TArray<FDNIBeamSegment> Segments;
	TArray<FDNILightRay> Pending;
	TArray<FDNILightRay> Emitted;

	UPROPERTY(Transient) TObjectPtr<ADNIBeamVisuals> Visuals;

	TWeakObjectPtr<AActor> Aimed;
	float TimeSinceSolve = 0.f;
	int32 SolveCount = 0;
	bool bSolveRequested = true;
	bool bSolving = false;
};
