// 1 x 1 timber power pole. Links to every pylon within 8 cells; machines within 8 cells plug into the nearest one.
// Battery: 1 x 1 cabinet that stores surplus power and gives it back when the light fails.
#pragma once

#include "Machines/DNIMachine.h"
#include "DNIPowerPylon.generated.h"

UCLASS()
class DNI_API ADNIPowerPylon : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr double SocketHeight = 260.0;

	ADNIPowerPylon();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

protected:
	virtual FText DescribeState() const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Pole;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Foot;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Arm;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Insulator;
	int32 LastLinks = -1;
	bool bRing = false;
};

UCLASS()
class DNI_API ADNIBattery : public ADNIMachine
{
	GENERATED_BODY()

public:
	static constexpr float CapacityJoules = 6000.f;
	static constexpr float RateWatts = 40.f;

	ADNIBattery();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	float GetCharge01() const { return Power->Capacity > 0.f ? Power->GetStored() / Power->Capacity : 0.f; }

protected:
	virtual void SaveMachine(FArchive& Ar) override;
	virtual FText DescribeState() const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Cabinet;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Window;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Gauge;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Terminal;
	float GaugeShown = 0.f;
	bool bArtGauge = false;
	bool bWasFull = false;
};
