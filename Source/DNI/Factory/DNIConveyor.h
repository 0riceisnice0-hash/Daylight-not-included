// Belts: no power, one speed. Every piece is a short lane that items ride along; at its end they go on to the piece in front.
// Straight belts turn by themselves when fed from one side; ramps climb one level over two cells; mergers and splitters share fairly.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIConveyor.generated.h"

class UStaticMeshComponent;

/** One real item on a belt. It exists in exactly one piece's list at a time. */
struct FDNIBeltItem
{
	FName Item;
	/** Lane still to travel before the piece's exit, cm. May be more than the lane's length right after entering past an edge. */
	double Left = 0.0;
	/** Which input it came in by: 0 = from behind, -1 = left side, +1 = right side. */
	int8 From = 0;
	/** Its own small differences: lane offset, facing, wobble. */
	uint16 Look = 0;
	/** Distance travelled in total, for the wobble. */
	float Travelled = 0.f;
	/** Seconds before it is drawn (it is still flying in from a machine). Not saved. */
	float Hidden = 0.f;
};

/** Where items cross into or out of a piece: the piece's own cell at that point, and the way they travel. */
struct FDNIBeltPort
{
	FIntVector Cell = FIntVector::ZeroValue;
	FIntPoint Dir = FIntPoint(1, 0);
	/** Input side as From: 0 back, -1 left, +1 right. */
	int8 From = 0;
};

UCLASS(Abstract)
class DNI_API ADNIBeltPiece : public ADNIBuildable
{
	GENERATED_BODY()

public:
	/** cm/s, everywhere, always: 1.5 cells a second. */
	static constexpr double Speed = 150.0;
	/** Least distance between two items, cm. */
	static constexpr double Spacing = 25.0;

	ADNIBeltPiece();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// ---------------------------------------------------------------- shape of the lane
	/** Ways in. */
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const;
	/** Ways out, in the order a splitter takes turns. */
	virtual void GetOutputs(TArray<FDNIBeltPort>& Out) const;
	/** Length of the lane from an input to the exit. */
	virtual double LengthFor(int8 From) const;
	/** Where the exit lies from the edge the items leave by: 0 for belts, 50 for a splitter's middle. */
	virtual double ExitInset() const { return 0.0; }
	/** Local position (actor frame) of a point Left before the exit on the lane from From, and the way it heads there (yaw, pitch, radians). */
	virtual FVector LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const;
	/** Items that reach the exit are used up here (crate, chute). */
	virtual bool Consumes() const { return false; }
	/** For Consumes: takes the item, or false to make it wait. */
	virtual bool Consume(FName Item, const FVector& At) { return false; }
	/** For sources (crate): an item ready to leave by the exit, or None. Pop takes it. */
	virtual FName PeekSource() const { return NAME_None; }
	virtual void PopSource() {}

	// ---------------------------------------------------------------- items
	/** Free lane ahead of input From, measured from Overshoot before its start. */
	double RoomFor(int8 From, double Overshoot = 0.0) const;
	/** A merger lets one side wait for another's turn. Mark that From would like to come in this step. */
	virtual void Want(int8 From) {}
	/** False while another side has its turn. */
	virtual bool Admits(int8 From) const { return true; }
	virtual void OnEntered(int8 From) {}
	/** Start of a factory step. */
	virtual void NextStep() {}
	/** Every factory step, after NextStep: how far belts move this step (cm) and its length in seconds. Counters, tunnels. */
	virtual void Travel(double Move, float DeltaTime) {}
	void Enter(FName Item, int8 From, double Left, uint16 Look, float Travelled);
	/** Room in the middle of the lane for a dropped item (harvester). */
	bool CanInsertMiddle() const;
	void InsertMiddle(FName Item, float Hidden);
	FTransform GetItemTransform(const FDNIBeltItem& Item) const;
	const TArray<FDNIBeltItem>& GetItems() const { return Items; }
	int32 NumItems() const { return Items.Num(); }
	/** Supports: the underside of the belt here, world z, per cell this piece covers at its lowest. */
	virtual void GetSupportPoints(TArray<TPair<FIntVector, double>>& Out) const;

	// IDNIInteractable: E takes what rides it.
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	/** Called when the factory has worked out who feeds whom. Fed: bit 1 back, 2 left, 4 right. */
	virtual void SetFed(uint8 Fed) {}
	/** A sorter sends each item only out of the ways it allows. */
	virtual bool CanLeaveBy(int32 Port, FName Item) const { return true; }
	/** Cosmetic, near the eye only. */
	virtual void Animate(float DeltaTime) {}

	// Owned by the factory subsystem.
	TArray<FDNIBeltItem> Items;             // nearest the exit first
	struct FLink
	{
		TWeakObjectPtr<ADNIBeltPiece> Piece;
		int8 From = 0;
		/** Distance from our exit to the other's input edge. */
		double Overshoot = 0.0;
		/** Which of our outputs (GetOutputs order) this link leaves by. */
		int8 Port = 0;
	};
	TArray<FLink, TInlineAllocator<3>> Next;
	int32 Turn = 0;

protected:
	/** Old belt art stood 4 cm taller; one place keeps the surface at 30. */
	void DressBelt(UStaticMeshComponent* Frame, UStaticMeshComponent* Rubber, bool bTurn, int8 Side);
	void ShowTread(UStaticMeshComponent* Rubber);
};

/** One metre of belt. Faces +X; becomes a turn by itself when fed from one side only. */
UCLASS()
class DNI_API ADNIConveyor : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNIConveyor();
	virtual void BeginPlay() override;
	virtual void SetFed(uint8 Fed) override;
	/** 0 straight, -1 / +1 turn fed from the left / right. */
	int8 GetShape() const { return Shape; }
	FIntPoint GetDirection() const { return GetFacing(); }
	FIntPoint GetCell() const { return DNIGrid::Flat(GetGrid()); }
	/** Puts the art on again, e.g. after the belt upgrade changes the straight belt's look. */
	void Redress();
	/** PROGRESSION's belt upgrade tier (counter "Upgrade.BeltTier"); 2 and up shows SM_Belt_Straight_T2 on straights. */
	static int32 BeltTier(const UObject* WorldContext);
	/** Belt speed multiplier from the tier: 1, 1.25, 1.5, 2 (PROGRESSION's BeltTier ladder). */
	static double SpeedFactor(int32 Tier) { return Tier >= 3 ? 2.0 : Tier == 2 ? 1.5 : Tier == 1 ? 1.25 : 1.0; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	int8 Shape = 2;
};

/** Climbs one level over two cells, in its forward direction. Origin at the bottom centre of both cells, on the lower level. */
UCLASS()
class DNI_API ADNIBeltRamp : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNIBeltRamp();
	virtual void BeginPlay() override;
	virtual bool IsDown() const { return false; }
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const override;
	virtual void GetOutputs(TArray<FDNIBeltPort>& Out) const override;
	virtual double LengthFor(int8 From) const override { return 200.0; }
	virtual FVector LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const override;
	virtual void GetSupportPoints(TArray<TPair<FIntVector, double>>& Out) const override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
};

/** Comes down one level over two cells. Same room as the ramp up, the other way round. */
UCLASS()
class DNI_API ADNIBeltRampDown : public ADNIBeltRamp
{
	GENERATED_BODY()

public:
	ADNIBeltRampDown();
	virtual bool IsDown() const override { return true; }
};

/** In from behind and both sides, taking turns; out forward. */
UCLASS()
class DNI_API ADNIBeltMerger : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNIBeltMerger();
	virtual void BeginPlay() override;
	virtual void Want(int8 From) override;
	virtual bool Admits(int8 From) const override;
	virtual void OnEntered(int8 From) override;
	virtual void NextStep() override { WantedBefore = WantedNow; WantedNow = 0; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Cap;
	uint8 WantedNow = 0;
	uint8 WantedBefore = 0;
	int8 Favoured = 0;
};

/** In from behind; out left, forward and right in turn, skipping any that is blocked. */
UCLASS()
class DNI_API ADNIBeltSplitter : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNIBeltSplitter();
	virtual void BeginPlay() override;
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const override;
	virtual void GetOutputs(TArray<FDNIBeltPort>& Out) const override;
	virtual double LengthFor(int8 From) const override { return 50.0; }
	virtual double ExitInset() const override { return 50.0; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Cap;
};

/** Sorts one kind of item: in from behind; the chosen kind goes straight on, everything else leaves to the right. E chooses the kind. */
UCLASS()
class DNI_API ADNIBeltSorter : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNIBeltSorter();
	virtual void BeginPlay() override;
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const override;
	virtual void GetOutputs(TArray<FDNIBeltPort>& Out) const override;
	virtual double LengthFor(int8 From) const override { return 50.0; }
	virtual double ExitInset() const override { return 50.0; }
	virtual bool CanLeaveBy(int32 Port, FName Item) const override { return (Item == Filter) == (Port == 0); }
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;

	FName GetFilter() const { return Filter; }
	/** None = nothing matches, so everything goes right. */
	void SetFilter(FName Item);

protected:
	void ShowFilter();
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Sample;
	FName Filter;
};
