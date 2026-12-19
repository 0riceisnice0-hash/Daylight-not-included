#include "Home/DNILiftHeadframe.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout3.h"
#include "Engine/World.h"
#include "Factory/DNIProduceLift.h"
#include "Player/DNIArt.h"

namespace
{
	UStaticMeshComponent* Make(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const TCHAR* Mesh, bool bCollide)
	{
		UStaticMeshComponent* C = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		if (!Owner->HasAnyFlags(RF_ClassDefaultObject))
	{
		DNIArt::SetMesh(C, DNIArt::Mesh(Mesh));
	}
		C->SetMobility(EComponentMobility::Movable);
		if (!bCollide)
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return C;
	}
}

ADNILiftHeadframe::ADNILiftHeadframe()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Frame = Make(this, Root, TEXT("Frame"), TEXT("SM_Home_LiftFrame"), false);
	PulleyLow = Make(this, Root, TEXT("PulleyLow"), TEXT("SM_Home_Pulley"), false);
	PulleyHigh = Make(this, Root, TEXT("PulleyHigh"), TEXT("SM_Home_Pulley"), false);
	Rope = Make(this, Root, TEXT("Rope"), TEXT("SM_Home_Rope"), false);
	Collar = Make(this, Root, TEXT("Collar"), TEXT("SM_Home_ShaftTop"), true);
	PulleyLow->SetRelativeLocation(FVector(0.f, 0.f, 300.f));
}

void ADNILiftHeadframe::BeginPlay()
{
	Super::BeginPlay();
	// Find the roof above the shaft; the collar hangs from it, and the high pulley turns inside it.
	float RoofZ = DNIHollow::HomeZoneHeight;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LiftRoof), false, this);
	// Trace beside the shaft (it is open to the yard above), so the collar hangs from the home roof's underside.
	const FVector From = GetActorLocation() + FVector(ShaftWidth * 0.5f + 60.f, 0.f, 400.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + FVector(0.f, 0.f, 9000.f), ECC_Visibility, Q))
	{
		RoofZ = Hit.ImpactPoint.Z - GetActorLocation().Z;
	}
	// The shaft is open to the lift yard above now, so there is no ceiling hole to line: hide the collar (it showed as a big grey block).
	Collar->SetVisibility(false);
	Collar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const float K = ShaftWidth / 150.f;
	Collar->SetRelativeLocation(FVector(0.f, 0.f, RoofZ));
	Collar->SetRelativeScale3D(FVector(K, K, 1.3f));
	PulleyHigh->SetRelativeLocation(FVector(0.f, 0.f, RoofZ - 70.f));
	PulleyHigh->SetRelativeScale3D(FVector(2.2f));
	const float Top = DNIHollow::ShaftTopZ + 60.f - GetActorLocation().Z;   // the rope reaches the lift-house winch
	Rope->SetRelativeLocation(FVector(0.f, 0.f, 240.f));
	Rope->SetRelativeScale3D(FVector(1.f, 1.f, FMath::Max(1.f, (Top - 240.f) / 100.f)));
}

void ADNILiftHeadframe::Tick(float Dt)
{
	Super::Tick(Dt);
	float Turn = Spin;
	if (ADNIProduceLift* Lift = ADNIProduceLift::Get(this))
	{
		switch (Lift->GetPhase())
		{
		case EDNILiftPhase::GoingUp: Turn = 1.f; break;
		case EDNILiftPhase::ComingDown: Turn = -1.f; break;
		default: break;
		}
	}
	Angle = FMath::Fmod(Angle + Turn * 140.f * Dt, 360.f);
	PulleyLow->SetRelativeRotation(FRotator(Angle, 0.f, 0.f));
	PulleyHigh->SetRelativeRotation(FRotator(Angle * 0.45f, 0.f, 0.f));
}
