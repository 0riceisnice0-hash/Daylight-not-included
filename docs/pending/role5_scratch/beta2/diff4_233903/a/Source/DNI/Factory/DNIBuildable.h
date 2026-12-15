// Base of everything factory-like that the player can put down, look at and pick up again.
#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNIBuildable.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

UCLASS(Abstract)
class ADNIBuildable : public AActor, public IDNIInteractable, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNIBuildable();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// IDNIInteractable. F picks it up at full value.
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override { return FText::GetEmpty(); }
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override {}
	virtual FText GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void AltInteract(APawn* Player, UPrimitiveComponent* Part) override;

	// IDNISaveable. Player-built, so there is no fixed id.
	virtual void SaveState(FArchive& Ar) override;

	/** What is inside or on top, returned to the player along with the building. */
	virtual void GetContents(TArray<FDNIStack>& Out) const {}
	/** Called after GetContents has been handed over, right before the actor goes away. */
	virtual void ClearContents() {}

	/** True for the throw-away copy the ghost is made from: no registering, no sounds. */
	bool IsGhost() const { return ActorHasTag(TEXT("DNIGhost")); }

protected:
	UStaticMeshComponent* MakePart(const TCHAR* Name, USceneComponent* Parent = nullptr, bool bCollides = true);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Root;
};

namespace DNIFactoryArt
{
	/** Where a tomato's middle sits when it is drawn at belt size. */
	inline constexpr double FruitScale = 1.55;
	inline constexpr double FruitRadius = 5.4 * FruitScale;
	/** Fruit transform with its underside at At. */
	FTransform FruitAt(const FVector& At, const FQuat& Tilt, double Scale = FruitScale);
	/** Sets fruit mesh and ripe material. */
	void DressFruit(class UInstancedStaticMeshComponent* Component);
	/** Null when missing. */
	UStaticMesh* Mesh(const TCHAR* Name);
	UMaterialInterface* Material(const TCHAR* Name);
	/** The mesh, or an engine shape of this size (cm) and centre until the art exists. */
	void Dress(UStaticMeshComponent* Component, const TCHAR* Name, const FVector& GreySize, const FVector& GreyCentre, const TCHAR* GreyShape = TEXT("Cube"));
	/** Plays /Game/Sounds/<Name> if it was imported. */
	void Play(const UObject* World, const TCHAR* Name, const FVector& At, float Volume = 1.f, float Pitch = 1.f);
}
