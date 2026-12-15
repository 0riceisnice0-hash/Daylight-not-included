#include "Machines/DNIMachine.h"
#include "Core/DNITypes.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Machines/DNIMachineLinks.h"
#include "Machines/DNIPowerSubsystem.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIMachine"

namespace DNIMachineArt
{
	void Paint(UStaticMeshComponent* Part, const TCHAR* Material)
	{
		if (UMaterialInterface* Found = DNIArt::Material(Material))
		{
			for (int32 Slot = 0; Slot < FMath::Max(1, Part->GetNumMaterials()); ++Slot)
			{
				Part->SetMaterial(Slot, Found);
			}
		}
	}
}

ADNIMachine::ADNIMachine()
{
	PrimaryActorTick.bCanEverTick = true;
	// BUILDER's base starts buildables without ticking and switches ticking off once its landing bounce is over; machines run always.
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 0.f;

	Power = CreateDefaultSubobject<UDNIPowerComponent>(TEXT("Power"));
	Power->SetupAttachment(Root);
	Power->SetRelativeLocation(FVector(0.0, 0.0, 60.0));

	Lamp = MakePart(TEXT("Lamp"), nullptr, false);
	Lamp->SetCastShadow(false);

	Preview = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Preview"));
	Preview->SetupAttachment(Root);
	Preview->SetUsingAbsoluteLocation(true);
	Preview->SetUsingAbsoluteRotation(true);
	Preview->SetUsingAbsoluteScale(true);
	Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Preview->SetCastShadow(false);
	Preview->SetCanEverAffectNavigation(false);

	Icon = CreateDefaultSubobject<USceneComponent>(TEXT("Icon"));
	Icon->SetupAttachment(Root);
	Icon->SetMobility(EComponentMobility::Movable);
	IconBody = MakePart(TEXT("IconBody"), Icon, false);
	IconProngA = MakePart(TEXT("IconProngA"), Icon, false);
	IconProngB = MakePart(TEXT("IconProngB"), Icon, false);
	for (UStaticMeshComponent* Part : { IconBody.Get(), IconProngA.Get(), IconProngB.Get() })
	{
		Part->SetCastShadow(false);
		Part->SetVisibility(false);
	}
}

void ADNIMachine::BeginPlay()
{
	DNIFactoryArt::Dress(Lamp, TEXT("SM_Mac_Lamp"), FVector(10.0), FVector::ZeroVector, TEXT("Sphere"));
	if (!DNIArt::Mesh(TEXT("SM_Mac_Lamp")))
	{
		DNIMachineArt::Paint(Lamp, TEXT("M_Fac_Lamp"));
	}

	// The unplugged icon: a plug with two prongs, glowing amber. FACTORYART's card replaces the stand-in when it exists.
	Icon->SetRelativeLocation(IconHeight);
	if (UStaticMesh* Card = DNIArt::Mesh(TEXT("SM_Mac_Unplugged")))
	{
		IconBody->SetStaticMesh(Card);
		IconProngA->SetStaticMesh(nullptr);
		IconProngB->SetStaticMesh(nullptr);
	}
	else
	{
		UStaticMesh* Cube = DNIArt::Shape(TEXT("Cube"));
		IconBody->SetStaticMesh(DNIArt::Shape(TEXT("Sphere")));
		IconBody->SetRelativeScale3D(FVector(0.16, 0.16, 0.2));
		IconProngA->SetStaticMesh(Cube);
		IconProngB->SetStaticMesh(Cube);
		IconProngA->SetRelativeLocation(FVector(0.0, -4.0, 13.0));
		IconProngB->SetRelativeLocation(FVector(0.0, 4.0, 13.0));
		IconProngA->SetRelativeScale3D(FVector(0.025, 0.025, 0.09));
		IconProngB->SetRelativeScale3D(FVector(0.025, 0.025, 0.09));
	}
	const bool bCard = DNIArt::Mesh(TEXT("SM_Mac_Unplugged")) != nullptr;
	for (UStaticMeshComponent* Part : { IconBody.Get(), IconProngA.Get(), IconProngB.Get() })
	{
		if (!bCard)
		{
			DNIMachineArt::Paint(Part, TEXT("M_Fac_Lamp"));
		}
		Part->SetCustomPrimitiveDataFloat(0, 0.5f);
		Part->SetCustomPrimitiveDataFloat(1, 1.f);
	}
	Icon->SetRelativeScale3D(FVector(0.01));
	if (IsGhost())
	{
		Preview->SetStaticMesh(DNIArt::Shape(TEXT("Sphere")));
		DNIMachineArt::Paint(Preview, TEXT("M_Fac_Lamp"));
		Preview->SetCustomPrimitiveDataFloat(0, 1.f);
		Preview->SetCustomPrimitiveDataFloat(1, 1.f);
	}
	else
	{
		Preview->DestroyComponent();
		Preview = nullptr;
	}
	Super::BeginPlay();
	SetActorTickEnabled(true);

	// Log once per class which art path was taken: FACTORYART meshes or engine-shape stand-ins.
	if (!IsGhost())
	{
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			static TSet<FName> Logged;
			if (Logged.Contains(GetClass()->GetFName()))
			{
				return;
			}
			Logged.Add(GetClass()->GetFName());
			TArray<UStaticMeshComponent*> Parts;
			GetComponents<UStaticMeshComponent>(Parts);
			TArray<FString> Art, Stand;
			for (const UStaticMeshComponent* Part : Parts)
			{
				if (Part->IsA<UInstancedStaticMeshComponent>() || !Part->GetStaticMesh())
				{
					continue;
				}
				const FString Name = Part->GetStaticMesh()->GetName();
				(Name.StartsWith(TEXT("SM_")) ? Art : Stand).AddUnique(Name);
			}
			UE_LOG(LogDNI, Display, TEXT("Machines art: %s uses %s (%d FACTORYART meshes: %s; %d stand-in shapes%s%s)"),
				*GetClass()->GetName(), Stand.Num() == 0 ? TEXT("FACTORYART meshes") : (Art.Num() == 0 ? TEXT("STAND-INS") : TEXT("FACTORYART meshes plus some stand-ins")),
				Art.Num(), *FString::Join(Art, TEXT(", ")), Stand.Num(), Stand.Num() ? TEXT(": ") : TEXT(""), *FString::Join(Stand, TEXT(", ")));
		}));
	}
}

void ADNIMachine::EndPlay(const EEndPlayReason::Type Reason)
{
	Super::EndPlay(Reason);
}

bool ADNIMachine::CanRun() const
{
	return !bSwitchedOff && Power && Power->HasPower();
}

void ADNIMachine::SetSwitchedOff(bool bOff)
{
	if (bSwitchedOff != bOff)
	{
		bSwitchedOff = bOff;
		DNIMachineLinks::PlaySfx(this, bOff ? FName(TEXT("Machine_PowerOff")) : FName(TEXT("Machine_PowerOn")), GetActorLocation(), 0.6f);
	}
}

FIntVector ADNIMachine::GetMachineGrid() const
{
	// The origin is the footprint's bottom centre; a 1 x 1's centre is inside its cell, a 2 x 2's is on a corner, so nudge into the first cell.
	const FVector Feet = GetActorLocation() + FVector(0.0, 0.0, 1.0);
	return DNIMachineLinks::ToGrid(Feet);
}

int32 ADNIMachine::GetMachineRot() const
{
	return DNIMachineLinks::RotOf(GetActorRotation().Yaw);
}

FIntPoint ADNIMachine::GetForward() const
{
	const FIntVector Grid = GetMachineGrid();
	return FIntPoint(Grid.X, Grid.Y) + DNIMachineLinks::Step(GetMachineRot());
}

void ADNIMachine::SetLamp(float State, float Blink)
{
	if (State != LampState)
	{
		LampState = State;
		Lamp->SetCustomPrimitiveDataFloat(0, State);
	}
	if (Blink != LampBlink)
	{
		LampBlink = Blink;
		Lamp->SetCustomPrimitiveDataFloat(1, Blink);
	}
}

void ADNIMachine::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!IsActorTickEnabled())
	{
		SetActorTickEnabled(true); // the base turned it off after the landing bounce
	}
	MachineClock += DeltaTime;
	if (IsGhost())
	{
		UpdatePreview();
		return;
	}
	const int32 Powered = CanRun() ? 1 : 0;
	if (Powered != LastPowered)
	{
		if (LastPowered >= 0 && !bSwitchedOff && bShowsUnplugged)
		{
			DNIMachineLinks::PlaySfx(this, Powered ? FName(TEXT("Machine_PowerOn")) : FName(TEXT("Machine_PowerOff")), GetActorLocation(), 0.7f);
		}
		if (Powered && bShowsUnplugged)
		{
			DNIMachineLinks::Reach(GetWorld(), TEXT("FirstPower"));
		}
		LastPowered = Powered;
	}
	UpdateIcon(DeltaTime);
}

void ADNIMachine::UpdateIcon(float DeltaTime)
{
	const bool bWant = bShowsUnplugged && !bSwitchedOff && Power && !Power->HasPower();
	IconShown = FMath::FInterpTo(IconShown, bWant ? 1.f : 0.f, DeltaTime, bWant ? 6.f : 10.f);
	const bool bVisible = IconShown > 0.02f;
	if (IconBody->IsVisible() != bVisible)
	{
		for (UStaticMeshComponent* Part : { IconBody.Get(), IconProngA.Get(), IconProngB.Get() })
		{
			Part->SetVisibility(bVisible);
		}
	}
	if (!bVisible)
	{
		return;
	}
	// Pops in with a little overshoot, bobs, slowly pulses, and always turns to the player.
	const float Pop = IconShown < 1.f ? FMath::Sin(IconShown * PI * 0.5f) * (1.f + 0.25f * FMath::Sin(IconShown * PI)) : 1.f;
	const float Pulse = 1.f + 0.06f * FMath::Sin(MachineClock * 4.f);
	Icon->SetRelativeScale3D(FVector(Pop * Pulse));
	FVector At = GetActorLocation() + GetActorQuat().RotateVector(IconHeight) + FVector(0.0, 0.0, 4.0 * FMath::Sin(MachineClock * 2.2f));
	FRotator Face = FRotator::ZeroRotator;
	if (const APlayerController* Pc = GetWorld()->GetFirstPlayerController())
	{
		if (Pc->PlayerCameraManager)
		{
			const FVector Eye = Pc->PlayerCameraManager->GetCameraLocation();
			Face = FRotator(0.0, (Eye - At).Rotation().Yaw, 0.0);
		}
	}
	Icon->SetWorldLocationAndRotation(At, Face);
	const float Blink = FMath::Fmod(MachineClock, 1.2f) < 0.8f ? 1.f : 0.35f;
	IconBody->SetCustomPrimitiveDataFloat(1, Blink);
}

void ADNIMachine::UpdatePreview()
{
	if (!Preview || !Power)
	{
		return;
	}
	TArray<FTransform> Beads;
	const FVector Socket = Power->GetComponentLocation();
	const UDNIPowerSubsystem* PowerNet = UDNIPowerSubsystem::Get(this);
	FVector Other;
	const bool bLink = PowerNet && PowerNet->PreviewLink(Socket, Power->Role, Other);
	if (bLink)
	{
		// Beads along the cable it would hang, moving slowly towards the machine.
		TArray<FVector> Points;
		const double Span = FVector::Dist(Socket, Other);
		const int32 Count = FMath::Clamp(FMath::RoundToInt32(Span / 25.0), 4, 40);
		ADNIPowerCables::Sag(Other, Socket, Count, Points);
		const float Shift = FMath::Fmod(MachineClock * 2.f, 1.f);
		for (int32 I = 0; I + 1 < Points.Num(); ++I)
		{
			Beads.Add(FTransform(FQuat::Identity, FMath::Lerp(Points[I], Points[I + 1], double(Shift)), FVector(0.045)));
		}
	}
	// The reach ring on the floor: 8 cells for a pylon, 3 for a generator or battery.
	const double Reach = Power->Role == EDNIPowerRole::Pylon ? UDNIPowerSubsystem::PylonRange
		: (Power->Role == EDNIPowerRole::Generator || Power->Role == EDNIPowerRole::Storage) ? UDNIPowerSubsystem::HubRange : 0.0;
	if (Reach > 0.0)
	{
		const int32 Ring = Reach > 500.0 ? 96 : 40;
		const FVector Centre(Socket.X, Socket.Y, GetActorLocation().Z + 6.0);
		for (int32 I = 0; I < Ring; ++I)
		{
			const double A = 2.0 * PI * (I + FMath::Fmod(MachineClock * 0.5, 1.0)) / Ring;
			Beads.Add(FTransform(FQuat::Identity, Centre + FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * Reach, FVector(0.035)));
		}
	}
	// Green when it would connect; amber for a machine that would stand alone.
	Preview->SetCustomPrimitiveDataFloat(0, bLink || Power->Role == EDNIPowerRole::Generator ? 1.f : 0.5f);
	if (Preview->GetInstanceCount() == Beads.Num())
	{
		Preview->BatchUpdateInstancesTransforms(0, Beads, true, true, true);
	}
	else
	{
		Preview->ClearInstances();
		Preview->AddInstances(Beads, false, true);
	}
}

FText ADNIMachine::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const FText State = DescribeState();
	const UDNIPowerSubsystem* PowerNet = UDNIPowerSubsystem::Get(this);
	const FText Net = PowerNet ? PowerNet->DescribeNetFor(this) : FText::GetEmpty();
	if (bShowsUnplugged)
	{
		return FText::Format(bSwitchedOff ? LOCTEXT("On", "Switch on. {0}. {1}") : LOCTEXT("Off", "Switch off. {0}. {1}"), State, Net);
	}
	return FText::Format(LOCTEXT("Info", "{0}. {1}"), State, Net);
}

void ADNIMachine::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (bShowsUnplugged)
	{
		SetSwitchedOff(!bSwitchedOff);
	}
}

void ADNIMachine::SaveContents(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	Ar << bSwitchedOff;
	SaveMachine(Ar);
}

void ADNIMachine::UpdateTier(FName Upgrade, float DeltaTime, std::initializer_list<FDNITierPart> Parts)
{
	TierClock -= DeltaTime;
	if (TierClock > 0.f)
	{
		return;
	}
	TierClock = 1.f + FMath::FRand() * 0.2f;
	const int32 Tier = DNIMachineLinks::UpgradeLevel(GetWorld(), Upgrade);
	const bool bHigh = Tier >= 2;
	if (ShownTier >= 0 && (ShownTier >= 2) == bHigh)
	{
		ShownTier = Tier;
		return;
	}
	ShownTier = Tier;
	int32 Swapped = 0;
	for (const FDNITierPart& Part : Parts)
	{
		UStaticMesh* Plain = DNIArt::Mesh(Part.Name);
		UStaticMesh* High = DNIArt::Mesh(*FString::Printf(TEXT("%s_T2"), Part.Name));
		if (!Part.Mesh || !Plain || !High)
		{
			continue;
		}
		UStaticMesh* Now = Part.Mesh->GetStaticMesh();
		if (Now != Plain && Now != High)
		{
			continue;
		}
		UStaticMesh* Want = bHigh ? High : Plain;
		if (Now != Want)
		{
			Part.Mesh->SetStaticMesh(Want);
			++Swapped;
		}
	}
	if (Swapped > 0)
	{
		UE_LOG(LogDNI, Log, TEXT("%s: upgrade %s tier %d, %d parts now show the %s meshes"), *GetName(), *Upgrade.ToString(), Tier, Swapped, bHigh ? TEXT("T2") : TEXT("T1"));
	}
}

#undef LOCTEXT_NAMESPACE
