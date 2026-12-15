#include "Story/DNIMenuStage.h"

#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/DNILayout2.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Story/DNIFarmer.h"

namespace
{
	// From the back of the terrace, looking past the shaft into the cavern; the menu sits on the dark left of the frame.
	const FVector CavernEye(-1020.f, 560.f, 235.f);
	const FVector CavernLook(1500.f, -340.f, 420.f);

	// The farmer stands on the terrace with the lit shaft behind.
	const FVector FarmerSpot(-420.f, 330.f, 0.f);
	constexpr float FarmerFacing = 168.f;
}

ADNIMenuStage::ADNIMenuStage()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;

	const auto MakeLight = [this](const TCHAR* Name, float Lumens, const FLinearColor& Colour)
	{
		USpotLightComponent* Light = CreateDefaultSubobject<USpotLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetUsingAbsoluteLocation(true);
		Light->SetUsingAbsoluteRotation(true);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetIntensity(Lumens);
		Light->SetLightColor(Colour);
		Light->SetAttenuationRadius(700.f);
		Light->SetInnerConeAngle(14.f);
		Light->SetOuterConeAngle(34.f);
		Light->SetSourceRadius(12.f);
		// Only the farmer: these must not flood the rocks around him.
		Light->SetLightingChannels(false, false, true);
		Light->SetVisibility(false);
		return Light;
	};
	Key = MakeLight(TEXT("Key"), 450.f, FLinearColor(1.f, 0.86f, 0.66f));
	Rim = MakeLight(TEXT("Rim"), 380.f, FLinearColor(0.62f, 0.78f, 1.f));
}

void ADNIMenuStage::BeginPlay()
{
	Super::BeginPlay();
	if (!DNIPuppet::HasFarmer())
	{
		return;
	}
	FVector Spot = FarmerSpot;
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByChannel(Floor, Spot + FVector(0.f, 0.f, 150.f), Spot - FVector(0.f, 0.f, 200.f), ECC_Visibility))
	{
		Spot = Floor.ImpactPoint;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Farmer = GetWorld()->SpawnActor<ADNIFarmer>(Spot, FRotator(0.f, FarmerFacing, 0.f), Params);
	if (Farmer)
	{
		Farmer->SetActorHiddenInGame(true);
		Farmer->ForEachComponent<UPrimitiveComponent>(false, [](UPrimitiveComponent* Part) { Part->SetLightingChannels(true, false, true); });
	}
}

void ADNIMenuStage::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Farmer)
	{
		Farmer->Destroy();
	}
	Super::EndPlay(Reason);
}

void ADNIMenuStage::ShowCavern(APlayerController* Player)
{
	bOnFarmer = false;
	Camera->SetFieldOfView(62.f);
	Key->SetVisibility(false);
	Rim->SetVisibility(false);
	if (Farmer)
	{
		Farmer->SetActorHiddenInGame(true);
	}
	Frame();
	Player->SetViewTarget(this);
}

void ADNIMenuStage::ShowFarmer(APlayerController* Player)
{
	bOnFarmer = true;
	Turn = 0.f;
	Camera->SetFieldOfView(30.f);
	Key->SetVisibility(true);
	Rim->SetVisibility(true);
	if (Farmer)
	{
		Farmer->SetActorHiddenInGame(false);
		Farmer->Wave();
	}
	Frame();
	Player->SetViewTarget(this);
}

void ADNIMenuStage::TurnFarmer(float Degrees)
{
	Turn += Degrees;
}

void ADNIMenuStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Clock += DeltaTime;
	Frame();
}

void ADNIMenuStage::Frame()
{
	if (!bOnFarmer || !Farmer)
	{
		// A slow drift keeps the still view alive.
		const FVector Eye = CavernEye + FVector(0.f, 22.f * FMath::Sin(Clock * 0.11f), 9.f * FMath::Sin(Clock * 0.17f));
		SetActorLocationAndRotation(Eye, (CavernLook - Eye).Rotation());
		return;
	}
	const FVector Feet = Farmer->GetActorLocation();
	const FRotationMatrix Front(FRotator(0.f, FarmerFacing, 0.f));
	const FVector Forward = Front.GetUnitAxis(EAxis::X);
	const FVector Across = Front.GetUnitAxis(EAxis::Y);
	// The panel covers the left of the screen, so the farmer stands right of centre: aim past his own right hand.
	// Astra's farmer is taller than the first one: hat to knees in frame.
	const FVector Eye = Feet + Forward * 430.f + FVector(0.f, 0.f, 112.f);
	const FVector Look = Feet + FVector(0.f, 0.f, 98.f) + Across * 46.f;
	SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
	Farmer->SetActorRotation(FRotator(0.f, FarmerFacing + Turn, 0.f));
	Farmer->SetLookTarget(Eye);

	const FVector Middle = Feet + FVector(0.f, 0.f, 90.f);
	const FVector KeyAt = Feet + Forward * 260.f + Across * 170.f + FVector(0.f, 0.f, 250.f);
	const FVector RimAt = Feet - Forward * 200.f - Across * 120.f + FVector(0.f, 0.f, 240.f);
	Key->SetWorldLocationAndRotation(KeyAt, (Middle - KeyAt).Rotation());
	Rim->SetWorldLocationAndRotation(RimAt, (Middle - RimAt).Rotation());
}
