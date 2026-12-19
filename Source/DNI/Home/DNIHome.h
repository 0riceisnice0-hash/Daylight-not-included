// The home: hut, furniture, lanterns, fence, the bed's Rest, and the things that live there (cat, moths, wall dressing).
// One actor does it all: level_world places ONE ADNIHome at DNIHollow::HutPos (yaw 0: the door faces -X). See docs/design/HOME.md.
#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNIHome.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class DNI_API ADNIHome : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNIHome();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** E on the bed: Rest. */
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	/** Where the player wakes: beside the bed, facing it. World space. */
	FVector GetWakePoint() const;
	/** World position of a hut-local point. */
	FVector Local(float X, float Y, float Z = 0.f) const { return GetActorTransform().TransformPosition(FVector(X, Y, Z)); }

	/** The lantern lights are here for now; set false once LOOK's rig carries them (it reads the positions from docs/design/HOME.md). */
	UPROPERTY(EditAnywhere, Category = "DNI") bool bOwnLights = true;
	UPROPERTY(EditAnywhere, Category = "DNI") bool bSpawnCat = true;
	UPROPERTY(EditAnywhere, Category = "DNI") bool bSpawnMoths = true;
	UPROPERTY(EditAnywhere, Category = "DNI") bool bSpawnWallDressing = true;
	UPROPERTY(EditAnywhere, Category = "DNI") bool bBuildFence = true;
	UPROPERTY(EditAnywhere, Category = "DNI") bool bFurnish = true;

private:
	UStaticMeshComponent* AddPart(const TCHAR* Name, const TCHAR* Mesh, FVector Loc, float Yaw = 0.f, bool bCollide = true);
	UPointLightComponent* AddLight(const TCHAR* Name, FVector Loc, float Intensity, float Radius, FLinearColor Colour, bool bShadow);
	void LoadMeshes();
	void BuildFence();

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UBoxComponent> BedBox;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Fence;
	TArray<TPair<UStaticMeshComponent*, const TCHAR*>> MeshParts;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<float> LightBase;
	TArray<float> LightSeed;
	UPROPERTY() TObjectPtr<UPointLightComponent> StoveGlow;
	float Clock = 0.f;
};
