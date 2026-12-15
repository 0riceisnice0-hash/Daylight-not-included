// Turns light into belt movement. Lit, weak and dead read from across the cave: fins of the face, needle and lamp.
#pragma once

#include "Core/DNITypes.h"
#include "Factory/DNIBuildable.h"
#include "DNISolarPanel.generated.h"

UCLASS()
class ADNISolarPanel : public ADNIBuildable, public IDNILightReceiver
{
	GENERATED_BODY()

public:
	ADNISolarPanel();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	virtual void ReceiveLight(const FDNIReceivedLight& Light) override;
	virtual void SaveState(FArchive& Ar) override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;

	/** Light landing on it now, 1 = the whole shaft. */
	float GetLight() const { return Light; }
	/** 0..1 of full belt speed, smoothed over brief interruptions. */
	float GetOutput() const;
	/** Belts it runs at this moment. Set by the factory subsystem. */
	int32 BeltsRun = 0;
	/** Output when power was last shared out. Set by the factory subsystem. */
	float SharedOutput = 0.f;

private:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Stand;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Face;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Needle;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Lamp;
	float Light = 0.f;
	float Smoothed = 0.f;
	float NeedleAt = 0.f;
	float Clock = 0.f;
	int32 LastState = -1;
};
