#include "Machines/DNISolarGenerator.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNISolarGenerator"

namespace
{
	// Panel 180 x 180, its centre on the gimbal 95 cm up. Rest pose: tipped 20 degrees towards the front.
	constexpr double GimbalHeight = 70.0;   // SM_Mac_GenBase panel_hinge
	const FVector PanelHalf(90.0, 90.0, 4.0);
	constexpr double MaxTilt = 50.0;        // FACTORYART: the low edge clears the base within 50 degrees
	constexpr double RestTilt = 20.0;
	// Needle: -120 degrees at 0 W, +120 at 150 W.
	constexpr float DialWatts = 150.f;
	const FVector DialAt(101.5, 60.0, 55.0); // dial_centre
	const FVector LampAt(98.0, -60.0, 55.0);  // lamp
	const FVector CableAt(0.0, 0.0, 45.0);   // cable
}

ADNISolarGenerator::ADNISolarGenerator()
{
	SetFootprintOf(this, FIntVector(2, 2, 1));
	bShowsUnplugged = false;

	Base = MakePart(TEXT("Base"));
	Mast = MakePart(TEXT("Mast"));
	Gimbal = CreateDefaultSubobject<USceneComponent>(TEXT("Gimbal"));
	Gimbal->SetupAttachment(Root);
	Gimbal->SetMobility(EComponentMobility::Movable);
	Gimbal->SetRelativeLocation(FVector(0.0, 0.0, GimbalHeight));
	Panel = MakePart(TEXT("Panel"), Gimbal);
	PanelFrame = MakePart(TEXT("PanelFrame"), Gimbal);
	DialPost = MakePart(TEXT("DialPost"));
	Dial = MakePart(TEXT("Dial"), nullptr, false);
	NeedlePivot = CreateDefaultSubobject<USceneComponent>(TEXT("NeedlePivot"));
	NeedlePivot->SetupAttachment(Root);
	NeedlePivot->SetMobility(EComponentMobility::Movable);
	NeedlePivot->SetRelativeLocation(FVector(102.0, 60.0, 55.0)); // needle_root
	Needle = MakePart(TEXT("Needle"), NeedlePivot, false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Gimbal);
	Glow->SetRelativeLocation(FVector(0.0, 0.0, 30.0));
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetCastShadows(false);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.f);
	Glow->SetAttenuationRadius(350.f);
	Glow->SetLightColor(FLinearColor(0.45f, 0.70f, 1.0f));
	Glow->SetVisibility(false);

	Power->Role = EDNIPowerRole::Generator;
	Power->LinkCells = 3.f;
	Power->SetRelativeLocation(CableAt);
	IconHeight = FVector(0.0, 0.0, 220.0);
}

void ADNISolarGenerator::BeginPlay()
{
	const bool bArt = DNIArt::Mesh(TEXT("SM_Mac_GenBase")) != nullptr;
	DNIFactoryArt::Dress(Base, TEXT("SM_Mac_GenBase"), FVector(190.0, 190.0, 22.0), FVector(0.0, 0.0, 11.0));
	DNIFactoryArt::Dress(Panel, TEXT("SM_Mac_GenPanel"), FVector(176.0, 176.0, 5.0), FVector(0.0, 0.0, 2.0));
	DNIFactoryArt::Dress(Dial, TEXT("SM_Mac_GenDial"), FVector(4.0, 28.0, 28.0), DialAt);
	DNIFactoryArt::Dress(Needle, TEXT("SM_Mac_Needle"), FVector(1.5, 2.2, 11.0), FVector(0.0, 0.0, 5.0));
	Lamp->SetRelativeLocation(LampAt);
	if (bArt)
	{
		// The base carries the hinge posts; the stand-in mast, frame and dial post are not needed.
		for (UStaticMeshComponent* Spare : { Mast.Get(), PanelFrame.Get(), DialPost.Get() })
		{
			Spare->SetVisibility(false);
			Spare->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		DNIFactoryArt::Dress(Mast, TEXT("SM_Mac_GenMast"), FVector(16.0, 16.0, GimbalHeight - 22.0), FVector(0.0, 0.0, 22.0 + (GimbalHeight - 22.0) * 0.5), TEXT("Cylinder"));
		DNIFactoryArt::Dress(PanelFrame, TEXT("SM_Mac_GenFrame"), FVector(184.0, 184.0, 4.0), FVector(0.0, 0.0, -1.5));
		DNIFactoryArt::Dress(DialPost, TEXT("SM_Mac_GenDialPost"), FVector(8.0, 8.0, DialAt.Z + 30.0), FVector(DialAt.X - 6.0, DialAt.Y, (DialAt.Z + 30.0) * 0.5), TEXT("Cylinder"));
		DNIMachineArt::Paint(Base, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Mast, TEXT("M_Metal"));
		DNIMachineArt::Paint(PanelFrame, TEXT("M_Metal"));
		DNIMachineArt::Paint(DialPost, TEXT("M_Metal"));
	}
	if (!DNIArt::Mesh(TEXT("SM_Mac_GenPanel")))
	{
		DNIMachineArt::Paint(Panel, TEXT("M_Fac_Solar"));
	}
	if (!DNIArt::Mesh(TEXT("SM_Mac_GenDial")))
	{
		DNIMachineArt::Paint(Dial, TEXT("M_Wood"));
	}

	ShownPanel = FQuat(FRotator(-RestTilt, GetActorRotation().Yaw, 0.0));
	Gimbal->SetWorldRotation(ShownPanel);
	Super::BeginPlay();

	if (!IsGhost())
	{
		// Light: one opaque box on the panel (the solver's truth), plus the 2 x 2 cells for diffuser glow.
		const FIntVector First = DNIMachineLinks::ToGrid(GetActorLocation() - FVector(50.0, 50.0, -1.0));
		VolumeHandle = DNIMachineLinks::RegisterPanel(this, PanelTransform(), PanelHalf, First, FIntPoint(2, 2));
		SentPanel = ShownPanel;
		SentAt = PanelTransform().GetLocation();
		UE_LOG(LogDNI, Log, TEXT("Solar generator %s: light %s"), *GetName(), VolumeHandle != INDEX_NONE ? TEXT("through an OPTICS volume") : TEXT("through the old receiver hits"));
		if (VolumeHandle != INDEX_NONE)
		{
			// The volume is the truth: the meshes must not stop the ray before it.
			// Every part ignores the light channel: the cabinet and base used to catch the beam before the panel box (0.26 of it).
			TArray<UPrimitiveComponent*> Parts;
			GetComponents<UPrimitiveComponent>(Parts);
			for (UPrimitiveComponent* Part : Parts)
			{
				Part->SetCollisionResponseToChannel(DNI_LightBeam, ECR_Ignore);
			}
		}
	}
}

void ADNISolarGenerator::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost())
	{
		DNIMachineLinks::UnregisterReceiver(this);
		DNIMachineLinks::ClearLoop(TEXT("Generator.Hum"), this);
	}
	Super::EndPlay(Reason);
}

FTransform ADNISolarGenerator::PanelTransform() const
{
	return FTransform(Gimbal->GetComponentQuat(), Gimbal->GetComponentLocation() + Gimbal->GetComponentQuat().RotateVector(FVector(0.0, 0.0, 2.0)));
}

void ADNISolarGenerator::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}

	UpdateTier(TEXT("GeneratorEfficiency"), DeltaTime, { {Base.Get(), TEXT("SM_Mac_GenBase")}, {Panel.Get(), TEXT("SM_Mac_GenPanel")} });

	// Light, smoothed so a beam brushed aside for a moment makes the needle dip, not drop.
	const float Light = TestLight >= 0.f ? TestLight : DNIMachineLinks::GetCredit(this);
	Smoothed += (Light - Smoothed) * (1.f - FMath::Exp(-DeltaTime / 0.25f));
	if (Light <= 0.f && Smoothed < 0.002f)
	{
		Smoothed = 0.f;
	}
	const int32 Efficiency = DNIMachineLinks::UpgradeLevel(GetWorld(), TEXT("GeneratorEfficiency"));
	Watts = bSwitchedOff ? 0.f : Smoothed * WattsPerBeam * (1.f + 0.2f * Efficiency);
	Power->SetSupply(Watts);

	// The panel turns slowly to face the light it gets, within its tilt limit; at rest it tips towards the front.
	FQuat Want = FQuat(FRotator(-RestTilt, GetActorRotation().Yaw, 0.0));
	FVector Travel;
	if (Smoothed > 0.002f && DNIMachineLinks::GetIncoming(this, Travel))
	{
		const FVector Normal = -Travel.GetSafeNormal();
		if (Normal.Z > 0.05)
		{
			FQuat Face = FQuat::FindBetweenNormals(FVector::UpVector, Normal);
			const double Tilt = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Normal.Z, -1.0, 1.0)));
			if (Tilt > MaxTilt)
			{
				Face = FQuat::Slerp(FQuat::Identity, Face, MaxTilt / Tilt);
			}
			Want = Face;
		}
	}
	ShownPanel = FQuat::Slerp(ShownPanel, Want, FMath::Clamp(DeltaTime * 0.8f, 0.f, 1.f));
	Gimbal->SetWorldRotation(ShownPanel);
	// Turned, or moved (spawned then placed, picked up and rebuilt): the light volume follows.
	if (ShownPanel.AngularDistance(SentPanel) > FMath::DegreesToRadians(0.5) || FVector::DistSquared(PanelTransform().GetLocation(), SentAt) > 1.0)
	{
		SentPanel = ShownPanel;
		SentAt = PanelTransform().GetLocation();
		DNIMachineLinks::UpdatePanel(VolumeHandle, PanelTransform(), PanelHalf);
	}

	// Dial, lamp, cells and glow.
	const float Reading = FMath::Clamp(Watts / DialWatts, 0.f, 1.f);
	NeedleAt = FMath::FInterpTo(NeedleAt, Reading, DeltaTime, 5.f);
	const float Quiver = Watts > 0.5f ? FMath::Sin(MachineClock * 29.f) * 1.4f * FMath::Min(1.f, Watts / 20.f) : 0.f;
	NeedlePivot->SetRelativeRotation(FRotator(0.0, 0.0, FMath::Lerp(120.f, -120.f, NeedleAt) + Quiver)); // roll about X, 0 = up; +roll swings to +Y, the viewer's left
	SetLamp(Watts <= 0.5f ? 0.f : Watts < 10.f ? 0.5f : 1.f, Watts > 0.5f && Watts < 10.f ? (FMath::Fmod(MachineClock, 0.9f) < 0.45f ? 1.f : 0.2f) : 1.f);
	const float Output = FMath::Clamp(Watts / 60.f, 0.f, 1.f);
	Panel->SetCustomPrimitiveDataFloat(0, Output);
	const bool bGlow = Output > 0.01f;
	if (Glow->IsVisible() != bGlow)
	{
		Glow->SetVisibility(bGlow);
	}
	if (bGlow)
	{
		Glow->SetIntensity(6.f * Output * (1.f + 0.05f * FMath::Sin(MachineClock * 3.f)));
	}
	if (Watts > 0.5f)
	{
		if (!bHumming)
		{
			DNIMachineLinks::Reach(GetWorld(), TEXT("FirstPower"));
		}
		DNIMachineLinks::SetLoop(TEXT("Generator.Hum"), this, FMath::Clamp(Watts / WattsPerBeam, 0.05f, 1.f));
		bHumming = true;
	}
	else if (bHumming)
	{
		DNIMachineLinks::ClearLoop(TEXT("Generator.Hum"), this);
		bHumming = false;
	}
}

FText ADNISolarGenerator::DescribeState() const
{
	if (Watts <= 0.5f)
	{
		return LOCTEXT("Dark", "Solar generator: no light. Aim a beam or a diffuser's glow at the panel");
	}
	return FText::Format(LOCTEXT("Making", "Solar generator: {0} W from {1}% of a beam"), FMath::RoundToInt32(Watts), FMath::RoundToInt32(Smoothed * 100.f));
}

void ADNISolarGenerator::SaveMachine(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	Ar << Smoothed;
	if (Ar.IsLoading())
	{
		// A generator that was running when saved runs on, so machines do not blink off and on after loading.
		Smoothed = FMath::IsFinite(Smoothed) ? FMath::Clamp(Smoothed, 0.f, 4.f) : 0.f;
		NeedleAt = FMath::Clamp(Smoothed * WattsPerBeam / DialWatts, 0.f, 1.f);
	}
}

#undef LOCTEXT_NAMESPACE
