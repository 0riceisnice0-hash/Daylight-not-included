// The crop bed: a 1 x 1 cell grid buildable with one plant. Beds side by side merge into long raised wooden beds:
// each of the four sides gets a plank wall only if no bed is next to it, and corners get posts to match.
#pragma once

#include "Core/DNIGame.h"
#include "Factory/DNIBuildable.h"
#include "DNICropBed.generated.h"

/** Flip to 1 when ADNIBuildable has SaveContents (BUILDER's new base). */
#ifndef DNI_CROPS_SAVECONTENTS
#define DNI_CROPS_SAVECONTENTS 1
#endif

class ADNICropPlant;
class UBoxComponent;
class UStaticMeshComponent;

UCLASS()
class ADNICropBed : public ADNIBuildable
{
	GENERATED_BODY()

public:
	/** Kept for older callers: a bed has one planting spot now. */
	static constexpr int32 SpotCount = 1;
	/** Height of the soil top above the bed's floor, cm. */
	static constexpr double SoilTop = 34.0;

	ADNICropBed();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- planting spot
	int32 GetSpotCount() const { return SpotCount; }
	/** Null before play begins. */
	ADNICropPlant* GetPlant(int32 Spot = 0) const { return Plant; }
	/** Water landing at a point soaks in if it lands on this bed. Amount is what a spot gets. */
	void AddWaterAt(const FVector& Where, float Amount);

	// ---- for machines (harvester, sprinkler)
	/** The bed in the cell holding this grid position (X, Y, level). Null if none. */
	static ADNICropBed* FindAt(const UWorld* World, const FIntVector& Cell);
	static ADNICropBed* FindAt(const UWorld* World, const FVector& At);
	/** Sprinkler: soak the bed under a point. Amount is soil moisture added (1 = soaked). */
	static void WaterAt(const UWorld* World, const FVector& Where, float Amount);
	bool IsRipe() const;
	/** No crop on it. */
	bool IsEmpty() const;
	/** Plants without a pawn (planter machine). False if occupied or the seed is unknown. */
	bool PlantSeedItem(FName SeedItem);
	/** What was last planted here (None if never), so a planter can replant the same crop. */
	FName GetLastSeed() const { return LastSeed; }
	void NoteSeed(FName SeedItem) { LastSeed = SeedItem; }
	/** Soil moisture 0 dry .. 1 soaked (1 when there is no plant to ask). For the sprinkler. */
	float GetMoisture() const;
	/** Picks every ripe fruit; returns the produce item (None if nothing ripe) and how many. Dries the soil. */
	FName Harvest(int32& OutCount, APawn* PickerOrNull);
	FVector GetFruitWorldLocation() const;
	FIntVector GetCell() const;
	/**
	 * Where to send light to cover this bed and its row neighbours: the soil centre of up to three beds in a straight run through this one
	 * (the longer run of X and Y). The hand mirror and aim mode's snap aim here, so one aim can light a row of three (Beta 3, FLOW).
	 */
	static FVector GetRowLightTarget(const ADNICropBed* Bed);

	// ---- fertiliser: +25% growth for N harvests
	bool IsFertilised() const { return FertiliserLeft > 0; }
	int32 GetFertiliserLeft() const { return FertiliserLeft; }
	bool Fertilise(APawn* Player);
	/** No pawn, no item taken: for machines. False if already fertilised. Same sound and counter. */
	bool FertiliseAuto();
	void ConsumeFertiliser();

	/** Chooses wall and post pieces by what stands next door. Called by UDNICropSubsystem. */
	void RefreshWalls();
	/** 0:+X 1:+Y 2:-X 3:-Y. */
	static FIntPoint SideStep(int32 Side);

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	/** Beta 3 (critic 003): F next to E must never bin a growing crop. A planted bed cannot be picked up; pick or dig the plant first. */
	virtual bool CanPickUp(FText& Why) const override;
	virtual void ClearContents() override;
#if DNI_CROPS_SAVECONTENTS
	virtual void SaveContents(FArchive& Ar) override { SaveBed(Ar); }
#else
	virtual void SaveState(FArchive& Ar) override;
#endif

private:
	void SaveBed(FArchive& Ar);
	/** Sets the 1 x 1 x 1 footprint if the base class has one yet (it is BUILDER's), and does nothing if not. */
	template <typename T> void InitFootprint(T*)
	{
		if constexpr (requires(T* Self) { Self->Footprint.Size; })
		{
			this->Footprint.Size = FIntVector(1, 1, 1);
			this->Footprint.bDeck = false;
		}
	}
	void DressPart(UStaticMeshComponent* Part, const TCHAR* Mesh, const FVector& GreySize, const FVector& GreyCentre, double Yaw);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Soil;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Walls;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Posts;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> Block;
	UPROPERTY(Transient) TObjectPtr<ADNICropPlant> Plant;

	int32 FertiliserLeft = 0;
	FName LastSeed;
	FIntVector LastCell = FIntVector(INT32_MIN, 0, 0);
	bool bRegistered = false;
};
