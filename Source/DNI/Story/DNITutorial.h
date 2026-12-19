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
	void SetCells(const TArray<FIntPoint>& Cells, float FloorZ, const FLinearColor& Colour, const FVector2D& Offset = FVector2D::ZeroVector);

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

	/** "beds", "sunspot", "handspot" or None. Follows the current tutorial step's "guide" in story.json. */
	FName GetGuideId() const { return Guide; }
	bool IsGuideActive() const { return !Guide.IsNone(); }
	/** Grid cells (X, Y) of the box, at level 0. BUILDER snaps its ghost to these while it is a bed ghost. */
	bool GetGuideCells(TArray<FIntPoint>& Out) const;
	/** The bed cells a new player is told to use, whatever step it is. */
	static void GetBedCells(TArray<FIntPoint>& Out);
	/** The cell where the first Mirror goes: (14,21), one cell up the beam from the Sunspot, where the glass catches about 95% of the beam. */
	static FIntPoint GetSunspotCell();
	/**
	 * Where to stand (feet, on the ground) so the raised hand mirror is in the sun beam while looking at the tutorial beds. The beam meets the
	 * floor at the Sunspot, so at hand height it is about 2.7 m further up the beam: the Mirror's cell is the wrong place to stand (Beta 2 sent
	 * players there and the glass caught nothing). The "handspot" guide box is centred here.
	 */
	static FVector GetHandSpot(const UWorld* World);
	/**
	 * Placement check (dni.Tutorial.PlacementCheck, also run by dni.Story.TutorialSelfTest): every cell the tutorial asks the player to build on
	 * (the three beds, the Sunspot cell for the Mirror, the sell chute's last belt cell) must pass the BUILDER grid's real buildable-ground test,
	 * be free of no-build zones, and the beds must be within hand-mirror reach of the Sunspot. Returns the number of failures; logs each cell.
	 */
	static int32 CheckTargetCells(const UWorld* World);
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
