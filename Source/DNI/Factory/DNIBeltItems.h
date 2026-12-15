// Draws every item that rides a belt or hops through the air: one instanced mesh per kind. Holds no game state: the belts own the items.
#pragma once

#include "GameFramework/Actor.h"
#include "DNIBeltItems.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

UCLASS(NotPlaceable, Transient)
class ADNIBeltItems : public AActor
{
	GENERATED_BODY()

public:
	ADNIBeltItems();

	/** A short tumble through the air, purely for the eye. Tomato unless Item says otherwise. */
	void Hop(const FVector& From, const FVector& To, float Seconds = 0.4f, float Delay = 0.f, FName Item = NAME_None);

	/** Start of a frame: forget last frame's items. */
	void Begin();
	/** One item riding right now. */
	void Add(FName Item, const FTransform& Where);
	/** End of a frame: hops move on and everything is drawn. */
	void Finish(float DeltaTime);

	int32 NumDrawn() const { return Drawn; }

	/** Support pillars: replaces all of them. */
	void SetSupports(const TArray<struct FDNISupport>& Supports);

private:
	struct FKind
	{
		TObjectPtr<UInstancedStaticMeshComponent> Mesh;
		TArray<FTransform> Now;
		bool bTomatoStyle = true;
	};
	FKind& KindOf(FName Item);

	struct FHop { FVector From, To; float Time, Seconds; FName Item; };
	TArray<FHop> Hops;
	TMap<FName, FKind> Kinds;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Pillars;
	UInstancedStaticMeshComponent* PillarPart(int32 Index, UStaticMesh* Mesh);
	int32 Drawn = 0;
};
