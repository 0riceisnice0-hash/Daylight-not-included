#include "Factory/DNIBuildable.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "DNIBuildable"

namespace DNIFactoryArt
{
	FDNIOnLanded& OnLanded()
	{
		static FDNIOnLanded Delegate;
		return Delegate;
	}

	UStaticMesh* Mesh(const TCHAR* Name) { return DNIArt::Mesh(Name); }
	UMaterialInterface* Material(const TCHAR* Name) { return DNIArt::Material(Name); }

	void Dress(UStaticMeshComponent* Component, const TCHAR* Name, const FVector& GreySize, const FVector& GreyCentre, const TCHAR* GreyShape)
	{
		DressAny(Component, { Name }, GreySize, GreyCentre, GreyShape);
	}

	void DressFruit(UInstancedStaticMeshComponent* Component)
	{
		UStaticMesh* Art = Mesh(TEXT("SM_Tomato_Fruit"));
		DNIArt::SetMesh(Component, Art ? Art : DNIArt::Shape(TEXT("Sphere")));
		for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Ripe = Component->CreateDynamicMaterialInstance(Slot))
			{
				Ripe->SetScalarParameterValue(TEXT("Ripeness"), 1.f);
				Ripe->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.8f, 0.03f, 0.01f));
			}
		}
	}

	const TCHAR* DressAny(UStaticMeshComponent* Component, std::initializer_list<const TCHAR*> Names, const FVector& GreySize, const FVector& GreyCentre, const TCHAR* GreyShape)
	{
		for (const TCHAR* Name : Names)
		{
			if (UStaticMesh* Art = Mesh(Name))
			{
				DNIArt::SetMesh(Component, Art);
				return Name;
			}
		}
		DNIArt::SetMesh(Component, DNIArt::Shape(GreyShape));
		Component->SetRelativeLocation(Component->GetRelativeLocation() + GreyCentre);
		Component->SetRelativeScale3D(GreySize / 100.0);
		return nullptr;
	}

	FTransform FruitAt(const FVector& At, const FQuat& Tilt, double Scale)
	{
		// SM_Tomato_Fruit hangs from its origin: middle 5.1 cm below it.
		const double Middle = 5.1 * Scale;
		return FTransform(Tilt, At + FVector(0.0, 0.0, Middle) + Tilt.RotateVector(FVector(0.0, 0.0, Middle)), FVector(Scale));
	}

	UStaticMesh* BeltMesh(FName Item, bool& bOutTomatoStyle)
	{
		static TMap<FName, TPair<TWeakObjectPtr<UStaticMesh>, bool>> Cache;
		if (const TPair<TWeakObjectPtr<UStaticMesh>, bool>* Found = Cache.Find(Item); Found && Found->Key.IsValid())
		{
			bOutTomatoStyle = Found->Value;
			return Found->Key.Get();
		}
		// CROPS exports SM_<Crop>_Belt with the origin on its underside. Until then the tomato stands in for every crop.
		UStaticMesh* Art = Mesh(*FString::Printf(TEXT("SM_%s_Belt"), *Item.ToString()));
		bOutTomatoStyle = Art == nullptr;
		if (!Art)
		{
			Art = Mesh(TEXT("SM_Tomato_Fruit"));
		}
		if (!Art)
		{
			Art = DNIArt::Shape(TEXT("Sphere"));
		}
		Cache.Add(Item, { Art, bOutTomatoStyle });
		return Art;
	}

	void Play(const UObject* World, FName Sfx, const FVector& At, float Volume, float Pitch)
	{
		const FString Name = Sfx.ToString();
		if (Name.StartsWith(TEXT("S_")))
		{
			if (USoundBase* Sound = DNIArt::Sound(*Name))
			{
				UGameplayStatics::PlaySoundAtLocation(World, Sound, At, Volume, Pitch);
			}
			return;
		}
		UDNIAudioSubsystem::Sfx(World, Sfx, At, Volume, Pitch);
	}
}

ADNIBuildable::ADNIBuildable()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);
	LandingPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LandingPivot"));
	LandingPivot->SetupAttachment(Root);
	LandingPivot->SetMobility(EComponentMobility::Movable);
}

UStaticMeshComponent* ADNIBuildable::MakePart(const TCHAR* Name, USceneComponent* Parent, bool bCollides)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent ? Parent : LandingPivot.Get());
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionProfileName(bCollides ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
	Part->SetCanEverAffectNavigation(false);
	return Part;
}

FIntVector ADNIBuildable::GetGrid() const
{
	const TArray<FIntVector> Cells = UDNIGridSubsystem::CellsOf(Footprint, GetActorLocation(), GetRot());
	return Cells.Num() > 0 ? Cells[0] : DNIGrid::ToGrid(GetActorLocation());
}

TArray<FIntVector> ADNIBuildable::GetCells() const
{
	return UDNIGridSubsystem::CellsOf(Footprint, GetActorLocation(), GetRot());
}

void ADNIBuildable::BeginPlay()
{
	Super::BeginPlay();
	if (IsGhost())
	{
		SetActorTickEnabled(bGhostTicks);
		return;
	}
	if (bKeepsTicking)
	{
		SetActorTickEnabled(true);
	}
	if (UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this))
	{
		Grid->Claim(this, GetCells());
		bClaimed = true;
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
		if (UDNIGridSubsystem* Grid = bClaimed ? UDNIGridSubsystem::Get(this) : nullptr)
		{
			Grid->Release(this);
		}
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

void ADNIBuildable::OnPlaced(APawn* Player)
{
	PlayLanding();
}

void ADNIBuildable::PlayLanding()
{
	LandTime = 0.f;
	SetActorTickEnabled(true);
	DNIFactoryArt::OnLanded().Broadcast(this, GetActorLocation());
}

void ADNIBuildable::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (LandTime < 0.f)
	{
		if (IsGhost() ? !bGhostTicks : !bKeepsTicking)
		{
			SetActorTickEnabled(false);
		}
		return;
	}
	// Drops in from a hand's breadth up, squashes on touching down and springs back: 0.35 s in all.
	LandTime += DeltaTime;
	constexpr float Fall = 0.09f;
	constexpr float Total = 0.35f;
	double Z = 0.0;
	FVector Scale(1.0);
	if (LandTime < Fall)
	{
		const double T = LandTime / Fall;
		Z = 18.0 * (1.0 - T * T);
	}
	else if (LandTime < Total)
	{
		const double T = (LandTime - Fall) / (Total - Fall);
		const double Spring = FMath::Exp(-5.0 * T) * FMath::Cos(T * 14.0);
		Scale = FVector(1.0 + 0.06 * Spring, 1.0 + 0.06 * Spring, 1.0 - 0.10 * Spring);
	}
	else
	{
		LandTime = -1.f;
	}
	LandingPivot->SetRelativeLocation(FVector(0.0, 0.0, Z));
	LandingPivot->SetRelativeScale3D(Scale);
}

bool ADNIBuildable::CanPickUp(FText& Why) const
{
	// Nothing may be left standing on its deck.
	if (Footprint.bDeck)
	{
		if (const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this))
		{
			for (const FIntVector& Cell : GetCells())
			{
				if (Cell.Z == GetTopLevel() - 1)
				{
					const AActor* Above = Grid->GetAt(Cell + FIntVector(0, 0, 1));
					if (Above && Above != this)
					{
						Why = LOCTEXT("ClearTop", "Clear the top first");
						return false;
					}
				}
			}
		}
	}
	return true;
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
	int32 Version = 2;
	Ar << Version;
	if (Version >= 2)
	{
		Ar << Paid << BagUnits;
	}
	SaveContents(Ar);
}

#undef LOCTEXT_NAMESPACE
