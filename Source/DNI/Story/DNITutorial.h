// The tutorial's world side: which green box to show, how many beds stand in it, how many are lit. The step order lives in
// story.json (goals with "tutorial": true) and UDNIStorySubsystem; this class only knows the places. Owned by PROGRESSION.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNITutorial.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** The green wire box on the floor. Cells are 100 cm; one outline and a thin slab per cell. LOOK may supply /Game/Materials/M_GuideBox (vector param "Color"). */
UCLASS()
class DNI_API ADNIGuideBox : public AActor
{
	GENERATED_BODY()

public:
	ADNIGuideBox();
	virtual void Tick(float DeltaTime) override;

	/** Cells are (X, Y) grid indices; the box sits on the floor at FloorZ. Rebuilds only when the list changes. */
	void SetCells(const TArray<FIntPoint>& Cells, float FloorZ, const FLinearColor& Colour);

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;
	TArray<FIntPoint> Current;
	float Time = 0.f;
};

UCLASS()
class DNI_API UDNITutorial : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDNITutorial* Get(const UObject* Context);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }
	virtual void Deinitialize() override;

	/** "beds", "sunspot" or None. Follows the current tutorial step's "guide" in story.json. */
	FName GetGuideId() const { return Guide; }
	bool IsGuideActive() const { return !Guide.IsNone(); }
	/** Grid cells (X, Y) of the box, at level 0. BUILDER snaps its ghost to these while it is a bed ghost. */
	bool GetGuideCells(TArray<FIntPoint>& Out) const;
	/** The bed cells a new player is told to use, whatever step it is. */
	static void GetBedCells(TArray<FIntPoint>& Out);
	/** The Sunspot cell (where the first Mirror goes). */
	static FIntPoint GetSunspotCell();
	/** True when there is no guide, or the cell is inside it. BUILDER shows an amber "not recommended" ghost and GetNotRecommendedText() otherwise. */
	bool IsRecommendedCell(const FIntPoint& Cell) const;
	FText GetNotRecommendedText() const;

	/** Live counts for story.json conditions. */
	int32 CountBedsInBox() const;
	int32 CountFedBeds() const;

private:
	void SetGuide(FName NewGuide);

	FName Guide;
	TWeakObjectPtr<ADNIGuideBox> Box;
	float Poll = 0.f;
};
