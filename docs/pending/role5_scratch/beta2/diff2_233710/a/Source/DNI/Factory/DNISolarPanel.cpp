#include "Factory/DNISolarPanel.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Optics/DNIOpticsSubsystem.h"

#define LOCTEXT_NAMESPACE "DNISolarPanel"

namespace
{
	// Match Art/factory/factory.py: dial centre and lamp are parts of the stand, the needle turns about the dial.
	const FVector DialAt(30.0, -22.0, 40.0);
	constexpr float NeedleLow = 120.f;
	constexpr float NeedleHigh = -120.f;
}

ADNISolarPanel::ADNISolarPanel()
{
	PrimaryActorTick.bCanEverTick = true;
	Stand = MakePart(TEXT("Stand"));
	Face = MakePart(TEXT("Face"));
	Needle = MakePart(TEXT("Needle"), nullptr, false);
	Needle->SetRelativeLocation(DialAt);
	Lamp = MakePart(TEXT("Lamp"), nullptr, false);
	Lamp->SetCastShadow(false);
}

void ADNISolarPanel::BeginPlay()
{
	DNIFactoryArt::Dress(Stand, TEXT("SM_Fac_SolarStand"), FVector(50.0, 60.0, 66.0), FVector(0.0, 0.0, 33.0));
	DNIFactoryArt::Dress(Face, TEXT("SM_Fac_SolarFace"), FVector(10.0, 130.0, 104.0), FVector(0.0, 0.0, 116.0));
	DNIFactoryArt::Dress(Needle, TEXT("SM_Fac_Needle"), FVector(1.5, 2.5, 14.0), FVector::ZeroVector);
	DNIFactoryArt::Dress(Lamp, TEXT("SM_Fac_SolarLamp"), FVector(14.0, 14.0, 14.0), FVector(0.0, 58.0, 176.0), TEXT("Sphere"));
	Super::BeginPlay();
	if (!IsGhost())
	{
		if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
		{
			Optics->RegisterReceiver(this);
		}
	}
}

void ADNISolarPanel::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->UnregisterReceiver(this);
	}
	Super::EndPlay(Reason);
}

void ADNISolarPanel::ReceiveLight(const FDNIReceivedLight& Received)
{
	Light = Received.Intensity();
}

float ADNISolarPanel::GetOutput() const
{
	return UDNIFactorySubsystem::SpeedForLight(Smoothed);
}

void ADNISolarPanel::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// A beam brushed aside for a moment should make the line stutter, not stop dead.
	Smoothed += (Light - Smoothed) * (1.f - FMath::Exp(-DeltaTime / 0.25f));
	if (Light <= 0.f && Smoothed < 0.005f)
	{
		Smoothed = 0.f;
	}
	const float Output = GetOutput();
	Clock += DeltaTime;

	// The dial reads light, with the full-speed mark at three quarters.
	const float Reading = FMath::Clamp(Smoothed / 0.4f, 0.f, 1.f);
	NeedleAt = FMath::FInterpTo(NeedleAt, Reading, DeltaTime, 6.f);
	const float Quiver = Output > 0.f ? FMath::Sin(Clock * 31.f) * 1.2f : 0.f;
	Needle->SetRelativeRotation(FRotator(0.0, 0.0, FMath::Lerp(NeedleLow, NeedleHigh, NeedleAt) + Quiver));

	const int32 State = Output <= 0.f ? 0 : Output < 0.98f ? 1 : 2;
	// Dead: dark face, dim red lamp. Weak: dull face, amber lamp that blinks. Lit: bright cells, steady green lamp.
	const float Blink = State == 1 ? (FMath::Fmod(Clock, 0.9f) < 0.45f ? 1.f : 0.15f) : 1.f;
	Lamp->SetCustomPrimitiveDataFloat(0, State * 0.5f);
	Lamp->SetCustomPrimitiveDataFloat(1, Blink);
	Face->SetCustomPrimitiveDataFloat(0, Output);

	if (State != LastState)
	{
		if (LastState >= 0)
		{
			DNIFactoryArt::Play(this, State == 0 ? TEXT("S_Fac_PowerDown") : State > LastState ? TEXT("S_Fac_PowerUp") : TEXT("S_Fac_PowerDown"),
				GetActorLocation(), State == 1 ? 0.4f : 0.7f, State == 1 ? 1.2f : 1.f);
		}
		LastState = State;
	}
}

void ADNISolarPanel::SaveState(FArchive& Ar)
{
	// Version 1 had nothing after the number.
	int32 Version = 2;
	Ar << Version;
	if (Version >= 2)
	{
		Ar << Smoothed;
	}
	if (Ar.IsLoading())
	{
		// A line that was running when it was saved runs on, instead of stopping and starting up again.
		Smoothed = FMath::IsFinite(Smoothed) ? FMath::Clamp(Smoothed, 0.f, 1.f) : 0.f;
		NeedleAt = FMath::Clamp(Smoothed / 0.4f, 0.f, 1.f);
		const float Output = GetOutput();
		LastState = Output <= 0.f ? 0 : Output < 0.98f ? 1 : 2;
	}
}

FText ADNISolarPanel::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const float Output = GetOutput();
	if (Output <= 0.f)
	{
		return LOCTEXT("Dead", "Needs light: aim a beam at it");
	}
	if (BeltsRun == 0)
	{
		return LOCTEXT("NoBelts", "Runs the 12 nearest belts on the floor it stands on");
	}
	return FText::Format(Output < 0.98f
		? LOCTEXT("Weak", "Weak light: {0} {0}|plural(one=belt,other=belts) at {1}% speed")
		: LOCTEXT("Lit", "Running {0} {0}|plural(one=belt,other=belts) at full speed"), BeltsRun, FMath::RoundToInt32(Output * 100.f));
}

#undef LOCTEXT_NAMESPACE
