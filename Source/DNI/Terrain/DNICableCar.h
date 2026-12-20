// TERRAIN (20 Dec 2026): the quick way between town and the first ridge (brief: "a quick way between the first ridge and town so the
// scale feels impressive rather than making every adjustment a commute"). A fictional aerial tramway in the spirit of Rjukan's real
// Krossobanen: two cabins on two track ropes, counter-running, so there is always a cabin waiting at your end after any ride.
// E on a cabin (or its station) rides it; the ride takes TravelSeconds (~40 s for ~0.7 km and ~440 m up), you can look around the whole way.
// Placed by tools/valley_build.py: the actor sits at the bottom station, TopStation is the top station's floor in world space.
#pragma once

#include "CoreMinimal.h"
#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNICableCar.generated.h"

class UStaticMeshComponent;

UCLASS()
class DNI_API ADNICableCar : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNICableCar();

	/** World position of the top station's platform floor (the actor's own location is the bottom station's floor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CableCar") FVector TopStation = FVector(0.0, -55000.0, 44000.0);
	/** Seconds for one ride end to end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CableCar", meta = (ClampMin = 5)) float TravelSeconds = 40.f;
	/** Rope sag at mid-span as a fraction of the span. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CableCar") float Sag = 0.025f;
	/** Height of the rope above each station floor (the cabin hangs below it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CableCar") float TowerHeight = 1200.f;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaTime) override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	/** True while a ride is under way. */
	UFUNCTION(BlueprintCallable, Category = "CableCar") bool IsMoving() const { return bMoving; }
	/** Rides Player from whichever station is nearer to the other one (tests and console). */
	UFUNCTION(BlueprintCallable, Category = "CableCar") void Ride(APawn* Player);
	/** dni.CableCar.Ride: for scripted shots. */
	static ADNICableCar* Find(const UObject* WorldContext);

protected:
	virtual void BeginPlay() override;

private:
	FVector RopePoint(int32 Track, float S) const;      // S 0 = bottom, 1 = top
	FVector CabinFloor(int32 Cabin) const;               // where the cabin's floor is now
	void Layout();
	void PlaceCabins();
	bool PlayerAtTop(const APawn* Player) const;

	UPROPERTY(VisibleAnywhere, Category = "CableCar") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "CableCar") TObjectPtr<UStaticMeshComponent> BottomDeck;
	UPROPERTY(VisibleAnywhere, Category = "CableCar") TObjectPtr<UStaticMeshComponent> TopDeck;
	UPROPERTY(VisibleAnywhere, Category = "CableCar") TArray<TObjectPtr<UStaticMeshComponent>> Towers;
	UPROPERTY(VisibleAnywhere, Category = "CableCar") TArray<TObjectPtr<UStaticMeshComponent>> Ropes;
	UPROPERTY(VisibleAnywhere, Category = "CableCar") TArray<TObjectPtr<UStaticMeshComponent>> CabinParts;
	UPROPERTY(VisibleAnywhere, Category = "CableCar") TArray<TObjectPtr<USceneComponent>> Cabins;

	TWeakObjectPtr<APawn> Rider;
	int32 RiderCabin = 0;
	float T = 0.f;          // 0: cabin 0 at the bottom, cabin 1 at the top. 1: the other way round.
	float From = 0.f, To = 0.f, Elapsed = 0.f;
	bool bMoving = false;
};
