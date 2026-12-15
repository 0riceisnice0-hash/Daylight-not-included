// Power networks: who is linked to whom, the cables between them, and supply against demand per network ten times a second.
// Links follow from positions alone, so nothing about them is saved; batteries save their own charge.
#pragma once

#include "GameFramework/Actor.h"
#include "Machines/DNIPowerComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIPowerSubsystem.generated.h"

class UInstancedStaticMeshComponent;

/** What a network is doing, for hints and the HUD. Watts, joules. */
struct FDNIPowerNetInfo
{
	float Supply = 0.f;      // made by generators now
	float Demand = 0.f;      // asked for by machines now
	float Delivered = 0.f;   // given to machines (supply + battery, at most demand)
	float Stored = 0.f;      // in batteries
	float Capacity = 0.f;
	float Charging = 0.f;    // into batteries (+) or out (-)
	int32 Nodes = 0;
	int32 Generators = 0;
	int32 Consumers = 0;
	int32 Batteries = 0;
	int32 Pylons = 0;
	/** Delivered / Demand, 1 when nothing asks. */
	float Factor() const { return Demand > 0.f ? FMath::Clamp(Delivered / Demand, 0.f, 1.f) : 1.f; }
};

/** Draws every cable: one instanced mesh for dead cables, one for live ones. Holds no game state. */
UCLASS(NotPlaceable, Transient)
class ADNIPowerCables : public AActor
{
	GENERATED_BODY()

public:
	ADNIPowerCables();
	virtual void BeginPlay() override;

	struct FCable
	{
		FVector A, B;
		bool bLive = false;
	};
	void Draw(const TArray<FCable>& Cables);

	/** Points along a hanging cable from A to B, ends included. */
	static void Sag(const FVector& A, const FVector& B, int32 Segments, TArray<FVector>& Out);

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Dead;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Live;
};

UCLASS()
class DNI_API UDNIPowerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Pylon reach, cm. */
	static constexpr double PylonRange = 800.0;
	/** Generator and battery built-in socket reach, cm. */
	static constexpr double HubRange = 300.0;
	/** Network steps per second. */
	static constexpr float StepRate = 10.f;

	static UDNIPowerSubsystem* Get(const UObject* WorldContext);

	void Register(UDNIPowerComponent* Node);
	void Unregister(UDNIPowerComponent* Node);
	/** Something moved or changed role: links are worked out again before the next step. */
	void MarkDirty() { bDirty = true; }

	bool GetNetInfo(int32 NetworkId, FDNIPowerNetInfo& Out) const;
	bool GetNetInfoFor(const AActor* Actor, FDNIPowerNetInfo& Out) const;
	/** "Network: 64 W made, 11 W used" or "Not connected: put a pylon within 8 cells". */
	FText DescribeNetFor(const AActor* Actor) const;

	/** Where a node of this role standing with its socket at SocketAt would link to. False when it would link to nothing. */
	bool PreviewLink(const FVector& SocketAt, EDNIPowerRole Role, FVector& OutOtherEnd) const;

	/** Works out links now if anything changed, then one balance step. Tick calls it; tests may too. */
	void Step(float DeltaTime);
	/** Links now, without a balance step. */
	void RebuildNow() { Rebuild(); }

	int32 GetNetworkCount() const { return Nets.Num(); }
	int32 GetLinkCount() const { return Links.Num(); }
	int32 GetNodeCount() const { return Nodes.Num(); }
	/** Milliseconds the last rebuild and step took. */
	double LastRebuildMs = 0.0;
	double LastStepMs = 0.0;

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FLink
	{
		int32 A = INDEX_NONE;
		int32 B = INDEX_NONE;
	};
	struct FNet
	{
		TArray<int32> Members;
		FDNIPowerNetInfo Info;
		bool bLive = false;
	};

	void Rebuild();
	void Balance(float DeltaTime);
	void DrawCables();
	void DrawDebug() const;
	FVector SocketOf(int32 Node) const;

	TArray<TWeakObjectPtr<UDNIPowerComponent>> Nodes;
	TArray<FLink> Links;
	TArray<FNet> Nets;
	UPROPERTY(Transient) TObjectPtr<ADNIPowerCables> Cables;
	float Clock = 0.f;
	bool bDirty = true;
	bool bCablesDirty = true;
};
