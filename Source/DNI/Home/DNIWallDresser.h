// Wall dressing: moss, hanging roots, glowcap clusters, crystal veins and a few wall lanterns. Walls only: each piece is found by tracing
// into a wall from the spots in DNILayout3 (DNIHollow::WallSpots), so nothing ever lands on the buildable floor. Deterministic.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIWallDresser.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class DNI_API ADNIWallDresser : public AActor
{
	GENERATED_BODY()

public:
	ADNIWallDresser();
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "DNI") int32 Seed = 17;
	/** 1 = the tasteful default. 0 turns it off; 2 is twice as much. */
	UPROPERTY(EditAnywhere, Category = "DNI") float Amount = 1.f;

private:
	UInstancedStaticMeshComponent* Group(const TCHAR* Name, const TCHAR* MeshName);
	bool Hit(const FVector& From, const FVector& Dir, float Depth, FVector& OutPoint, FVector& OutNormal) const;

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Moss;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Roots;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Glow;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Crystal;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Lanterns;
};
