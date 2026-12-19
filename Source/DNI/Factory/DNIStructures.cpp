#include "Factory/DNIStructures.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIGrid.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIStructures"

namespace
{
	const FLinearColor Timber(0.32f, 0.19f, 0.09f);
	const FLinearColor Plank(0.52f, 0.34f, 0.17f);
	const FLinearColor Stone(0.42f, 0.40f, 0.36f);
	const FLinearColor Brass(0.85f, 0.6f, 0.25f);

	void Tint(UStaticMeshComponent* Part, const FLinearColor& Colour)
	{
		if (UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Plain, Part);
			Paint->SetVectorParameterValue(TEXT("Color"), Colour);
			Part->SetMaterial(0, Paint);
		}
	}

	/** Grey stand-in box: size and centre in cm. */
	void Box(UStaticMeshComponent* Part, const FVector& Size, const FVector& Centre, const FLinearColor& Colour)
	{
		DNIArt::SetMesh(Part, DNIArt::Shape(TEXT("Cube")));
		Part->SetRelativeLocation(Centre);
		Part->SetRelativeScale3D(Size / 100.0);
		Tint(Part, Colour);
	}
}

// ---------------------------------------------------------------- scaffold

ADNIScaffold::ADNIScaffold()
{
	// Ticks only for the landing bounce.
	bKeepsTicking = false;
	Footprint.Size = FIntVector(1, 1, 1);
	Footprint.bDeck = true;
	Frame = MakePart(TEXT("Frame"), nullptr, false);
	Deck = MakePart(TEXT("Deck"));
	for (int32 i = 0; i < 4; ++i)
	{
		Posts.Add(MakePart(*FString::Printf(TEXT("Post%d"), i)));
	}
	Ladder = MakePart(TEXT("Ladder"), nullptr, false);
}

void ADNIScaffold::BeginPlay()
{
	UStaticMesh* Rungs = DNIFactoryArt::Mesh(TEXT("SM_Scaffold_Ladder"));
	DNIArt::SetMesh(Ladder, Rungs);
	Ladder->SetVisibility(Rungs != nullptr);
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Scaffold")))
	{
		DNIArt::SetMesh(Frame, Art);
		Frame->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Deck->SetVisibility(false);
		Deck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (UStaticMeshComponent* Post : Posts)
		{
			Post->SetVisibility(false);
			Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		Box(Deck, FVector(100.0, 100.0, 8.0), FVector(0.0, 0.0, 96.0), Plank);
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector Corner((i % 2 ? 1 : -1) * 44.0, (i / 2 ? 1 : -1) * 44.0, 46.0);
			Box(Posts[i], FVector(8.0, 8.0, 92.0), Corner, Timber);
		}
	}
	Super::BeginPlay();
}

// ---------------------------------------------------------------- platform

ADNIPlatform::ADNIPlatform()
{
	// Ticks only for the landing bounce.
	bKeepsTicking = false;
	Footprint.Size = FIntVector(2, 2, 1);
	Footprint.bDeck = true;
	Frame = MakePart(TEXT("Frame"), nullptr, false);
	Deck = MakePart(TEXT("Deck"));
	for (int32 i = 0; i < 4; ++i)
	{
		Posts.Add(MakePart(*FString::Printf(TEXT("Post%d"), i)));
	}
}

void ADNIPlatform::BeginPlay()
{
	// Standing on scaffolds (above level 0) it needs no legs: FACTORYART's deck-only piece.
	UStaticMesh* DeckOnly = GetLevel() > 0 ? DNIFactoryArt::Mesh(TEXT("SM_Platform_Deck")) : nullptr;
	if (UStaticMesh* Art = DeckOnly ? DeckOnly : DNIFactoryArt::Mesh(TEXT("SM_Platform")))
	{
		DNIArt::SetMesh(Frame, Art);
		Frame->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Deck->SetVisibility(false);
		Deck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (UStaticMeshComponent* Post : Posts)
		{
			Post->SetVisibility(false);
			Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		Box(Deck, FVector(200.0, 200.0, 10.0), FVector(0.0, 0.0, 95.0), Plank);
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector Corner((i % 2 ? 1 : -1) * 92.0, (i / 2 ? 1 : -1) * 92.0, 45.0);
			Box(Posts[i], FVector(12.0, 12.0, 90.0), Corner, Timber);
		}
	}
	Super::BeginPlay();
}

// ---------------------------------------------------------------- stairs

ADNIStairs::ADNIStairs()
{
	// Ticks only for the landing bounce.
	bKeepsTicking = false;
	Footprint.Size = FIntVector(2, 1, 1);
	Whole = MakePart(TEXT("Whole"));
	for (int32 i = 0; i < 5; ++i)
	{
		Steps.Add(MakePart(*FString::Printf(TEXT("Step%d"), i)));
	}
}

void ADNIStairs::BeginPlay()
{
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Stairs")))
	{
		DNIArt::SetMesh(Whole, Art);
		for (UStaticMeshComponent* Step : Steps)
		{
			Step->SetVisibility(false);
			Step->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		Whole->SetVisibility(false);
		Whole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// Five treads of 20 cm, each a solid block down to the floor: walkable with the normal step height.
		for (int32 i = 0; i < 5; ++i)
		{
			const double Top = 20.0 * (i + 1);
			Box(Steps[i], FVector(40.0, 90.0, Top), FVector(-80.0 + 40.0 * i, 0.0, Top * 0.5), i % 2 ? Plank : Timber);
		}
	}
	Super::BeginPlay();
}

// ---------------------------------------------------------------- decor

ADNIDecor::ADNIDecor()
{
	// Ticks only for the landing bounce.
	bKeepsTicking = false;
	Art = MakePart(TEXT("Art"));
	GlowArt = MakePart(TEXT("GlowArt"), nullptr, false);
	GlowArt->SetCastShadow(false);
}

UStaticMeshComponent* ADNIDecor::Shape(int32 Index, const TCHAR* Engine, const FVector& Size, const FVector& Centre, const FLinearColor& Colour, bool bCollides)
{
	while (Bits.Num() <= Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetupAttachment(LandingPivot);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCanEverAffectNavigation(false);
		Part->RegisterComponent();
		Bits.Add(Part);
	}
	UStaticMeshComponent* Part = Bits[Index];
	Part->SetCollisionProfileName(bCollides ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
	DNIArt::SetMesh(Part, DNIArt::Shape(Engine));
	Part->SetRelativeLocation(Centre);
	Part->SetRelativeScale3D(Size / 100.0);
	Tint(Part, Colour);
	return Part;
}

void ADNIDecor::BeginPlay()
{
	UStaticMesh* Glowing = GlowArtName() ? DNIFactoryArt::Mesh(GlowArtName()) : nullptr;
	const FVector Offset = HookHeight() > 0.0 ? FVector(0.0, 0.0, HookHeight()) + ArtOffset() : ArtOffset();
	Art->SetRelativeLocationAndRotation(Offset, FRotator(0.0, ArtYaw(), 0.0));
	GlowArt->SetRelativeLocationAndRotation(Offset, FRotator(0.0, ArtYaw(), 0.0));
	if (HookHeight() > 0.0)
	{
		// The pole stands at the back of the cell; the arm reaches over to the hook.
		AddPole(20, FVector(-35.0, 0.0, 0.0), HookHeight() + 8.0);
		Shape(21, TEXT("Cube"), FVector(40.0, 5.0, 5.0), FVector(-17.0, 0.0, HookHeight() + 4.0), FLinearColor(0.32f, 0.19f, 0.09f), false);
	}
	if (UStaticMesh* Mesh = DNIFactoryArt::Mesh(ArtName()))
	{
		DNIArt::SetMesh(Art, Mesh);
		DNIArt::SetMesh(GlowArt, Glowing);
		GlowArt->SetVisibility(Glowing != nullptr);
	}
	else
	{
		Art->SetVisibility(false);
		Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GlowArt->SetVisibility(false);
		BuildStandIn();
	}
	Super::BeginPlay();
}

void ADNIDecor::BuildStandIn()
{
	const FVector Size = StandInSize();
	const FVector Foot = HookHeight() > 0.0 ? FVector(0.0, 0.0, HookHeight() - Size.Z) + ArtOffset() : ArtOffset();
	Shape(0, TEXT("Cube"), Size, Foot + FVector(0.0, 0.0, Size.Z * 0.5), FLinearColor(0.5f, 0.42f, 0.3f));
}

void ADNIDecor::AddPole(int32 Index, const FVector& Foot, double Height)
{
	Shape(Index, TEXT("Cylinder"), FVector(7.0, 7.0, Height), Foot + FVector(0.0, 0.0, Height * 0.5), FLinearColor(0.32f, 0.19f, 0.09f));
}

ADNIDecorLight::ADNIDecorLight()
{
	// Animates all the time.
	bKeepsTicking = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(LandingPivot);
	Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	Glow->SetCastShadows(false);
	SetLight(FVector(0.0, 0.0, 135.0), 1800.f, 650.f);
	// Light for the eyes only. The beam solver never sees it, so it grows nothing.
}

void ADNIDecorLight::SetLight(const FVector& At, float Intensity, float Radius)
{
	Bright = Intensity;
	Glow->SetRelativeLocation(At);
	Glow->SetIntensity(Intensity);
	Glow->SetAttenuationRadius(Radius);
}

void ADNIDecorLight::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// A slow candle breath, never a strobe.
	Flicker += DeltaTime;
	const float Breath = 0.92f + 0.05f * FMath::Sin(Flicker * 2.1f) + 0.03f * FMath::Sin(Flicker * 5.3f + 1.f);
	Glow->SetIntensity(Bright * Breath);
}

ADNIDecorLantern::ADNIDecorLantern()
{
	SetLight(FVector(0.0, 0.0, 135.0), 1800.f, 650.f);
}

void ADNIDecorLantern::BuildStandIn()
{
	Shape(0, TEXT("Cylinder"), FVector(7.0, 7.0, 120.0), FVector(0.0, 0.0, 60.0), Timber);
	Shape(1, TEXT("Cube"), FVector(22.0, 22.0, 26.0), FVector(0.0, 0.0, 133.0), Brass, false);
	Shape(2, TEXT("Cube"), FVector(30.0, 30.0, 4.0), FVector(0.0, 0.0, 148.0), Timber, false);
}

ADNISign::ADNISign()
{
	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Text->SetupAttachment(LandingPivot);
	Text->SetRelativeLocation(FVector(-5.0, 0.0, 112.0));
	Text->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
	Text->SetHorizontalAlignment(EHTA_Center);
	Text->SetVerticalAlignment(EVRTA_TextCenter);
	Text->SetWorldSize(13.f);
	Text->SetTextRenderColor(FColor(255, 238, 200));
}

namespace
{
	FText SignLabel(int32 Index)
	{
		static const FText Labels[] = {
			LOCTEXT("Farm", "The Farm"), LOCTEXT("Tomatoes", "Tomatoes"), LOCTEXT("Carrots", "Carrots"), LOCTEXT("Strawberries", "Strawberries"),
			LOCTEXT("Chilies", "Chilies"), LOCTEXT("Pumpkins", "Pumpkins"), LOCTEXT("Glowcaps", "Glowcaps"), LOCTEXT("ToMarket", "To market"),
			LOCTEXT("Storage", "Storage"), LOCTEXT("MindBeam", "Mind the beam"), LOCTEXT("Home", "Home"), LOCTEXT("Welcome", "Welcome"),
		};
		return Labels[((Index % UE_ARRAY_COUNT(Labels)) + UE_ARRAY_COUNT(Labels)) % UE_ARRAY_COUNT(Labels)];
	}
}

void ADNISign::BeginPlay()
{
	Super::BeginPlay();
	ShowLabel();
}

void ADNISign::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(8.0, 8.0, 100.0), FVector(0.0, 0.0, 50.0), Timber);
	Shape(1, TEXT("Cube"), FVector(6.0, 80.0, 34.0), FVector(0.0, 0.0, 112.0), Plank);
}

FText ADNISign::GetLabel() const
{
	return SignLabel(Label);
}

void ADNISign::ShowLabel()
{
	Text->SetText(GetLabel());
}

FText ADNISign::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return LOCTEXT("Relabel", "Change the label");
}

void ADNISign::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	++Label;
	ShowLabel();
	DNIFactoryArt::Play(this, TEXT("UI.Click"), GetActorLocation());
}

void ADNISign::SaveContents(FArchive& Ar)
{
	Ar << Label;
	if (Ar.IsLoading())
	{
		ShowLabel();
	}
}

void ADNIFlowerPot::BuildStandIn()
{
	Shape(0, TEXT("Cylinder"), FVector(40.0, 40.0, 34.0), FVector(0.0, 0.0, 17.0), FLinearColor(0.55f, 0.24f, 0.12f));
	Shape(1, TEXT("Sphere"), FVector(26.0, 26.0, 22.0), FVector(-6.0, 4.0, 42.0), FLinearColor(0.85f, 0.25f, 0.45f), false);
	Shape(2, TEXT("Sphere"), FVector(22.0, 22.0, 20.0), FVector(8.0, -6.0, 44.0), FLinearColor(0.95f, 0.8f, 0.25f), false);
	Shape(3, TEXT("Sphere"), FVector(36.0, 36.0, 18.0), FVector(0.0, 0.0, 36.0), FLinearColor(0.2f, 0.45f, 0.15f), false);
}

ADNIBench::ADNIBench()
{
	Footprint.Size = FIntVector(1, 2, 1);
}

void ADNIBench::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(46.0, 180.0, 8.0), FVector(0.0, 0.0, 44.0), Plank);
	Shape(1, TEXT("Cube"), FVector(8.0, 180.0, 40.0), FVector(-22.0, 0.0, 72.0), Plank);
	Shape(2, TEXT("Cube"), FVector(40.0, 8.0, 40.0), FVector(0.0, -80.0, 20.0), Timber);
	Shape(3, TEXT("Cube"), FVector(40.0, 8.0, 40.0), FVector(0.0, 80.0, 20.0), Timber);
}

ADNIFence::ADNIFence()
{
	Cross = MakePart(TEXT("Cross"));
	Cross->SetVisibility(false);
	Cross->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADNIFence::BeginPlay()
{
	Super::BeginPlay();
	OnNeighbourChanged();
}

void ADNIFence::OnNeighbourChanged()
{
	UStaticMesh* Straight = DNIFactoryArt::Mesh(TEXT("SM_Decor_FenceStraight"));
	UStaticMesh* Corner = DNIFactoryArt::Mesh(TEXT("SM_Decor_FenceCorner"));
	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
	if (!Straight || !Grid || IsGhost())
	{
		return;
	}
	// Which world sides have a fence: +X, +Y, -X, -Y.
	bool bSide[4] = { false, false, false, false };
	int32 Count = 0;
	for (int32 Rot = 0; Rot < 4; ++Rot)
	{
		const FIntPoint Step = DNIGrid::Step(Rot);
		const ADNIFence* Next = Grid->FindAt<ADNIFence>(GetGrid() + FIntVector(Step.X, Step.Y, 0));
		bSide[Rot] = Next && Next != this && !Next->IsGhost();
		Count += bSide[Rot];
	}
	const auto Show = [](UStaticMeshComponent* Part, UStaticMesh* Mesh, double WorldYaw)
	{
		DNIArt::SetMesh(Part, Mesh);
		Part->SetVisibility(true);
		Part->SetWorldRotation(FRotator(0.0, WorldYaw, 0.0));
	};
	Cross->SetVisibility(false);
	Cross->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const bool bX = bSide[0] || bSide[2];
	const bool bY = bSide[1] || bSide[3];
	if (Count == 2 && bX && bY && Corner)
	{
		// The corner's rails run to its +X and +Y; turn it so they meet the two neighbours.
		const int32 First = bSide[0] && bSide[1] ? 0 : bSide[1] && bSide[2] ? 1 : bSide[2] && bSide[3] ? 2 : 3;
		Show(Art, Corner, 90.0 * First);
	}
	else if (bX && bY)
	{
		// A T or a crossing: one run each way.
		Show(Art, Straight, 0.0);
		Show(Cross, Straight, 90.0);
		Cross->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else if (bX || bY)
	{
		Show(Art, Straight, bX ? 0.0 : 90.0);
	}
	else
	{
		Show(Art, Straight, GetActorRotation().Yaw);
	}
}

void ADNIFence::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(9.0, 9.0, 90.0), FVector(-45.0, 0.0, 45.0), Timber);
	Shape(1, TEXT("Cube"), FVector(100.0, 5.0, 9.0), FVector(0.0, 0.0, 72.0), Plank);
	Shape(2, TEXT("Cube"), FVector(100.0, 5.0, 9.0), FVector(0.0, 0.0, 38.0), Plank);
}

void ADNIPathTile::BuildStandIn()
{
	// Low enough to walk over without a step.
	Shape(0, TEXT("Cube"), FVector(92.0, 92.0, 3.0), FVector(0.0, 0.0, 1.5), Stone);
}

ADNIRug::ADNIRug()
{
	Footprint.Size = FIntVector(1, 1, 1);      // FACTORYART's SM_Decor_Rug is 92 x 92; lay several for a bigger rug
}

void ADNIRug::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(92.0, 92.0, 1.5), FVector(0.0, 0.0, 0.75), FLinearColor(0.55f, 0.16f, 0.12f), false);
	Shape(1, TEXT("Cube"), FVector(72.0, 72.0, 1.6), FVector(0.0, 0.0, 0.8), FLinearColor(0.85f, 0.6f, 0.3f), false);
}

// ---------------------------------------------------------------- wave 2 decor

void ADNICompostBin::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(90.0, 90.0, 70.0), FVector(0.0, 0.0, 35.0), Plank);
	Shape(1, TEXT("Cube"), FVector(80.0, 80.0, 4.0), FVector(0.0, 0.0, 66.0), FLinearColor(0.2f, 0.12f, 0.06f), false);
}

FVector ADNIRainBarrel::GetTapLocation() const
{
	if (Art && Art->GetStaticMesh() && Art->DoesSocketExist(TEXT("Tap")))
	{
		return Art->GetSocketLocation(TEXT("Tap"));
	}
	return GetActorTransform().TransformPosition(FVector(45.0, 0.0, 20.0));
}

void ADNIRainBarrel::BuildStandIn()
{
	Shape(0, TEXT("Cylinder"), FVector(70.0, 70.0, 90.0), FVector(0.0, 0.0, 45.0), Plank);
	Shape(1, TEXT("Cube"), FVector(14.0, 6.0, 6.0), FVector(40.0, 0.0, 20.0), Brass, false);
}

ADNITrellis::ADNITrellis()
{
	Footprint.Size = FIntVector(1, 1, 2);
}

void ADNITrellis::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(8.0, 100.0, 150.0), FVector(0.0, 0.0, 75.0), FLinearColor(0.45f, 0.3f, 0.15f));
	Shape(1, TEXT("Sphere"), FVector(14.0, 60.0, 50.0), FVector(4.0, 10.0, 60.0), FLinearColor(0.2f, 0.45f, 0.15f), false);
}

ADNIHangingLantern::ADNIHangingLantern()
{
	Footprint.Size = FIntVector(1, 1, 2);
	SetLight(FVector(0.0, 0.0, HookZ - 25.0), 1600.f, 600.f);
}

void ADNIHangingLantern::BeginPlay()
{
	Super::BeginPlay();
	// The art is only the lantern, hung from its hook; the pole and arm are simple timber.
	Art->SetRelativeLocation(FVector(0.0, 0.0, HookZ));
	GlowArt->SetRelativeLocation(FVector(0.0, 0.0, HookZ));
	Shape(10, TEXT("Cylinder"), FVector(8.0, 8.0, HookZ + 10.0), FVector(-30.0, 0.0, (HookZ + 10.0) * 0.5), Timber);
	Shape(11, TEXT("Cube"), FVector(40.0, 5.0, 5.0), FVector(-12.0, 0.0, HookZ + 6.0), Timber, false);
}

void ADNIHangingLantern::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(18.0, 18.0, 24.0), FVector(0.0, 0.0, HookZ - 26.0), Brass, false);
}

ADNISignpost::ADNISignpost()
{
	Footprint.Size = FIntVector(1, 1, 2);
}

void ADNISignpost::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(9.0, 9.0, 128.0), FVector(0.0, 0.0, 64.0), Timber);
	Shape(1, TEXT("Cube"), FVector(4.0, 60.0, 16.0), FVector(6.0, 0.0, 112.0), Plank, false);
	Shape(2, TEXT("Cube"), FVector(4.0, 56.0, 16.0), FVector(6.0, 0.0, 90.0), Plank, false);
}

namespace
{
	const TCHAR* const FarmNames[] = { TEXT("Sunny Hollow"), TEXT("Second-Hand Sun Farm"), TEXT("The Bright Burrow"), TEXT("Daylight Acres"),
		TEXT("Under the Village"), TEXT("Mirror Meadow") };
}

ADNIFarmSign::ADNIFarmSign()
{
	Footprint.Size = FIntVector(1, 1, 2);
	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("FarmName"));
	Text->SetupAttachment(LandingPivot);
	// FACTORYART: cream label board 76 x 22, centre (8.6, 0, 122), facing +X.
	Text->SetRelativeLocation(FVector(9.8, 0.0, 122.0));
	Text->SetHorizontalAlignment(EHTA_Center);
	Text->SetVerticalAlignment(EVRTA_TextCenter);
	Text->SetWorldSize(9.f);
	Text->SetTextRenderColor(FColor(70, 40, 20));
}

FDNIFarmSignNameRequested& ADNIFarmSign::OnNameRequested()
{
	static FDNIFarmSignNameRequested Delegate;
	return Delegate;
}

void ADNIFarmSign::BeginPlay()
{
	Super::BeginPlay();
	ShowName();
}

void ADNIFarmSign::BuildStandIn()
{
	Shape(0, TEXT("Cube"), FVector(8.0, 8.0, 148.0), FVector(0.0, -48.0, 74.0), Timber);
	Shape(1, TEXT("Cube"), FVector(8.0, 8.0, 148.0), FVector(0.0, 48.0, 74.0), Timber);
	Shape(2, TEXT("Cube"), FVector(4.0, 76.0, 22.0), FVector(8.0, 0.0, 122.0), FLinearColor(0.9f, 0.84f, 0.68f), false);
}

void ADNIFarmSign::SetFarmName(const FString& Name)
{
	FarmName = Name.TrimStartAndEnd().Left(24);
	ShowName();
}

void ADNIFarmSign::ShowName()
{
	Text->SetText(FText::FromString(FarmName.IsEmpty() ? FString(FarmNames[0]) : FarmName));
}

FText ADNIFarmSign::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return LOCTEXT("NameFarm", "Name your farm");
}

void ADNIFarmSign::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	DNIFactoryArt::Play(this, TEXT("UI.Click"), GetActorLocation());
	if (OnNameRequested().IsBound())
	{
		OnNameRequested().Broadcast(this);
		return;
	}
	Suggestion = (Suggestion + 1) % UE_ARRAY_COUNT(FarmNames);
	SetFarmName(FarmNames[Suggestion]);
}

void ADNIFarmSign::SaveContents(FArchive& Ar)
{
	Ar << FarmName << Suggestion;
	if (Ar.IsLoading())
	{
		FarmName = FarmName.Left(24);
		ShowName();
	}
}

ADNICatBed* ADNICatBed::FindNearest(const UObject* WorldContext, const FVector& From, double MaxDistance)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	ADNICatBed* Best = nullptr;
	double BestDistance = MaxDistance * MaxDistance;
	for (TActorIterator<ADNICatBed> It(World); World && It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), From);
		if (!It->IsGhost() && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	return Best;
}

void ADNICatBed::BuildStandIn()
{
	Shape(0, TEXT("Cylinder"), FVector(70.0, 70.0, 10.0), FVector(0.0, 0.0, 5.0), Plank);
	Shape(1, TEXT("Cylinder"), FVector(56.0, 56.0, 8.0), FVector(0.0, 0.0, 11.0), FLinearColor(0.75f, 0.35f, 0.3f), false);
}

ADNIBeltLamp::ADNIBeltLamp()
{
	// FACTORYART: the post stands near the cell's +Y edge, the bulb at about (0, 24, 70).
	SetLight(FVector(0.0, 24.0, 70.0), 900.f, 420.f);
}

void ADNIBeltLamp::BuildStandIn()
{
	Shape(0, TEXT("Cylinder"), FVector(6.0, 6.0, 70.0), FVector(0.0, 40.0, 35.0), Timber);
	Shape(1, TEXT("Cube"), FVector(12.0, 12.0, 12.0), FVector(0.0, 24.0, 70.0), Brass, false);
}

// ---------------------------------------------------------------- wave 4 and 5

ADNIWallClock::ADNIWallClock()
{
	// Animates all the time.
	bKeepsTicking = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 0.5f;
	Footprint.Size = FIntVector(1, 1, 2);
	Hand = MakePart(TEXT("Hand"), nullptr, false);
}

void ADNIWallClock::BeginPlay()
{
	Super::BeginPlay();
	// One thin hand from the face's centre (FACTORYART: hands pivot 4 cm in front of the origin).
	DNIArt::SetMesh(Hand, DNIArt::Shape(TEXT("Cube")));
	Hand->SetRelativeScale3D(FVector(0.01, 0.015, 0.1));
	Tint(Hand, FLinearColor(0.08f, 0.06f, 0.05f));
}

void ADNIWallClock::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Real minutes go round once an hour of play; cosy, not a timer.
	const double Turn = FMath::Fmod(GetWorld()->GetTimeSeconds() / 3600.0, 1.0) * 360.0;
	const FVector Centre = ArtOffset() + FVector(-6.0, 0.0, 0.0);
	const FQuat Spin(FVector(-1.0, 0.0, 0.0), FMath::DegreesToRadians(Turn));
	Hand->SetRelativeLocationAndRotation(Centre + Spin.RotateVector(FVector(0.0, 0.0, 5.0)), Spin);
}

void ADNIBunting::BeginPlay()
{
	Super::BeginPlay();
	AddPole(20, FVector(0.0, -100.0, 0.0), 185.0);
	AddPole(21, FVector(0.0, 100.0, 0.0), 185.0);
}

void ADNIBunting::BuildStandIn()
{
	// A string of little flags from pole to pole.
	for (int32 i = 0; i < 9; ++i)
	{
		const double Y = -80.0 + 20.0 * i;
		const double Sag = 14.0 * (1.0 - FMath::Square(Y / 100.0));
		const FLinearColor Colour = i % 3 == 0 ? FLinearColor(0.85f, 0.2f, 0.15f) : i % 3 == 1 ? FLinearColor(0.95f, 0.8f, 0.25f) : FLinearColor(0.25f, 0.55f, 0.85f);
		Shape(i, TEXT("Cube"), FVector(2.0, 14.0, 16.0), FVector(0.0, Y, 165.0 - Sag), Colour, false);
	}
}

ADNIDecorTownLampPost::ADNIDecorTownLampPost()
{
	Footprint.Size = FIntVector(1, 1, 3);
	SetLight(FVector(0.0, 0.0, 202.0), 2200.f, 800.f);
}

#undef LOCTEXT_NAMESPACE
