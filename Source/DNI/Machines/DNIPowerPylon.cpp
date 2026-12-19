#include "Machines/DNIPowerPylon.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIPowerPylon"

// ------------------------------------------------------------------------------------------------------------------------- pylon

ADNIPowerPylon::ADNIPowerPylon()
{
	SetFootprintOf(this, FIntVector(1, 1, 3));
	bShowsUnplugged = false;
	PrimaryActorTick.TickInterval = 0.2f;
	Foot = MakePart(TEXT("Foot"));
	Pole = MakePart(TEXT("Pole"));
	Arm = MakePart(TEXT("Arm"));
	Insulator = MakePart(TEXT("Insulator"), nullptr, false);
	Power->Role = EDNIPowerRole::Pylon;
	Power->LinkCells = 8.f;
	Power->SetRelativeLocation(FVector(0.0, 0.0, SocketHeight));
	IconHeight = FVector(0.0, 0.0, 300.0);
}

void ADNIPowerPylon::BeginPlay()
{
	if (UStaticMesh* Art = DNIArt::Mesh(TEXT("SM_Mac_Pylon")))
	{
		// Pole with insulators, and the glowing ring (actor frame, M_Fac_Strip Power) that reads live from afar.
		DNIArt::SetMesh(Pole, Art);
		DNIArt::SetMesh(Arm, DNIArt::Mesh(TEXT("SM_Mac_PylonGlow")));
		Arm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Foot->SetVisibility(false);
		Insulator->SetVisibility(false);
		Foot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Insulator->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		bRing = true;
	}
	else
	{
		DNIFactoryArt::Dress(Foot, TEXT("SM_Mac_PylonFoot_Missing"), FVector(36.0, 36.0, 12.0), FVector(0.0, 0.0, 6.0));
		DNIFactoryArt::Dress(Pole, TEXT("SM_Mac_PylonPole_Missing"), FVector(14.0, 14.0, 250.0), FVector(0.0, 0.0, 125.0), TEXT("Cylinder"));
		DNIFactoryArt::Dress(Arm, TEXT("SM_Mac_PylonArm_Missing"), FVector(8.0, 56.0, 8.0), FVector(0.0, 0.0, 238.0));
		DNIFactoryArt::Dress(Insulator, TEXT("SM_Mac_PylonCap_Missing"), FVector(10.0, 10.0, 12.0), FVector(0.0, 0.0, 250.0), TEXT("Cylinder"));
		DNIMachineArt::Paint(Foot, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Pole, TEXT("M_Wood"));
		DNIMachineArt::Paint(Arm, TEXT("M_Wood"));
		DNIMachineArt::Paint(Insulator, TEXT("M_Metal"));
	}
	Super::BeginPlay();
	// The glass bead at the top is the lamp: glows when the cable carries power.
	Lamp->SetRelativeLocation(FVector(0.0, 0.0, SocketHeight + 4.0));
	Lamp->SetRelativeScale3D(FVector(0.12));
	if (bRing)
	{
		Lamp->SetVisibility(false);
	}
}

void ADNIPowerPylon::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}
	SetLamp(Power->HasPower() ? 1.f : Power->IsConnected() ? 0.5f : 0.f, Power->HasPower() ? 0.85f + 0.15f * FMath::Sin(MachineClock * 2.f) : 1.f);
	if (bRing)
	{
		const float Live = Power->HasPower() ? 0.8f + 0.2f * FMath::Sin(MachineClock * 2.f) : 0.f;
		Arm->SetCustomPrimitiveDataFloat(0, Live);
	}
	FDNIPowerNetInfo Info;
	const UDNIPowerSubsystem* PowerNet = UDNIPowerSubsystem::Get(this);
	const int32 Linked = PowerNet && PowerNet->GetNetInfoFor(this, Info) ? Info.Nodes : 0;
	if (LastLinks >= 0 && Linked > LastLinks)
	{
		// A small zap when something new joins through this pylon's network.
		DNIMachineLinks::PlaySfx(this, TEXT("Pylon_Link"), Power->GetComponentLocation(), 0.5f, FMath::FRandRange(0.95f, 1.08f));
	}
	LastLinks = Linked;
}

FText ADNIPowerPylon::DescribeState() const
{
	FDNIPowerNetInfo Info;
	const UDNIPowerSubsystem* PowerNet = UDNIPowerSubsystem::Get(this);
	if (!PowerNet || !PowerNet->GetNetInfoFor(this, Info))
	{
		return LOCTEXT("Alone", "Pylon: links to pylons and machines within 8 cells. Nothing in reach yet");
	}
	return FText::Format(LOCTEXT("Linked", "Pylon: {0} generators, {1} machines, {2} batteries on this network"), Info.Generators, Info.Consumers, Info.Batteries);
}

// ------------------------------------------------------------------------------------------------------------------------- battery

ADNIBattery::ADNIBattery()
{
	SetFootprintOf(this, FIntVector(1, 1, 1));
	bShowsUnplugged = false;
	PrimaryActorTick.TickInterval = 0.05f;
	Cabinet = MakePart(TEXT("Cabinet"));
	Window = MakePart(TEXT("Window"), nullptr, false);
	Gauge = MakePart(TEXT("Gauge"), nullptr, false);
	Terminal = MakePart(TEXT("Terminal"), nullptr, false);
	Power->Role = EDNIPowerRole::Storage;
	Power->LinkCells = 3.f;
	Power->Capacity = CapacityJoules;
	Power->MaxRate = RateWatts;
	Power->SetRelativeLocation(FVector(0.0, 0.0, 98.0));
	IconHeight = FVector(0.0, 0.0, 150.0);
}

void ADNIBattery::BeginPlay()
{
	DNIFactoryArt::Dress(Cabinet, TEXT("SM_Mac_Battery"), FVector(76.0, 76.0, 88.0), FVector(0.0, 0.0, 44.0));
	// The gauge is a glowing bar in the window, scaled in height by the charge.
	bArtGauge = DNIArt::Mesh(TEXT("SM_Mac_BatteryGauge")) != nullptr;
	if (bArtGauge)
	{
		DNIArt::SetMesh(Gauge, DNIArt::Mesh(TEXT("SM_Mac_BatteryGauge")));
		Gauge->SetRelativeLocation(FVector(40.6, 0.0, 22.0));
	}
	else
	{
		DNIArt::SetMesh(Gauge, DNIArt::Shape(TEXT("Cube")));
		Gauge->SetRelativeLocation(FVector(39.5, 0.0, 14.0));
		DNIMachineArt::Paint(Gauge, TEXT("M_Fac_Lamp"));
	}
	if (!DNIArt::Mesh(TEXT("SM_Mac_Battery")))
	{
		DNIFactoryArt::Dress(Window, TEXT("SM_Mac_BatteryWindow"), FVector(2.0, 22.0, 64.0), FVector(38.5, 0.0, 44.0));
		DNIFactoryArt::Dress(Terminal, TEXT("SM_Mac_BatteryTerminal"), FVector(10.0, 10.0, 16.0), FVector(-20.0, 0.0, 94.0), TEXT("Cylinder"));
		DNIMachineArt::Paint(Cabinet, TEXT("M_MetalPainted"));
		DNIMachineArt::Paint(Window, TEXT("M_Metal"));
		DNIMachineArt::Paint(Terminal, TEXT("M_Metal"));
	}
	Super::BeginPlay();
	Lamp->SetRelativeLocation(FVector(28.0, 28.0, 106.0));
}

void ADNIBattery::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGhost())
	{
		return;
	}
	const float Charge = GetCharge01();
	GaugeShown = FMath::FInterpTo(GaugeShown, Charge, DeltaTime, 4.f);
	if (bArtGauge)
	{
		Gauge->SetRelativeScale3D(FVector(1.0, 1.0, FMath::Max(0.02, double(GaugeShown))));
	}
	else
	{
		const double Height = FMath::Max(0.5, 60.0 * GaugeShown);
		Gauge->SetRelativeScale3D(FVector(0.02, 0.18, Height / 100.0));
		Gauge->SetRelativeLocation(FVector(39.5, 0.0, 14.0 + Height * 0.5));
	}
	// Bar colour: red when low, amber, green when well charged. It breathes while charging and blinks while draining.
	const float Flow = Power->GetFlow();
	Gauge->SetCustomPrimitiveDataFloat(0, Charge < 0.15f ? 0.f : Charge < 0.5f ? 0.5f : 1.f);
	Gauge->SetCustomPrimitiveDataFloat(1, Flow > 0.5f ? 0.7f + 0.3f * FMath::Sin(MachineClock * 3.f) : Flow < -0.5f ? (FMath::Fmod(MachineClock, 0.8f) < 0.5f ? 1.f : 0.5f) : 0.8f);
	SetLamp(Flow > 0.5f ? 1.f : Flow < -0.5f ? 0.5f : Charge > 0.01f ? 1.f : 0.f, Flow < -0.5f ? 1.f : 0.6f);
	const bool bFull = Charge > 0.995f;
	if (bFull && !bWasFull)
	{
		DNIMachineLinks::PlaySfx(this, TEXT("Battery_Full"), GetActorLocation(), 0.5f);
	}
	bWasFull = bFull;
}

FText ADNIBattery::DescribeState() const
{
	const float Flow = Power->GetFlow();
	const int32 Percent = FMath::RoundToInt32(GetCharge01() * 100.f);
	if (Flow > 0.5f)
	{
		return FText::Format(LOCTEXT("Charging", "Battery {0}%: charging at {1} W"), Percent, FMath::RoundToInt32(Flow));
	}
	if (Flow < -0.5f)
	{
		return FText::Format(LOCTEXT("Draining", "Battery {0}%: giving {1} W"), Percent, FMath::RoundToInt32(-Flow));
	}
	return FText::Format(LOCTEXT("Holding", "Battery {0}%: stores spare power for when the light fails"), Percent);
}

void ADNIBattery::SaveMachine(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	float Stored = Power->GetStored();
	Ar << Stored;
	if (Ar.IsLoading())
	{
		Power->SetStored(FMath::IsFinite(Stored) ? Stored : 0.f);
		GaugeShown = GetCharge01();
		bWasFull = GaugeShown > 0.995f;
	}
}

#undef LOCTEXT_NAMESPACE
