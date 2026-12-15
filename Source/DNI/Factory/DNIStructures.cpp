#include "Factory/DNIStructures.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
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
		Part->SetStaticMesh(DNIArt::Shape(TEXT("Cube")));
		Part->SetRelativeLocation(Centre);
		Part->SetRelativeScale3D(Size / 100.0);
		Tint(Part, Colour);
	}
}

// ---------------------------------------------------------------- scaffold

ADNIScaffold::ADNIScaffold()
{
	Footprint.Size = FIntVector(1, 1, 1);
	Footprint.bDeck = true;
	Frame = MakePart(TEXT("Frame"), nullptr, false);
	Deck = MakePart(TEXT("Deck"));
	for (int32 i = 0; i < 4; ++i)
	{
		Posts.Add(MakePart(*FString::Printf(TEXT("Post%d"), i)));
	}
}

void ADNIScaffold::BeginPlay()
{
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Scaffold")))
	{
		Frame->SetStaticMesh(Art);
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
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Platform")))
	{
		Frame->SetStaticMesh(Art);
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
		Whole->SetStaticMesh(Art);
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
	Art = MakePart(TEXT("Art"));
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
	Part->SetStaticMesh(DNIArt::Shape(Engine));
	Part->SetRelativeLocation(Centre);
	Part->SetRelativeScale3D(Size / 100.0);
	Tint(Part, Colour);
	return Part;
}

void ADNIDecor::BeginPlay()
{
	if (UStaticMesh* Mesh = DNIFactoryArt::Mesh(ArtName()))
	{
		Art->SetStaticMesh(Mesh);
	}
	else
	{
		Art->SetVisibility(false);
		Art->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BuildStandIn();
	}
	Super::BeginPlay();
}

ADNIDecorLantern::ADNIDecorLantern()
{
	PrimaryActorTick.bStartWithTickEnabled = true;
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(LandingPivot);
	Glow->SetRelativeLocation(FVector(0.0, 0.0, 135.0));
	Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	Glow->SetIntensity(1800.f);
	Glow->SetAttenuationRadius(650.f);
	Glow->SetCastShadows(false);
	// Light for the eyes only. The beam solver never sees it, so it grows nothing.
}

void ADNIDecorLantern::BuildStandIn()
{
	Shape(0, TEXT("Cylinder"), FVector(7.0, 7.0, 120.0), FVector(0.0, 0.0, 60.0), Timber);
	Shape(1, TEXT("Cube"), FVector(22.0, 22.0, 26.0), FVector(0.0, 0.0, 133.0), Brass, false);
	Shape(2, TEXT("Cube"), FVector(30.0, 30.0, 4.0), FVector(0.0, 0.0, 148.0), Timber, false);
}

void ADNIDecorLantern::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// A slow candle breath, never a strobe.
	Flicker += DeltaTime;
	const float Breath = 0.92f + 0.05f * FMath::Sin(Flicker * 2.1f) + 0.03f * FMath::Sin(Flicker * 5.3f + 1.f);
	Glow->SetIntensity(1800.f * Breath);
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

#undef LOCTEXT_NAMESPACE
