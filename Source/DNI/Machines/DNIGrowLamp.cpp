#include "Machines/DNIGrowLamp.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "Machines/DNIMachineLinks.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIGrowLamp"

namespace
{
	constexpr double FaceZ = 141.0; // SM_Mac_GrowLamp lamp_face
	const FLinearColor GrowColour(1.0f, 0.45f, 0.85f);
}

ADNIGrowLamp::ADNIGrowLamp()
{
	SetFootprintOf(this, FIntVector(1, 1, 2));
	Body = MakePart(TEXT("Body"));
	Hood = MakePart(TEXT("Hood"), nullptr, false);
	Panel = MakePart(TEXT("Panel"), nullptr, false);
	Panel->SetCastShadow(false);
	Spot = CreateDefaultSubobject<USpotLightComponent>(TEXT("Spot"));
	Spot->SetupAttachment(Root);
	Spot->SetRelativeLocation(FVector(0.0, 0.0, FaceZ - 2.0));
	Spot->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
	Spot->SetMobility(EComponentMobility::Movable);
	Spot->SetCastShadows(false);
	Spot->SetIntensityUnits(ELightUnits::Candelas);
	Spot->SetIntensity(0.f);
	Spot->SetAttenuationRadius(320.f);
	Spot->SetInnerConeAngle(40.f);
	Spot->SetOuterConeAngle(62.f);
	Spot->SetLightColor(GrowColour);
	Spot->SetVisibility(false);

	Power->Role = EDNIPowerRole::Consumer;
	Power->SetRelativeLocation(FVector(-30.0, 0.0, 10.0)); // cable socket
	Power->SetDemand(LampWatts);
	IconHeight = FVector(0.0, 0.0, 200.0);
}

void ADNIGrowLamp::BeginPlay()
{
	const bool bArt = DNIArt::Mesh(TEXT("SM_Mac_GrowLamp")) != nullptr;
	DNIFactoryArt::Dress(Body, TEXT("SM_Mac_GrowLamp"), FVector(10.0, 10.0, 150.0), FVector(0.0, 0.0, 75.0), TEXT("Cylinder"));
	if (bArt)
	{
		DNIArt::SetMesh(Hood, nullptr);
	}
	else
	{
		DNIFactoryArt::Dress(Hood, TEXT("SM_Mac_GrowLampHood_Missing"), FVector(72.0, 72.0, 8.0), FVector(0.0, 0.0, FaceZ + 6.0));
		DNIMachineArt::Paint(Body, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Hood, TEXT("M_MetalPainted"));
	}
	if (UStaticMesh* Glow = DNIArt::Mesh(TEXT("SM_Mac_GrowLampGlow")))
	{
		DNIArt::SetMesh(Panel, Glow);
	}
	else
	{
		DNIFactoryArt::Dress(Panel, TEXT("SM_Mac_GrowLampGlow"), FVector(64.0, 64.0, 2.0), FVector(0.0, 0.0, FaceZ + 1.0));
		DNIMachineArt::Paint(Panel, TEXT("M_Fac_Strip"));
	}
	Panel->SetCustomPrimitiveDataFloat(0, 0.f);
	Lamp->SetRelativeLocation(FVector(20.0, 20.0, 12.0));
	Super::BeginPlay();
	if (!IsGhost())
	{
		const FIntVector Grid = GetMachineGrid();
		LightHandle = DNIMachineLinks::RegisterCellLight(this, FIntPoint(Grid.X - RangeCells, Grid.Y - RangeCells),
			FIntPoint(2 * RangeCells + 1, 2 * RangeCells + 1), Grid.Z, 0.f);
		UE_LOG(LogDNI, Log, TEXT("Grow lamp %s: %s"), *GetName(), LightHandle != INDEX_NONE ? TEXT("cell light registered with OPTICS") : TEXT("OPTICS has no cell light yet: looks only"));
	}
}

void ADNIGrowLamp::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost())
	{
		DNIMachineLinks::UnregisterReceiver(this);
		DNIMachineLinks::ClearLoop(TEXT("GrowLamp.Hum"), this);
	}
	Super::EndPlay(Reason);
}

void ADNIGrowLamp::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}
	Power->SetDemand(bSwitchedOff ? 0.f : LampWatts);
	const bool bWant = CanRun();
	if (bWant != bLit)
	{
		bLit = bWant;
		DNIMachineLinks::UpdateCellLight(this, LightHandle, bLit ? LightPerCell : 0.f);
		if (bLit)
		{
			DNIMachineLinks::SetLoop(TEXT("GrowLamp.Hum"), this, 0.4f);
		}
		else
		{
			DNIMachineLinks::ClearLoop(TEXT("GrowLamp.Hum"), this);
		}
	}
	// Warms up and fades like a real tube, with a faint flicker as it starts.
	const float Target = bLit ? 1.f : 0.f;
	Shown = FMath::FInterpTo(Shown, Target, DeltaTime, bLit ? 2.5f : 6.f);
	const float Flicker = (bLit && Shown < 0.9f) ? 0.75f + 0.25f * FMath::Sin(MachineClock * 47.f) : 1.f;
	const float Glow = Shown * Flicker;
	Panel->SetCustomPrimitiveDataFloat(0, Glow);
	Spot->SetVisibility(Glow > 0.01f);
	Spot->SetIntensity(80.f * Glow);
	SetLamp(!Power->HasPower() ? 0.f : bLit ? 1.f : 0.5f);

	CountClock -= DeltaTime;
	if (CountClock <= 0.f)
	{
		CountClock = 2.f;
		BedsLit = 0;
		const FIntVector Grid = GetMachineGrid();
		for (int32 DX = -RangeCells; DX <= RangeCells; ++DX)
		{
			for (int32 DY = -RangeCells; DY <= RangeCells; ++DY)
			{
				BedsLit += (DX || DY) && DNIMachineLinks::FindBed(GetWorld(), Grid + FIntVector(DX, DY, 0)) ? 1 : 0;
			}
		}
	}
}

FText ADNIGrowLamp::DescribeState() const
{
	if (bSwitchedOff)
	{
		return LOCTEXT("Off", "Grow lamp: switched off");
	}
	if (!Power->HasPower())
	{
		return LOCTEXT("NoPower", "Grow lamp: no power. Needs 25 W");
	}
	if (LightHandle == INDEX_NONE)
	{
		return LOCTEXT("NoApi", "Grow lamp: lit (plants cannot use lamp light in this build yet)");
	}
	return FText::Format(LOCTEXT("Lit", "Grow lamp: lighting {0} {0}|plural(one=bed,other=beds) around it (about half the sun's growth)"), BedsLit);
}

#undef LOCTEXT_NAMESPACE
