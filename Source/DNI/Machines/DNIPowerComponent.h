// One node of a power network. Add it to any actor: it joins a network by itself and leaves when the actor goes.
// Its location is where cables attach. See docs/design/MACHINES.md.
#pragma once

#include "Components/SceneComponent.h"
#include "DNIPowerComponent.generated.h"

UENUM(BlueprintType)
enum class EDNIPowerRole : uint8
{
	/** Uses power (harvester, sprinkler). */
	Consumer,
	/** Makes power (solar generator). Also a small hub: things within LinkCells plug straight into it. */
	Generator,
	/** Stores power (battery). Also a small hub. */
	Storage,
	/** Carries power: links to every pylon in reach, and everything in reach links to it. */
	Pylon
};

UCLASS(ClassGroup = DNI, meta = (BlueprintSpawnableComponent))
class DNI_API UDNIPowerComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	/** A machine with less than this share of what it asks for stops and shows the unplugged icon. */
	static constexpr float RunFactor = 0.25f;

	UDNIPowerComponent();

	UPROPERTY(EditAnywhere, Category = "DNI|Power") EDNIPowerRole Role = EDNIPowerRole::Consumer;
	/** Hub reach in cells (cable socket to cable socket). Pylon 8, generator and battery 3, consumers 0. */
	UPROPERTY(EditAnywhere, Category = "DNI|Power") float LinkCells = 0.f;
	/** Storage only: joules it holds when full, and the most it takes or gives per second. */
	UPROPERTY(EditAnywhere, Category = "DNI|Power") float Capacity = 0.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Power") float MaxRate = 40.f;

	/** Consumer: watts it wants this moment. */
	void SetDemand(float Watts) { Demand = FMath::Max(0.f, Watts); }
	/** Generator: watts it makes this moment. */
	void SetSupply(float Watts) { Supply = FMath::Max(0.f, Watts); }
	float GetDemand() const { return Demand; }
	float GetSupply() const { return Supply; }

	/** 0..1: share of its demand delivered in the last step. Hubs and pylons: 1 when their network carries any power. */
	float GetPowerFactor() const { return Factor; }
	/** Enough to run. A consumer asking for nothing has power if its network has any. */
	bool HasPower() const { return Factor >= RunFactor; }
	/** INDEX_NONE when linked to nothing. */
	int32 GetNetworkId() const { return NetworkId; }
	bool IsConnected() const { return NetworkId != INDEX_NONE && bLinked; }

	/** Storage: joules held now, and watts flowing in (+) or out (-) in the last step. */
	float GetStored() const { return Stored; }
	void SetStored(float Joules) { Stored = FMath::Clamp(Joules, 0.f, Capacity); }
	float GetFlow() const { return Flow; }

	/** After the owner moved: links are worked out again. */
	void Relink();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class UDNIPowerSubsystem;

	float Demand = 0.f;
	float Supply = 0.f;
	float Stored = 0.f;
	float Flow = 0.f;
	float Factor = 0.f;
	int32 NetworkId = INDEX_NONE;
	/** Has at least one cable. */
	bool bLinked = false;
	bool bRegistered = false;
};
