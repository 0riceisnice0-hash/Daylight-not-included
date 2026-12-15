// One metre of belt. Faces +X; becomes a corner by itself when it is fed from the side only.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIConveyor.generated.h"

/** One real item on a belt. It exists in exactly one belt's list at a time. */
struct FDNIBeltItem
{
	FName Item;
	/** Belt still to travel before the far edge, cm. */
	double Left = 0.0;
	/** Where it came on: 0 = from behind, -1 = left side, +1 = right side. */
	int8 From = 0;
	/** Its own small differences: lane offset, facing, wobble. */
	uint16 Look = 0;
	/** Distance travelled in total, for the wobble. */
	float Travelled = 0.f;
};

UCLASS()
class ADNIConveyor : public ADNIBuildable
{
	GENERATED_BODY()

public:
	static constexpr double BeltHeight = 34.0;      // top of the rubber above the deck

	ADNIConveyor();
	virtual void BeginPlay() override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	/** Takes the items off this metre of belt. */
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveState(FArchive& Ar) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	FIntPoint GetCell() const;
	/** Unit step along the belt: (1,0), (0,1), (-1,0) or (0,-1). */
	FIntPoint GetDirection() const;
	FIntPoint GetNextCell() const { return GetCell() + GetDirection(); }

	static double LengthFor(int8 From);
	/** Can something enter at the start of this belt without touching what is already there? Returns the free distance. */
	double RoomFor(int8 From) const;
	void Enter(FName Item, int8 From, double Left, uint16 Look, float Travelled);
	/** -1, 0, +1, or 2 when FromCell cannot feed this belt. */
	int8 SideOf(const FIntPoint& FromCell) const;
	FTransform GetItemTransform(const FDNIBeltItem& Item) const;

	/** 0 straight, -1 / +1 corner fed from the left / right. */
	void SetShape(int8 Corner);
	void Animate(float DeltaTime, bool bNear);

	const TArray<FDNIBeltItem>& GetItems() const { return Items; }
	bool IsPowered() const { return TargetSpeed > 0.f; }
	/** cm/s right now. */
	float GetSpeed() const { return Speed; }

	// Owned by the factory subsystem
	TArray<FDNIBeltItem> Items;             // nearest the end first
	float TargetSpeed = 0.f;
	float Speed = 0.f;
	TWeakObjectPtr<ADNIConveyor> Next;
	TWeakObjectPtr<AActor> Sink;
	int8 NextFrom = 0;
	TWeakObjectPtr<class ADNISolarPanel> PoweredBy;

private:
	/** Hands the material a new speed without the tread jumping. */
	void ShowTread(double MetresPerSecond);
	double TreadNow() const;

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> RollerIn;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> RollerOut;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Lamp;
	int8 Shape = 2;
	float RollerAngle = 0.f;
	/** Where the tread stands, in metres, less what the material adds by itself: position = Tread + ShownSpeed * game time. */
	double Tread = 0.0;
	double ShownSpeed = 0.0;
	float LampShown = -1.f;
};
