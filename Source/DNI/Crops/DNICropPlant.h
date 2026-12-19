#pragma once

#include "CoreMinimal.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Crops/DNICropDefs.h"
#include "GameFramework/Actor.h"
#include "DNICropPlant.generated.h"

class APawn;
class UBoxComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class ADNICropBed;

/**
 * The planting spot of one crop bed and, once seeded, the crop on it. Data-driven: FDNICropDef says which crop.
 * Growth needs light (from the solver) AND wet soil, rises smoothly, and the plant leans to its light.
 * Spawned at soil level by ADNICropBed, which also saves it and forwards F (pick up the bed) to itself.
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
	virtual FText GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void AltInteract(APawn* Player, UPrimitiveComponent* Part) override;

	// ---- needs (what the markers say)
	bool NeedsWater() const;
	bool NeedsLight() const;
	/** Dark crops only: too much light for it right now. */
	bool IsTooBright() const;
	bool HasRipeFruit() const { return GetRipeFruitCount() > 0; }

	// ---- planting
	/** Uses one seed from the player's bag: the one held, else the first kind found. */
	bool PlantSeed(APawn* Player);
	/** Plants a crop without any seed (saves, tests, console). */
	bool PlantCrop(FName CropId);
	bool CanDigUp() const { return bPlanted; }
	/** Removes the plant and gives the seed back to By. */
	void DigUp(APawn* By);
	/** Amount is a share of a fully soaked spot. */
	void AddWater(float Amount);
	/** For ADNICropBed. */
	void SaveSpot(FArchive& Ar);
	/** Anything planted anywhere, ripe or not: regrowing plants keep a farm alive. */
	static bool AnyPlanted(const UWorld* World);

	// ---- for machines: no hands
	/** Picks every ripe fruit; returns the produce item and how many, or None. Single-harvest crops are cleared. */
	FName Harvest(int32& OutCount, APawn* PickerOrNull);
	/** Where the fruit is, as drawn. */
	FVector GetFruitWorldLocation() const;

	// ---- read-only state
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsPlanted() const { return bPlanted; }
	const FDNICropDef* GetDef() const { return Def; }
	FName GetCropId() const { return Def ? Def->Id : NAME_None; }
	/** 0 bone dry .. 1 soaked. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetMoisture() const { return Moisture; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsWet() const { return Moisture > DryBelow; }
	/** Light and water are both here, and there is something left to grow. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsGrowing() const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetRipeFruitCount() const;
	int32 FindFruitFor(const APawn* Player) const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetPlantIndex() const { return 0; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetGrowth() const { return Growth; }
	/** Light that reached this plant in the latest solve; 1 = the whole source beam. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetReceivedIntensity() const { return ReceivedIntensity; }
	/** Light as the player reads it: 100% = enough for full growth speed (dark crops: 100% = where wilting starts). */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetLightPercent() const;
	/** 0..1: how much banked sun is left. A plant keeps growing for up to SunMemory seconds after the light moves off it. */
	float GetStoredSun() const { return SunStore / SunMemory; }
	/** Seconds of growth a plant banks while lit (Beta 3: a wobbling hand must not stall it, and a sweep can feed three beds in turn). */
	static constexpr float SunMemory = 8.f;
	/** 0..1 multiplier on growth speed for the light now. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetGrowthRate() const { return Def ? Def->RateForLight(ReceivedIntensity) : 0.f; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsBeingFed() const { return GetGrowthRate() > 0.f; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsRipe() const { return bPlanted && Growth >= 1.f; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsPicked() const { return PickedCount > 0; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetPickedCount() const { return PickedCount; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetFruitCount() const { return Fruits.Num(); }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") FVector GetFruitLocation(int32 FruitIndex) const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool CanPickFruit(int32 FruitIndex) const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") FBox GetReceptorBounds() const;
	/** "Tomato: growing 43%. Light 72%, water 80%". For the HUD and for the label over a plant that is looked at. */
	FText GetStatusText() const;

	bool PickFruit(int32 FruitIndex, APawn* Picker);
	ADNICropBed* GetBed() const;

	/** Test helpers: growth 0..1 now, and a fixed light that replaces the solver's (negative = off). */
	void DebugSetGrowth(float NewGrowth);
	void DebugSetLight(float Intensity) { DebugLight = Intensity; }
	void DebugSetMoisture(float Wet) { Moisture = FMath::Clamp(Wet, 0.f, 1.f); }
	void DebugSetRipe();

	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float DryBelow = 0.08f;

	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> LightOnSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> StageUpSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> RipeSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PickSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PlantSound;

private:
	struct FFruit
	{
		/** 0 not there .. 1 ripe. */
		float Phase = 0.f;
		bool bRegrowing = false;
		/** Seconds of the pick animation so far; negative when idle. */
		float FlightTime = -1.f;
		FVector FlightStart = FVector::ZeroVector;
		FVector FlightScale = FVector::OneVector;
		TWeakObjectPtr<const APawn> Picker;
	};

	void RefreshAll();
	void ApplyDef();
	void ApplyBaseArt();
	void EnsureVisuals();
	void EnsureLabel();
	void UpdateGrowth(float DeltaSeconds);
	void UpdateMotion(float DeltaSeconds);
	void UpdateSoil();
	void UpdateMarkers(float DeltaSeconds);
	void UpdatePlantVisual();
	void UpdateFruit(float DeltaSeconds);
	void UpdateReceptor();
	void UpdateLabel();
	float HeightAtGrowth(float G) const;
	void Kick(float Strength) { PopVelocity += Strength; }
	void PlayAt(const TCHAR* Name, const FVector& Where) const;
	void Count(const FString& Event) const;
	float GrowthBoost() const;
	void ClearPlant();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> SoilRoot;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> Receptor;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Stages;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> FruitMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FruitMaterials;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> StageMaterials;

	/** What the player looks at: the whole cell, as tall as the plant. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> LookTarget;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SeedHole;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDecalComponent> WetPatch;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> DropMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SunMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> RipeMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> GrowMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> ShadeMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Sparkles;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UPointLightComponent> GlowLight;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UTextRenderComponent> Label;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WetMaterial;

	UPROPERTY() TObjectPtr<UStaticMesh> GreyboxPlant;
	UPROPERTY() TObjectPtr<UStaticMesh> GreyboxFruit;

	const FDNICropDef* Def = nullptr;
	const FDNICropDef* LoadedDef = nullptr;
	TArray<FFruit> Fruits;
	bool bPlanted = false;
	bool bBaseArtDone = false;
	bool bVisuals = false;
	float Moisture = 0.f;
	float Growth = 0.f;
	/** Growth as drawn: follows Growth smoothly, so nothing steps. */
	float GrowthShown = 0.f;
	float ReceivedIntensity = 0.f;
	float DebugLight = -1.f;
	float Wilt = 0.f;
	int32 PickedCount = 0;
	int32 LastStage = 0;

	static constexpr int32 StageCount = 4;
	static constexpr int32 MaxFruit = 5;
	static constexpr int32 MarkerCount = 5;

	/** Natural height and half-width of each stage mesh, before any scaling. */
	float StageHeight[StageCount] = {};
	float StageHalfWidth[StageCount] = {};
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
	float RateShown = 0.f;     // growth rate eased over ~0.4 s
	float SunStore = 0.f;      // seconds of growth banked while lit, spent at StoredRate once the light moves off (FLOW, Beta 3)
	float StoredRate = 0.f;
	/** Water, sun, ripe, growing, shade: how far each marker is shown, and the seconds left of its goodbye when the need is met. */
	float MarkerShown[MarkerCount] = {};
	float MarkerCheer[MarkerCount] = {};
	float SwayClock = 0.f;
	float Pop = 0.f;           // squash and stretch spring
	float PopVelocity = 0.f;
	float StageClock = 0.f;
	bool bWasFed = false;
	bool bLitCounted = false;
	int32 VolumeHandles[2] = { INDEX_NONE, INDEX_NONE };
	float WakeBurst = 0.f;     // seconds left of the leaf sparkle that follows first light
	float BurstTime = 0.f;     // seconds left of the spray after a pick
	FVector BurstAt = FVector::ZeroVector;
	bool bWasRipe = false;
	bool bWasWetForEvent = false;
};
