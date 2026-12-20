#include "Story/DNIMenuStage.h"

#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Story/DNIFarmer.h"

namespace
{
	// Beta 3 (FLOW): the menu shows the farmer at home in the Hollow, in front of the warm hut, the cave behind. Before, it looked at an
	// empty corner of the old cave ("boring as fuck and doesn't show the player"). Positions follow Core/DNILayout3.h: the hut's door faces
	// -X at x 2650, so the farmer stands a few metres out from it and turns to the camera.
	const FVector FarmerSpot(2470.f, 2110.f, 0.f);
	constexpr float FarmerFacing = 202.f;

	// The front menu: wide, the farmer right of centre (the menu panel is on the left), hut and cave behind.
	constexpr float WideBack = 640.f;
	constexpr float WideEye = 150.f;
	constexpr float WideAcross = 150.f;
	constexpr float WideFov = 48.f;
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
	Key = MakeLight(TEXT("Key"), 300.f, FLinearColor(1.f, 0.78f, 0.52f));
	Rim = MakeLight(TEXT("Rim"), 170.f, FLinearColor(1.f, 0.62f, 0.34f));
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
	// The front menu: the farmer stays in shot, wide, softly lit (the user found him over-exposed).
	bOnFarmer = false;
	Turn = 0.f;
	Camera->SetFieldOfView(WideFov);
	Key->SetIntensity(110.f);
	Key->SetLightColor(FLinearColor(1.f, 0.82f, 0.62f));
	Rim->SetIntensity(90.f);
	Key->SetVisibility(Farmer != nullptr);
	Rim->SetVisibility(Farmer != nullptr);
	if (Farmer)
	{
		Farmer->SetActorHiddenInGame(false);
	}
	Frame();
	Player->SetViewTarget(this);
}

void ADNIMenuStage::ShowFarmer(APlayerController* Player)
{
	bOnFarmer = true;
	Turn = 0.f;
	Camera->SetFieldOfView(30.f);
	// BODY 01:06: a warm 300 lm key on a yellow shirt read hot. Softer and a little cooler, so the clothes keep their colour.
	Key->SetIntensity(150.f);
	Key->SetLightColor(FLinearColor(1.f, 0.88f, 0.74f));
	Rim->SetIntensity(110.f);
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
	const FVector Feet = Farmer ? Farmer->GetActorLocation() : FarmerSpot;
	const FRotationMatrix Front(FRotator(0.f, FarmerFacing, 0.f));
	const FVector Forward = Front.GetUnitAxis(EAxis::X);
	const FVector Across = Front.GetUnitAxis(EAxis::Y);
	if (!bOnFarmer || !Farmer)
	{
		// The front menu: wide on the farmer and the hut, with a slow drift that keeps the still view alive.
		const FVector Drift(0.f, 0.f, 6.f * FMath::Sin(Clock * 0.17f));
		const FVector Eye = Feet + Forward * WideBack + Across * (25.f * FMath::Sin(Clock * 0.11f)) + FVector(0.f, 0.f, WideEye) + Drift;
		const FVector Look = Feet + FVector(0.f, 0.f, 120.f) + Across * WideAcross;
		SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		if (Farmer)
		{
			Farmer->SetActorRotation(FRotator(0.f, FarmerFacing, 0.f));
			Farmer->SetLookTarget(Eye);
		}
		const FVector Middle = Feet + FVector(0.f, 0.f, 90.f);
		const FVector KeyAt = Feet + Forward * 260.f + Across * 170.f + FVector(0.f, 0.f, 250.f);
		const FVector RimAt = Feet - Forward * 200.f - Across * 120.f + FVector(0.f, 0.f, 240.f);
		Key->SetWorldLocationAndRotation(KeyAt, (Middle - KeyAt).Rotation());
		Rim->SetWorldLocationAndRotation(RimAt, (Middle - RimAt).Rotation());
		return;
	}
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
