#include "Factory/DNIFoundation.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Player/DNIArt.h"

ADNIFoundation::ADNIFoundation()
{
	Deck = MakePart(TEXT("Deck"));
	Strip = MakePart(TEXT("Strip"), nullptr, false);
	Strip->SetCastShadow(false);
	for (TObjectPtr<UInstancedStaticMeshComponent>* Part : { &Legs, &Feet })
	{
		*Part = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Part == &Legs ? TEXT("Legs") : TEXT("Feet"));
		(*Part)->SetupAttachment(Root);
		(*Part)->SetMobility(EComponentMobility::Movable);
		(*Part)->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		(*Part)->SetCanEverAffectNavigation(false);
	}
}

void ADNIFoundation::BeginPlay()
{
	DNIFactoryArt::Dress(Deck, TEXT("SM_Fac_Deck"), FVector(199.0, 199.0, 14.0), FVector(0.0, 0.0, -7.0));
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Fac_DeckStrip")))
	{
		Strip->SetStaticMesh(Art);
	}
	if (UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>(); Build && !IsGhost())
	{
		Build->AddDeck(this);
	}
	FitLegs();
	SetPower(0.f);
	Super::BeginPlay();
}

void ADNIFoundation::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>())
	{
		Build->RemoveDeck(this);
	}
	Super::EndPlay(Reason);
}

void ADNIFoundation::FitLegs()
{
	constexpr double Corner = 84.0;
	constexpr double Under = 14.0;       // deck thickness
	constexpr double LegMesh = 100.0;    // SM_Fac_Leg hangs 100 cm down from its origin
	UStaticMesh* LegArt = DNIFactoryArt::Mesh(TEXT("SM_Fac_Leg"));
	UStaticMesh* FootArt = DNIFactoryArt::Mesh(TEXT("SM_Fac_Foot"));
	Legs->SetStaticMesh(LegArt ? LegArt : DNIArt::Shape(TEXT("Cylinder")));
	Feet->SetStaticMesh(FootArt ? FootArt : DNIArt::Shape(TEXT("Cylinder")));
	Legs->ClearInstances();
	Feet->ClearInstances();

	const FVector Top = GetActorLocation();
	for (const FVector2D& Sign : { FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
	{
		const FVector Local(Sign.X * Corner, Sign.Y * Corner, -Under);
		const FVector From = Top + Local + FVector(0.0, 0.0, Under - 1.0);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNILegs), true, this);
		const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, From, From - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		const double Length = FMath::Max(2.0, bHit ? Top.Z - Under - Hit.ImpactPoint.Z : 30.0);
		if (LegArt)
		{
			Legs->AddInstance(FTransform(FQuat::Identity, Local, FVector(1.0, 1.0, Length / LegMesh)));
		}
		else
		{
			Legs->AddInstance(FTransform(FQuat::Identity, Local - FVector(0.0, 0.0, Length * 0.5), FVector(0.12, 0.12, Length / 100.0)));
		}
		const FVector Foot = Local - FVector(0.0, 0.0, Length);
		const FVector Normal = bHit ? FVector(Hit.ImpactNormal) : FVector::UpVector;
		// The foot sits flat on sloping ground, the leg stays upright.
		const FQuat Lean = FQuat::FindBetweenNormals(FVector::UpVector, Normal.Z > 0.6 ? Normal : FVector::UpVector);
		Feet->AddInstance(FootArt ? FTransform(Lean, Foot) : FTransform(Lean, Foot + FVector(0.0, 0.0, 1.5), FVector(0.26, 0.26, 0.04)));
	}
}

void ADNIFoundation::SetPower(float Power)
{
	if (!FMath::IsNearlyEqual(Power, ShownPower, 0.02f))
	{
		ShownPower = Power;
		Strip->SetCustomPrimitiveDataFloat(0, Power);
	}
}
