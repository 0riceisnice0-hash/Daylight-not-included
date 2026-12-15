#pragma once

#include "CoreMinimal.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "GameFramework/Actor.h"
#include "DNICropPlant.generated.h"

class APawn;
class UBoxComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * One planting spot and, once seeded, the tomato plant on it. Growth only rises while light lands on the receptor box,
 * which is fitted to the visible plant, and the soil is wet. Spawned at soil level by ADNICropBed, which also saves it.
 */
UCLASS()
class ADNICropPlant : public AActor, public IDNILightReceiver, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNICropPlant();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// IDNILightReceiver
	virtual void ReceiveLight(const FDNIReceivedLight& Light) override;

	// IDNIInteractable
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	/** What it is short of, or has ready: the three things the markers say. */
	bool NeedsWater() const;
	bool NeedsLight() const;
	bool HasRipeFruit() const { return GetRipeFruitCount() > 0; }

	/** Uses one seed from the player's bag. */
	bool PlantSeed(APawn* Player);
	/** Amount is a share of a fully soaked spot. */
	void AddWater(float Amount);
	/** For ADNICropBed. */
	void SaveSpot(FArchive& Ar);
	/** Anything planted anywhere, ripe or not: plants fruit again and again, so one is enough to keep a farm alive. */
	static bool AnyPlanted(const UWorld* World);

	// Read-only state
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsPlanted() const { return bPlanted; }
	/** 0 bone dry .. 1 soaked. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetMoisture() const { return Moisture; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsWet() const { return Moisture > DryBelow; }
	/** Light and water are both here, and there is something left to grow. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsGrowing() const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetRipeFruitCount() const;
	/** The ripe fruit closest to where this player looks, or INDEX_NONE. */
	int32 FindFruitFor(const APawn* Player) const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetPlantIndex() const { return PlantIndex; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetGrowth() const { return Growth; }
	/** Luminance received in the latest solve; 1 = the full undimmed sun beam. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetReceivedIntensity() const { return ReceivedIntensity; }
	/** 0..1 multiplier on growth speed for the light currently received. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetGrowthRate() const { return GrowthRateForIntensity(ReceivedIntensity); }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsBeingFed() const { return GetGrowthRate() > 0.f; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsRipe() const { return Growth >= 1.f; }
	/** True once at least one fruit has been taken from this plant. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsPicked() const { return PickedCount > 0; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetPickedCount() const { return PickedCount; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetFruitCount() const { return Fruits.Num(); }
	/** Centre of a fruit as drawn right now. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") FVector GetFruitLocation(int32 FruitIndex) const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool CanPickFruit(int32 FruitIndex) const;
	/** World bounds of the light receptor. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") FBox GetReceptorBounds() const;

	/** Takes one ripe fruit off the plant and sends it to the picker. */
	bool PickFruit(int32 FruitIndex, APawn* Picker);

	float GrowthRateForIntensity(float Intensity) const;

	/** INDEX_NONE works it out from the position along the bed. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") int32 PlantIndex = INDEX_NONE;

	/** Seed to ripe in full light and wet soil. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToRipen = 15.f;
	/** A picked fruit to the next ripe one in its place. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToRegrow = 15.f;
	/** Soaked to bone dry. Long enough to light three plants one after another, slowly, on one watering. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToDry = 360.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float DryBelow = 0.08f;
	/** Less than this is a stray ray. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float MinIntensity = 0.012f;
	/** At and above this the plant grows at full speed. The hand mirror gives a centred seedling two to three times as much, so a patch 30 cm off still does it. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float FullIntensity = 0.07f;

	/** SM_Tomato_S0..S3. Empty entries fall back to greybox shapes. */
	UPROPERTY(EditAnywhere, Category = "DNI|Art") TArray<TObjectPtr<UStaticMesh>> StageMeshes;
	UPROPERTY(EditAnywhere, Category = "DNI|Art") TObjectPtr<UStaticMesh> FruitMesh;
	/** Stem tips on the full-grown plant, plant-local cm. */
	UPROPERTY(EditAnywhere, Category = "DNI|Art") TArray<FVector> FruitPoints;

	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> LightOnSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> StageUpSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> RipeSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PickSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PlantSound;

private:
	struct FFruit
	{
		/** 0 not there yet .. 1 ripe. Follows Growth the first time, then counts up by itself after each picking. */
		float Phase = 0.f;
		bool bRegrowing = false;
		/** Seconds since picking while it flies to the picker, or negative. */
		float FlightTime = -1.f;
		FVector FlightStart = FVector::ZeroVector;
		FVector FlightScale = FVector::OneVector;
		TWeakObjectPtr<APawn> Picker;
	};

	void ApplyArt();
	void UpdateGrowth(float DeltaSeconds);
	void UpdateMotion(float DeltaSeconds);
	void UpdatePlantVisual();
	void UpdateFruit(float DeltaSeconds);
	void UpdateReceptor();
	void UpdateSoil();
	void UpdateMarkers(float DeltaSeconds);
	void RefreshAll();
	float HeightAtGrowth(float G) const;
	void Kick(float Strength) { PopVelocity += Strength; }
	void PlayAt(USoundBase* Sound, const FVector& Where) const;

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> SoilRoot;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> Receptor;
	/** Carries everything visible; sway, droop and squash are applied here. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Stages;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> FruitMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FruitMaterials;

	/** What the player looks at: the whole spot, front to back, as tall as the plant. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> LookTarget;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SeedHole;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDecalComponent> WetPatch;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> DropMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SunMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> RipeMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> GrowMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Sparkles;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WetMaterial;

	UPROPERTY() TObjectPtr<UStaticMesh> GreyboxPlant;
	UPROPERTY() TObjectPtr<UStaticMesh> GreyboxFruit;

	TArray<FFruit> Fruits;
	bool bPlanted = false;
	float Moisture = 0.f;
	float Growth = 0.f;
	float ReceivedIntensity = 0.f;
	int32 PickedCount = 0;
	int32 LastStage = 0;

	/** Natural height and half-width of each stage mesh, before any scaling. */
	float StageHeight[4] = {};
	float StageHalfWidth[4] = {};
	/** Shape the plant is drawn at right now. */
	float CurrentHeight = 0.f;
	float CurrentHalfWidth = 0.f;
	FVector FullPlantScale = FVector::OneVector;

	float Vigour = 0.f;        // 0 still .. 1 swaying and breathing: light and water
	float Firmness = 0.f;      // 0 drooping from thirst .. 1 upright
	FVector2D Lean = FVector2D::ZeroVector;      // world XY, degrees: towards the light it has been getting
	FVector2D LightFrom = FVector2D::ZeroVector; // world XY: where the light comes from right now
	float Wake = 0.f;          // 0 leaves folded in the dark .. 1 open to the light
	float WakeRest = 0.f;      // seconds until light may startle it again
	/** Water, sun, ripe, growing: how far each marker is shown, and the seconds left of its goodbye when the need is met. */
	float MarkerShown[4] = {};
	float MarkerCheer[4] = {};
	float SwayClock = 0.f;
	float Pop = 0.f;           // squash and stretch spring
	float PopVelocity = 0.f;
	bool bWasFed = false;
};
