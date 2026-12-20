// The ridge collector: a big sun-tracking mirror (heliostat) on the sunny ridge that throws daylight down into the shaded town.
// You aim the PATCH, not the angle: point at where the light should land (from the yard control post, or standing next to it) and the
// motor slews the glass until the patch is there. The glass is very slightly concave so the patch at the target is about hand-mirror
// size, not ten metres wide. Rules and numbers: docs/OPTICS.md ("Valley").
//
// It is a light SOURCE to the solver (like ADNISunSource): it emits the reflected sunlight from its own glass, so the beam, the patch and
// the credit all come from the same rays. If the ridge is in shadow (terrain between the glass and the sun), it emits nothing.
#pragma once

#include "Core/DNIGame.h"
#include "Optics/DNIAimable.h"
#include "Optics/DNISunSource.h"
#include "DNIRidgeCollector.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UWorldPartitionStreamingSourceComponent;

UCLASS()
class DNI_API ADNIRidgeCollector : public ADNISunSource, public IDNIAimable, public IDNIInteractable, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNIRidgeCollector();

	// ---------------------------------------------------------------- source
	virtual void EmitRays(TArray<FDNILightRay>& Out) const override;
	virtual FVector GetLightDirection() const override { return GetBeamDirection(0); }
	virtual bool IsLongRange() const override { return true; }
	virtual float GetFreeLength() const override { return 0.f; }

	// ---------------------------------------------------------------- steering
	/** Send the patch to Point. bInstant skips the motor (tests, loading). Re-aiming also cancels the tracking drift so far. */
	void SetTarget(const FVector& Point, bool bInstant = false);
	/** Where the motor is heading, and where the glass is aimed right now. */
	FVector GetGoal() const { return Goal; }
	FVector GetCurrentTarget() const { return Current; }
	/** True while the motor is still turning towards the goal. */
	bool IsSlewing() const { return bSlewing; }
	/** Share of the glass the sun reaches in the last solve (0 = the ridge is in shadow). */
	float GetSunlit() const { return Sunlit; }
	/** Check the sun again on the next solve (it is cached for 0.25 s). */
	void RefreshSunlit() { SunlitTime = -1.0; }
	/** Centre of the glass. */
	FVector GetPivotLocation() const;
	/** The way the glass faces now. */
	FVector GetGlassNormal() const { return Normal; }

	// IDNIAimable
	virtual bool AimsAtPoint() const override { return true; }
	virtual void AimAtPoint(int32 Head, const FVector& Point) override { SetTarget(Point); }
	virtual FVector GetAimPoint(int32 Head) const override { return Goal; }
	virtual FText GetAimTitle() const override;
	virtual FVector GetHeadLocation(int32 Head) const override { return GetPivotLocation(); }
	virtual FVector GetBeamDirection(int32 Head) const override;
	/** Along Direction, landing on whatever is there (6 km at most). */
	virtual void AimBeam(int32 Head, const FVector& Direction) override;
	virtual float GetViewClearance() const override { return 260.f; }

	// IDNIInteractable: E = aim it from where you stand.
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	// IDNISaveable: placed in the map, saved by name; the goal and the sun it was aimed under.
	virtual FName GetSaveId() const override;
	virtual void SaveState(FArchive& Ar) override;

	virtual void Tick(float DeltaSeconds) override;

	/** Glass half size (width, height), cm. */
	UPROPERTY(EditAnywhere, Category = "Collector") FVector2D GlassHalfSize = FVector2D(200.0, 150.0);
	/** Glass centre above the actor's origin (the foot on the rock), cm. */
	UPROPERTY(EditAnywhere, Category = "Collector") float PivotHeight = 380.f;
	/** The patch at the target, across the beam: a hot core of this radius (cm; 35 = about the hand mirror) holding CoreShare of the
	 * light, inside a soft halo out to HaloRadius, so it reads from the yard as a patch of daylight, not a coin. */
	// Siblings brief ("the lit patch matches which plants get credit"): ONE even disc, no dim halo. 40 cm across the beam = about one 1 m
	// bed cell on the ground (the beam comes down at ~32 deg, so it stretches ~1.9x along its own direction). Every plant the drawn
	// patch covers gets light well over the tomato's 0.03; a plant outside it gets none. Bigger and even also means no hot glare coin.
	UPROPERTY(EditAnywhere, Category = "Collector", meta = (ClampMin = 5)) float SpotRadius = 40.f;
	UPROPERTY(EditAnywhere, Category = "Collector", meta = (ClampMin = 5)) float HaloRadius = 40.f;
	UPROPERTY(EditAnywhere, Category = "Collector", meta = (ClampMin = 0.05, ClampMax = 1)) float CoreShare = 1.f;
	/** Share of the sunlight on the glass that leaves it (rusty, dusty glass). */
	UPROPERTY(EditAnywhere, Category = "Collector", meta = (ClampMin = 0, ClampMax = 1)) float Reflectivity = 0.9f;
	/**
	 * How well a clock drive follows the sun: 1 = the patch stays put all day, 0 = a fixed mirror that holds its physical angle while
	 * the sun moves on (the patch walks ~12 cm a minute at the yard: UDNIOpticsSubsystem::SunDegPerMinute). The starter has NO drive
	 * (siblings brief: tracking is a later purchase; FARM calls SetTracking when it is bought).
	 */
	UPROPERTY(EditAnywhere, Category = "Collector", meta = (ClampMin = 0, ClampMax = 1)) float Tracking = 0.f;
	/** Buy/upgrade a drive. Re-bases on the current pose, so the patch does not jump. */
	void SetTracking(float NewTracking);
	/** Motor: degrees per second at most, and how fast it closes the gap (per second) as it gets near. */
	UPROPERTY(EditAnywhere, Category = "Collector") float SlewMaxDegPerSec = 4.f;
	UPROPERTY(EditAnywhere, Category = "Collector") float SlewGain = 3.f;
	/** Where it points when the game starts (world). Zero = 300 m ahead of the actor and down the slope. TERRAIN: put it where the
	 * player sees the patch from the yard. */
	UPROPERTY(EditAnywhere, Category = "Collector") FVector InitialTarget = FVector::ZeroVector;

	/** All collectors in the world. */
	static ADNIRidgeCollector* FindNearest(const UWorld* World, const FVector& Near);

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void ApplyPose();
	void UpdateSunlit() const;
	FVector EffectiveSun() const;

	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> Post;
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<USceneComponent> YawPivot;
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<USceneComponent> PitchPivot;
	/** Turntable and elevation gearbox: turns with yaw, not pitch. */
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> Yoke;
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> GlassMesh;
	/** What the player looks at to press E, and walks into. Light ignores it. */
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UBoxComponent> Body;
	/** Keeps the ridge cells loaded around it in a World Partition map. */
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UWorldPartitionStreamingSourceComponent> Streaming;

	FVector Goal = FVector::ZeroVector;
	FVector Current = FVector::ZeroVector;
	/** Sun direction when the goal was set; the clock drive slowly loses it (Tracking). */
	FVector SunAtAim = FVector::ZeroVector;
	FVector Normal = FVector::ForwardVector;
	bool bHasGoal = false;
	bool bSlewing = false;
	mutable float Sunlit = 1.f;
	mutable double SunlitTime = -1.0;
	mutable FVector SunlitFor = FVector::ZeroVector;
};

/** The control box in the yard, wired to a ridge collector. E = aim the collector from here. */
UCLASS()
class DNI_API ADNICollectorControl : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNICollectorControl();

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	/** The collector it steers. Empty = the nearest one. */
	UPROPERTY(EditAnywhere, Category = "Collector") TObjectPtr<ADNIRidgeCollector> Collector;

	ADNIRidgeCollector* GetCollector() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> Post;
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> Box;
	UPROPERTY(VisibleAnywhere, Category = "Collector") TObjectPtr<UStaticMeshComponent> Wheel;
};
