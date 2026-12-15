// Base of every MACHINES buildable: a power node, a status lamp, the floating unplugged icon, E to switch it off and on.
#pragma once

#include "Factory/DNIBuildable.h"
#include "Machines/DNIPowerComponent.h"
#include "DNIMachine.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

namespace DNIMachineArt
{
	/** Puts /Game/Materials/<Material> on every slot, if it exists. */
	DNI_API void Paint(UStaticMeshComponent* Part, const TCHAR* Material);
}

/** A part and the FACTORYART mesh it shows at tier 1; tier 2 shows <Name>_T2. */
struct FDNITierPart
{
	UStaticMeshComponent* Mesh = nullptr;
	const TCHAR* Name = nullptr;
};

UCLASS(Abstract)
class DNI_API ADNIMachine : public ADNIBuildable
{
	GENERATED_BODY()

public:
	ADNIMachine();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;

	UDNIPowerComponent* GetPower() const { return Power; }
	/** Switched on by the player and getting enough power. */
	bool CanRun() const;
	bool IsSwitchedOff() const { return bSwitchedOff; }
	void SetSwitchedOff(bool bOff);

	/** Grid position of the footprint's first cell, and the cell straight ahead of it. */
	FIntVector GetMachineGrid() const;
	int32 GetMachineRot() const;
	FIntPoint GetForward() const;

	/** For the self-test: pretend this much time passed. */
	virtual void Simulate(float DeltaTime) { Tick(DeltaTime); }

protected:
	/** Its own state after the base's. Start with a version number. */
	virtual void SaveMachine(FArchive& Ar) {}
	/** One-line state for the hint, e.g. "Picking". */
	virtual FText DescribeState() const { return FText::GetEmpty(); }
	/** Lamp: 0 red (no power), 0.5 amber (idle or waiting), 1 green (working). Blink 0..1. */
	void SetLamp(float State, float Blink = 1.f);
	/** Where the unplugged icon floats, relative to the actor. */
	FVector IconHeight = FVector(0.0, 0.0, 150.0);
	/** Shows the icon when a consumer has too little power. Generators and pylons never show it. */
	bool bShowsUnplugged = true;

	/** Upgrade looks: about once a second reads PROGRESSION's tier for Upgrade; at tier 2 or more each part showing FACTORYART's
	 *  mesh Name swaps to Name_T2 (same pivots and sockets), and back below 2. Parts on stand-ins are left alone. */
	void UpdateTier(FName Upgrade, float DeltaTime, std::initializer_list<FDNITierPart> Parts);
	int32 GetShownTier() const { return ShownTier; }

	/** Sets the footprint on BUILDER's base, if it has one yet. */
	template <class TSelf>
	static void SetFootprintOf(TSelf* Self, const FIntVector& Size)
	{
		if constexpr (requires(TSelf* S) { S->Footprint.Size = FIntVector(); })
		{
			Self->Footprint.Size = Size;
		}
	}

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDNIPowerComponent> Power;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Lamp;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Icon;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> IconBody;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> IconProngA;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> IconProngB;

	/** Placement ghost only: beads along the cable it would get, and a ring showing its reach. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Preview;

	float MachineClock = 0.f;
	bool bSwitchedOff = false;

private:
	void UpdateIcon(float DeltaTime);
	void UpdatePreview();
	float IconShown = 0.f;
	float TierClock = 0.f;
	int32 ShownTier = -1;
	int32 LastPowered = -1;
	float LampState = -1.f;
	float LampBlink = -1.f;
};
