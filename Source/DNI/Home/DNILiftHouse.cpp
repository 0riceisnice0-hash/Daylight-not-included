#include "Home/DNILiftHouse.h"

#include "Components/StaticMeshComponent.h"
#include "Factory/DNIProduceLift.h"
#include "Player/DNIArt.h"

ADNILiftHouse::ADNILiftHouse()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	House = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("House"));
	House->SetupAttachment(Root);
	Wheel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wheel"));
	Wheel->SetupAttachment(Root);
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(House, DNIArt::Mesh(TEXT("SM_Home_LiftHouse")));
		DNIArt::SetMesh(Wheel, DNIArt::Mesh(TEXT("SM_Home_Pulley")));
	}
	House->SetMobility(EComponentMobility::Movable);
	Wheel->SetMobility(EComponentMobility::Movable);
	Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wheel->SetRelativeLocation(FVector(0.f, 0.f, 185.f));
	Wheel->SetRelativeScale3D(FVector(2.2f));
}

void ADNILiftHouse::Tick(float Dt)
{
	Super::Tick(Dt);
	float Turn = 0.f;
	if (const ADNIProduceLift* Lift = ADNIProduceLift::Get(this))
	{
		switch (Lift->GetPhase())
		{
		case EDNILiftPhase::GoingUp: Turn = 1.f; break;
		case EDNILiftPhase::ComingDown: Turn = -1.f; break;
		default: break;
		}
	}
	Angle = FMath::Fmod(Angle + Turn * 90.f * Dt, 360.f);
	Wheel->SetRelativeRotation(FRotator(Angle, 0.f, 0.f));
}
