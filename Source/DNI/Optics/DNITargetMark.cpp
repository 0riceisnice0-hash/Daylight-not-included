#include "Optics/DNITargetMark.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DNIArt.h"

ADNITargetMark::ADNITargetMark()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Stake = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stake"));
	Stake->SetupAttachment(RootComponent);
	Cloth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cloth"));
	Cloth->SetupAttachment(RootComponent);
	for (UStaticMeshComponent* Part : { Stake.Get(), Cloth.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	}
}

void ADNITargetMark::BeginPlay()
{
	Super::BeginPlay();
	// Meshes set here, not in the constructor (DNIArt::SetMesh on a CDO trips the KnownStaticMesh ensure).
	// A 1.1 m pale timber stake, 4 cm thick, 20 cm in the ground; a strip of faded red cloth tied near the top.
	DNIArt::SetMesh(Stake, DNIArt::Shape(TEXT("Cube")));
	Stake->SetRelativeScale3D(FVector(0.04, 0.04, 1.1));
	Stake->SetRelativeLocation(FVector(0.0, 0.0, 35.0));
	DNIArt::SetMesh(Cloth, DNIArt::Shape(TEXT("Cube")));
	// 30 x 1 x 12 cm, tied to the stake just below its top and blowing off to one side.
	Cloth->SetRelativeScale3D(FVector(0.30, 0.01, 0.12));
	Cloth->SetRelativeLocation(FVector(17.0, 0.0, 80.0));
	const auto Paint = [this](UStaticMeshComponent* Part, const FLinearColor& Colour)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Base, this);
			Mat->SetVectorParameterValue(TEXT("Color"), Colour);
			Part->SetMaterial(0, Mat);
		}
	};
	Paint(Stake, FLinearColor(0.42f, 0.36f, 0.27f));
	Paint(Cloth, FLinearColor(0.45f, 0.08f, 0.06f));
}
