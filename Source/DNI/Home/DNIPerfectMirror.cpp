#include "Home/DNIPerfectMirror.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/DNILayout3.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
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

ADNIPerfectMirror::ADNIPerfectMirror()
{
	PrimaryActorTick.bCanEverTick = true;
	// Everything follows WORLD's header, never a hard-coded copy.
	OutDirection = DNIHollow::SunDirection;
	GroundZ = DNIHollow::SurfaceZ;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Stand = Make(this, Root, TEXT("Stand"), TEXT("SM_Home_PerfectMirror_Stand"), true);
	Panel = Make(this, Root, TEXT("Panel"), TEXT("SM_Home_PerfectMirror_Panel"), true);
	Glint = Make(this, Root, TEXT("Glint"), TEXT("SM_Home_MirrorGlint"), false);
	Glint->SetCastShadow(false);
	Ground = Make(this, Root, TEXT("Ground"), TEXT("SM_Home_Outside_Ground"), true);
	Mound = Make(this, Root, TEXT("Mound"), TEXT("SM_Home_Outside_Ground"), true);
	Town = Make(this, Root, TEXT("Town"), TEXT("SM_Home_Outside_Town"), false);
	Sky = Make(this, Root, TEXT("Sky"), TEXT("SM_Home_Outside_Sky"), false);
	Sky->SetCastShadow(false);
	Layout();
}

void ADNIPerfectMirror::SetSun(const FVector& NewSunTravel)
{
	SunTravel = NewSunTravel.GetSafeNormal();
	Layout();
}

void ADNIPerfectMirror::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Layout();
}

void ADNIPerfectMirror::Layout()
{
	const float PivotZ = 300.f;
	const float Down = GetActorLocation().Z - GroundZ;                // glass centre above the plateau
	const float StandScale = FMath::Max(0.6f, (Down > 100.f ? Down : PivotZ) / PivotZ);
	Stand->SetRelativeLocation(FVector(0.f, 0.f, -PivotZ * StandScale));
	// Beta 3 (CAVE): the user found it "fucking massive" (9 m of glass filling the daylight mouth). The glass is now about 4 m across,
	// so the mouth and the sky round it still read; the stand narrows with it. The beam's start (the sun source) does not move.
	const float Size = 0.45f;
	Stand->SetRelativeScale3D(FVector(1.f, Size, StandScale));
	Panel->SetRelativeScale3D(FVector(1.f, Size, Size));
	// The glass normal bisects "back towards the sun" and "along the beam".
	const FVector Normal = (OutDirection.GetSafeNormal() - SunTravel.GetSafeNormal()).GetSafeNormal();
	Panel->SetRelativeRotation(Normal.Rotation());
	Glint->SetRelativeLocation(Normal * 40.f);
	const float Plateau = GroundZ - GetActorLocation().Z;             // negative: below the glass
	Ground->SetVisibility(false); // WORLD builds the plaza at SurfaceZ
	Mound->SetVisibility(false);   // the real village (FACTORYART's town pieces) is built at the surface now: no stand-in roofs
	Town->SetVisibility(false);
	Sky->SetVisibility(false);     // Beta 3 (CAVE): the painted dome's cream blobs were the "random clouds way off"; the sky atmosphere shows instead
	// The plateau reaches back (-X) from the tunnel mouth; the stand sits on it. A grassy rise behind carries the village roofs into view.
	// The plateau's +X edge stops 70 cm short of the tunnel mouth so the mouth stays open.
	const float GroundX = DNIHollow::TunnelMouthX - 70.f - 1300.f - GetActorLocation().X;
	const float BackX = -5200.f - 1100.f - GetActorLocation().X; // beyond the end of the plaza
	Ground->SetRelativeLocation(FVector(GroundX, 0.f, Plateau));
	Mound->SetRelativeLocation(FVector(BackX, 0.f, Plateau + 900.f));
	Mound->SetRelativeScale3D(FVector(0.8f, 0.8f, 12.f));
	Town->SetRelativeLocation(FVector(BackX, 0.f, Plateau + 900.f));
	Sky->SetRelativeLocation(FVector(0.f, 0.f, Plateau - 300.f));
}

void ADNIPerfectMirror::BeginPlay()
{
	Super::BeginPlay();
	Layout();
	if (UMaterialInterface* Sun = DNIArt::Material(TEXT("M_DNI_Sun"), TEXT("Light/")))
	{
		GlintMat = UMaterialInstanceDynamic::Create(Sun, this);
		Glint->SetMaterial(0, GlintMat);
	}
	// The glass is an unlit blazing face (LOOK's M_DNI_PerfectMirror); a reflective glass showed a black and white zebra of sky against rock.
	if (UMaterialInterface* Face = DNIArt::Material(TEXT("M_DNI_PerfectMirror"), TEXT("Light/")))
	{
		int32 Slot = Panel->GetMaterialIndex(TEXT("M_Glass_Mirror"));
		if (Slot == INDEX_NONE)
		{
			Slot = Panel->GetMaterialIndex(TEXT("M_DNI_Mirror"));
		}
		if (Slot != INDEX_NONE)
		{
			Panel->SetMaterial(Slot, Face);
		}
	}
}

void ADNIPerfectMirror::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector From = Panel->GetComponentLocation();
	const FVector To = Eye - From;
	const float Dist = To.Size();
	if (Dist < 100.f)
	{
		return;
	}
	const FVector Dir = To / Dist;
	// The glint blazes when the viewer is down the beam's line, as from the foot of the slope.
	const float Along = FVector::DotProduct(Dir, OutDirection.GetSafeNormal());
	const float Blaze = FMath::Pow(FMath::Clamp(Along, 0.f, 1.f), 6.f);
	Glint->SetWorldRotation(FRotationMatrix::MakeFromX(Dir).Rotator());
	const float Size = FMath::Clamp(Dist * 0.14f, 120.f, 2600.f) * (0.35f + 0.65f * Blaze) / 1200.f;
	Glint->SetWorldScale3D(FVector(1.f, Size, Size));
	if (GlintMat)
	{
		GlintMat->SetScalarParameterValue(TEXT("Strength"), 24.f * Blaze);
	}
	Glint->SetVisibility(Blaze > 0.02f);
}
