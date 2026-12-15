// Tip tomatoes in at the top; gravity feeds them out of the front one at a time onto a moving belt. Needs no power.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIHopper.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class ADNIHopper : public ADNIBuildable
{
	GENERATED_BODY()

public:
	static constexpr int32 Capacity = 40;

	ADNIHopper();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveState(FArchive& Ar) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	/** Puts up to Count in, returns how many fitted. */
	int32 Fill(int32 InCount);
	int32 GetCount() const { return Held; }
	FIntPoint GetNextCell() const;
	/** Called by the factory subsystem each step. */
	void Feed(float DeltaTime);

	TWeakObjectPtr<class ADNIConveyor> Next;
	int8 NextFrom = 0;

private:
	void ShowPile();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Pile;
	int32 Held = 0;
	float Wait = 0.f;
	float Shake = 0.f;
};
