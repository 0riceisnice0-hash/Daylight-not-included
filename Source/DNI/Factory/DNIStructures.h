// Things to stand on and things to make the farm pretty: scaffold, platform, stairs, and the cozy decor pieces.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIStructures.generated.h"

class UPointLightComponent;
class UTextRenderComponent;

/** One cell, one level tall, its top a deck. Stacks: a scaffold stands on another's deck. */
UCLASS()
class DNI_API ADNIScaffold : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIScaffold();
	virtual void BeginPlay() override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Posts;
	/** On its forward (+X) face; turn the scaffold to put it on another side. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Ladder;
};

/** Two by two cells, one level up, its top a deck. */
UCLASS()
class DNI_API ADNIPlatform : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIPlatform();
	virtual void BeginPlay() override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Posts;
};

/** Climbs one level over two cells, going up in its forward direction. */
UCLASS()
class DNI_API ADNIStairs : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIStairs();
	virtual void BeginPlay() override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Whole;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Steps;
};

/** Decor: one art mesh named SM_Decor_<Item>, or a grey stand-in made of simple shapes. */
UCLASS(Abstract)
class DNI_API ADNIDecor : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIDecor();
	virtual void BeginPlay() override;
protected:
	/** Art name and the stand-in, built in BeginPlay when the art is missing. */
	virtual const TCHAR* ArtName() const { return TEXT(""); }
	/** Optional lit part that goes with the art (SM_Decor_<Id>_Glow), shown only when the art is there. */
	virtual const TCHAR* GlowArtName() const { return nullptr; }
	/** Where the art sits in the cell (wall pieces sit at the +X edge, hanging ones under a hook). */
	virtual FVector ArtOffset() const { return FVector::ZeroVector; }
	/** Above 0: the art hangs from a hook this high on a simple timber pole and arm. */
	virtual double HookHeight() const { return 0.0; }
	/** Grey stand-in when the art is missing: one box of this size, standing at ArtOffset. Override BuildStandIn for more. */
	virtual FVector StandInSize() const { return FVector(50.0, 50.0, 50.0); }
	/** Turn of the art in the actor frame (meshes made along Y that should run along the actor's forward X). */
	virtual float ArtYaw() const { return 0.f; }
	virtual void BuildStandIn();
	void AddPole(int32 Index, const FVector& Foot, double Height);
	UStaticMeshComponent* Shape(int32 Index, const TCHAR* Engine, const FVector& Size, const FVector& Centre, const FLinearColor& Colour, bool bCollides = true);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Art;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> GlowArt;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Bits;
};

/** Decor with a warm light for the eyes only: it does not grow plants. Breathes slowly like a candle. */
UCLASS(Abstract)
class DNI_API ADNIDecorLight : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIDecorLight();
	virtual void Tick(float DeltaTime) override;
protected:
	/** Where the light sits and how bright, set in subclass constructors. */
	void SetLight(const FVector& At, float Intensity, float Radius);
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UPointLightComponent> Glow;
	float Bright = 1800.f;
	float Flicker = 0.f;
};

/** A lantern on a post. */
UCLASS()
class DNI_API ADNIDecorLantern : public ADNIDecorLight
{
	GENERATED_BODY()
public:
	ADNIDecorLantern();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Lantern"); }
	virtual const TCHAR* GlowArtName() const override { return TEXT("SM_Decor_Lantern_Glow"); }
	virtual void BuildStandIn() override;
};

/** A sign with a label; E changes the label. */
UCLASS()
class DNI_API ADNISign : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNISign();
	virtual void BeginPlay() override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;
	FText GetLabel() const;
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Sign"); }
	virtual void BuildStandIn() override;
	void ShowLabel();
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UTextRenderComponent> Text;
	int32 Label = 0;
};

UCLASS()
class DNI_API ADNIFlowerPot : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_FlowerPot"); }
	virtual void BuildStandIn() override;
};

/** Two cells wide. */
UCLASS()
class DNI_API ADNIBench : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIBench();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Bench"); }
	virtual void BuildStandIn() override;
};

/** A run of fence along its forward direction: drag to lay a line. */
UCLASS()
class DNI_API ADNIFence : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIFence();
	virtual void BeginPlay() override;
	/** Picks the straight, corner, post or crossing piece from the fences beside it. */
	virtual void OnNeighbourChanged() override;
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_FenceStraight"); }
	virtual void BuildStandIn() override;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Cross;
};

/** A flat stepping stone: drag to lay a path. */
UCLASS()
class DNI_API ADNIPathTile : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_PathTile"); }
	virtual void BuildStandIn() override;
};

/** Two by two, flat. */
UCLASS()
class DNI_API ADNIRug : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIRug();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Rug"); }
	virtual void BuildStandIn() override;
};

// ---------------------------------------------------------------- wave 2 decor (FACTORYART's factory3 set)

/** Slatted compost bin, 90 x 90 x 70. */
UCLASS()
class DNI_API ADNICompostBin : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_CompostBin"); }
	virtual void BuildStandIn() override;
};

/** Rain barrel with a tap on its front (+X). */
UCLASS()
class DNI_API ADNIRainBarrel : public ADNIDecor
{
	GENERATED_BODY()
public:
	/** World position of the tap, for a later refill of the watering can (socket "Tap" if the art has it). */
	FVector GetTapLocation() const;
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_RainBarrel"); }
	virtual void BuildStandIn() override;
};

/** Garden trellis with a little ivy: one cell, two levels tall. */
UCLASS()
class DNI_API ADNITrellis : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNITrellis();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Trellis"); }
	virtual void BuildStandIn() override;
};

/** A lantern hanging from a hook on a short pole (the art hangs 40 below its hook). */
UCLASS()
class DNI_API ADNIHangingLantern : public ADNIDecorLight
{
	GENERATED_BODY()
public:
	ADNIHangingLantern();
	virtual void BeginPlay() override;
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_HangingLantern"); }
	virtual const TCHAR* GlowArtName() const override { return TEXT("SM_Decor_HangingLantern_Glow"); }
	virtual void BuildStandIn() override;
	/** The pole and arm it hangs from, always grey-box shapes (the art is only the lantern). */
	static constexpr double HookZ = 170.0;
};

/** Signpost with two arrow boards, two levels tall. */
UCLASS()
class DNI_API ADNISignpost : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNISignpost();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Signpost"); }
	virtual void BuildStandIn() override;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FDNIFarmSignNameRequested, class ADNIFarmSign*);

/** The big arched farm sign with the player's farm name on it. UI may open a name prompt (OnNameRequested), else E cycles names. */
UCLASS()
class DNI_API ADNIFarmSign : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIFarmSign();
	virtual void BeginPlay() override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;

	const FString& GetFarmName() const { return FarmName; }
	/** Up to 24 characters; empty puts the default back. */
	void SetFarmName(const FString& Name);
	/** UI: bind to show a text prompt, then call SetFarmName. While nothing is bound, E steps through suggestions. */
	static FDNIFarmSignNameRequested& OnNameRequested();

protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_FarmSign"); }
	virtual void BuildStandIn() override;
	void ShowName();
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UTextRenderComponent> Text;
	FString FarmName;
	int32 Suggestion = 0;
};

/** A cat bed. HOME's cave cat naps in the nearest one. */
UCLASS()
class DNI_API ADNICatBed : public ADNIDecor
{
	GENERATED_BODY()
public:
	/** Where a cat curls up, world space. */
	FVector GetNapSpot() const { return GetActorLocation() + FVector(0.0, 0.0, 10.0); }
	/** The nearest cat bed to a point, or nullptr. */
	static ADNICatBed* FindNearest(const UObject* WorldContext, const FVector& From, double MaxDistance = 5000.0);
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_CatBed"); }
	virtual void BuildStandIn() override;
};

/** A small lamp on a post that stands at the edge of its cell, beside a belt. */
UCLASS()
class DNI_API ADNIBeltLamp : public ADNIDecorLight
{
	GENERATED_BODY()
public:
	ADNIBeltLamp();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_BeltLamp"); }
	virtual const TCHAR* GlowArtName() const override { return TEXT("SM_Decor_BeltLamp_Glow"); }
	virtual void BuildStandIn() override;
};

// ---------------------------------------------------------------- wave 4: home and workshop (wall pieces face -X, their wall at +X)

/** Wall seed rack, back to a wall at +X. */
UCLASS()
class DNI_API ADNISeedRack : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNISeedRack() { Footprint.Size = FIntVector(1, 1, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_SeedRack"); }
	virtual FVector StandInSize() const override { return FVector(24.0, 100.0, 120.0); }
	virtual FVector ArtOffset() const override { return FVector(32.0, 0.0, 0.0); }
};

/** Wall board of hung tools, back to a wall at +X. */
UCLASS()
class DNI_API ADNIToolBoard : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIToolBoard() { Footprint.Size = FIntVector(1, 1, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_ToolBoard"); }
	virtual FVector StandInSize() const override { return FVector(10.0, 100.0, 94.0); }
	virtual FVector ArtOffset() const override { return FVector(40.0, 0.0, 40.0); }
};

/** Chunky tabletop radio, dial facing -X. */
UCLASS()
class DNI_API ADNIRadio : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Radio"); }
	virtual FVector StandInSize() const override { return FVector(24.0, 40.0, 54.0); }
};

/** Little stove kettle. */
UCLASS()
class DNI_API ADNIKettle : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Kettle"); }
	virtual FVector StandInSize() const override { return FVector(26.0, 24.0, 32.0); }
};

/** Fat cosy armchair, facing -X. */
UCLASS()
class DNI_API ADNIArmchair : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Armchair"); }
	virtual FVector StandInSize() const override { return FVector(66.0, 74.0, 68.0); }
};

/** Round wall clock high on a wall at +X; its hands tell the game time. */
UCLASS()
class DNI_API ADNIWallClock : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_WallClock"); }
	virtual FVector StandInSize() const override { return FVector(5.0, 28.0, 28.0); }
	virtual FVector ArtOffset() const override { return FVector(49.0, 0.0, 150.0); }
public:
	virtual void Tick(float DeltaTime) override;
	ADNIWallClock();
protected:
	virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hand;
};

/** Dried herbs hung upside down from a hook on a little pole. */
UCLASS()
class DNI_API ADNIHerbBundle : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIHerbBundle() { Footprint.Size = FIntVector(1, 1, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_HerbBundle"); }
	virtual FVector StandInSize() const override { return FVector(12.0, 12.0, 30.0); }
	virtual double HookHeight() const override { return 150.0; }
};

/** Window or shelf planter box, its back to a wall at +X. */
UCLASS()
class DNI_API ADNIWindowBox : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_WindowBox"); }
	virtual FVector StandInSize() const override { return FVector(18.0, 70.0, 28.0); }
	virtual FVector ArtOffset() const override { return FVector(40.0, 0.0, 90.0); }
};

// ---------------------------------------------------------------- wave 5: festival

/** Festival bunting strung 200 long between two poles, across two cells (along the actor's right, Y). */
UCLASS()
class DNI_API ADNIBunting : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIBunting() { Footprint.Size = FIntVector(1, 2, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Bunting"); }
	virtual FVector StandInSize() const override { return FVector(4.0, 200.0, 30.0); }
	virtual FVector ArtOffset() const override { return FVector(0.0, -100.0, 175.0); }
	virtual void BeginPlay() override;
	virtual void BuildStandIn() override;
};

/** Harvest-festival table, two cells long (Y). */
UCLASS()
class DNI_API ADNIFestivalTable : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIFestivalTable() { Footprint.Size = FIntVector(1, 2, 1); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_FestivalTable"); }
	virtual FVector StandInSize() const override { return FVector(80.0, 196.0, 78.0); }
};

/** Scarecrow made of cave junk. */
UCLASS()
class DNI_API ADNIScarecrow : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIScarecrow() { Footprint.Size = FIntVector(1, 1, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Scarecrow"); }
	virtual FVector StandInSize() const override { return FVector(44.0, 118.0, 150.0); }
};

/** Wind chimes hung from a hook on a little pole. */
UCLASS()
class DNI_API ADNIWindChimes : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIWindChimes() { Footprint.Size = FIntVector(1, 1, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_WindChimes"); }
	virtual FVector StandInSize() const override { return FVector(28.0, 28.0, 70.0); }
	virtual double HookHeight() const override { return 180.0; }
};

/** Village mailbox on a post, opening and flag facing +X. */
UCLASS()
class DNI_API ADNIVillageMailbox : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIVillageMailbox() { Footprint.Size = FIntVector(1, 1, 2); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_VillageMailbox"); }
	virtual FVector StandInSize() const override { return FVector(40.0, 36.0, 124.0); }
};

// ---------------------------------------------------------------- the village's pieces, for the cave too

/** Park bench from the village, two cells long; sits looking +X. */
UCLASS()
class DNI_API ADNIDecorTownBench : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIDecorTownBench() { Footprint.Size = FIntVector(1, 2, 1); }
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Town_Bench"); }
	virtual FVector StandInSize() const override { return FVector(45.0, 150.0, 85.0); }
};

/** Flower planter box on legs, faces +X. */
UCLASS()
class DNI_API ADNIDecorTownPlanter : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Town_Planter"); }
	virtual FVector StandInSize() const override { return FVector(30.0, 90.0, 67.0); }
};

/** Village lamp post, 2.2 m, warm light. */
UCLASS()
class DNI_API ADNIDecorTownLampPost : public ADNIDecorLight
{
	GENERATED_BODY()
public:
	ADNIDecorTownLampPost();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Town_LampPost"); }
	virtual const TCHAR* GlowArtName() const override { return TEXT("SM_Town_LampPost_Glow"); }
	virtual FVector StandInSize() const override { return FVector(14.0, 14.0, 220.0); }
};

/** White picket fence, one cell; drag for a run. The art runs along Y, turned to follow the actor's forward. */
UCLASS()
class DNI_API ADNIDecorPicketFence : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Town_PicketFence"); }
	virtual float ArtYaw() const override { return 90.f; }
	virtual FVector StandInSize() const override { return FVector(100.0, 8.0, 70.0); }
};
