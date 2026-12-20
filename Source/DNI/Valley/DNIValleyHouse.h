// ENVART (valley): one fictionalised Norwegian timber building from the kit (Art/valley/env/houses.py). TERRAIN places them;
// this picks the mesh for the current look (naturalistic _N or calm/simplified _S, dni.Look.Style) and the paint.
// Origin = footprint centre at ground level, front door faces local -X. The plinth reaches ~1.2 m below the origin for sloping plots.
#pragma once

#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "DNIValleyHouse.generated.h"

class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDNIHouseType : uint8
{
	HouseA,     // 2-storey detached, ~9 x 7.5 m
	HouseB,     // 1.5-storey, ~7.5 x 6.5 m
	Terrace,    // workers' terrace, ~18 x 8 m, three doors
	Shed,       // outbuilding, ~3.5 x 2.8 m
	MarketHut,  // open-fronted sales hut, ~4 x 3 m
};

UENUM(BlueprintType)
enum class EDNIHousePaint : uint8
{
	FaluRed,
	Ochre,
	White,
	DarkStain,
	GreyGreen,
	PaleYellow,
	Custom,
};

UCLASS()
class DNI_API ADNIValleyHouse : public AActor
{
	GENERATED_BODY()

public:
	ADNIValleyHouse();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "House") EDNIHouseType Type = EDNIHouseType::HouseA;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "House") EDNIHousePaint Paint = EDNIHousePaint::FaluRed;
	/** Linear colour, used when Paint = Custom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "House") FLinearColor CustomPaint = FLinearColor(0.2f, 0.03f, 0.02f);
	/** Small shift in the paint so a street of red houses is not one red. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "House") int32 Seed = 0;

	UFUNCTION(BlueprintCallable, Category = "House") void Refresh();
	static FLinearColor PaintColour(EDNIHousePaint Paint, int32 Seed);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** Both looks are loaded; the one not shown is hidden (a static mesh cannot be swapped while playing). */
	UPROPERTY(VisibleAnywhere, Category = "House") TObjectPtr<UStaticMeshComponent> Natural;
	UPROPERTY(VisibleAnywhere, Category = "House") TObjectPtr<UStaticMeshComponent> Calm;
	int32 ShownStyle = -1;
	FConsoleVariableSinkHandle CVarHandle;
};
