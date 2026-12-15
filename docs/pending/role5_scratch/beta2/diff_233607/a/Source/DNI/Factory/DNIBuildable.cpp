#include "Factory/DNIBuildable.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"
#include "Sound/SoundBase.h"

namespace DNIFactoryArt
{
	UStaticMesh* Mesh(const TCHAR* Name) { return DNIArt::Mesh(Name); }
	UMaterialInterface* Material(const TCHAR* Name) { return DNIArt::Material(Name); }

	void Dress(UStaticMeshComponent* Component, const TCHAR* Name, const FVector& GreySize, const FVector& GreyCentre, const TCHAR* GreyShape)
	{
		if (UStaticMesh* Art = Mesh(Name))
		{
			Component->SetStaticMesh(Art);
			return;
		}
		Component->SetStaticMesh(DNIArt::Shape(GreyShape));
		Component->SetRelativeLocation(Component->GetRelativeLocation() + GreyCentre);
		Component->SetRelativeScale3D(GreySize / 100.0);
	}

	FTransform FruitAt(const FVector& At, const FQuat& Tilt, double Scale)
	{
		// SM_Tomato_Fruit hangs from its origin: middle 5.1 cm below it.
		const double Middle = 5.1 * Scale;
		return FTransform(Tilt, At + FVector(0.0, 0.0, Middle) + Tilt.RotateVector(FVector(0.0, 0.0, Middle)), FVector(Scale));
	}

	void DressFruit(UInstancedStaticMeshComponent* Component)
	{
		UStaticMesh* Art = Mesh(TEXT("SM_Tomato_Fruit"));
		Component->SetStaticMesh(Art ? Art : DNIArt::Shape(TEXT("Sphere")));
		for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
		{
			// The shared tomato material goes from green to red; everything that travels is ripe.
			if (UMaterialInstanceDynamic* Ripe = Component->CreateDynamicMaterialInstance(Slot))
			{
				Ripe->SetScalarParameterValue(TEXT("Ripeness"), 1.f);
				Ripe->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.8f, 0.03f, 0.01f));
			}
		}
	}

	void Play(const UObject* World, const TCHAR* Name, const FVector& At, float Volume, float Pitch)
	{
		const FString Path = FString::Printf(TEXT("/Game/Sounds/%s.%s"), Name, Name);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UGameplayStatics::PlaySoundAtLocation(World, Sound, At, Volume, Pitch);
		}
	}
}

ADNIBuildable::ADNIBuildable()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);
}

UStaticMeshComponent* ADNIBuildable::MakePart(const TCHAR* Name, USceneComponent* Parent, bool bCollides)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent ? Parent : Root.Get());
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionProfileName(bCollides ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
	Part->SetCanEverAffectNavigation(false);
	return Part;
}

void ADNIBuildable::BeginPlay()
{
	Super::BeginPlay();
	if (IsGhost())
	{
		return;
	}
	if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
	{
		Factory->Add(this);
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RequestSolve();
	}
}

void ADNIBuildable::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost())
	{
		if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
		{
			Factory->Remove(this);
		}
		if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
		{
			Optics->RequestSolve();
		}
	}
	Super::EndPlay(Reason);
}

FText ADNIBuildable::GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	return Build ? Build->GetPickUpHint(this, Player) : FText::GetEmpty();
}

void ADNIBuildable::AltInteract(APawn* Player, UPrimitiveComponent* Part)
{
	if (UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>())
	{
		Build->PickUp(this, Player);
	}
}

void ADNIBuildable::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
}
