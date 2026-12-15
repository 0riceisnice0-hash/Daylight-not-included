#pragma once

#include "GameFramework/Actor.h"
#include "Story/DNIAppearance.h"
#include "DNIFarmer.generated.h"

class UDNIFarmerBody;
class UStaticMesh;
class UStaticMeshComponent;

/** Shared by the farmer, the first-person arms and the notice board. */
namespace DNIPuppet
{
	/** Off means no body, no first-person hands, and New game goes straight to the farm. */
	inline constexpr bool bFarmerReady = true;
	/** True when the farmer is switched on and his meshes and motion are in the project. */
	bool HasFarmer();

	/** SM_F_<Name>: farmer parts from /Game/Character/Farmer, the notice board, papers and marble from /Game/Character. Null before import. */
	UStaticMesh* Mesh(const FString& Name);
	UStaticMeshComponent* AddPart(AActor& Owner, USceneComponent* Parent, const FString& MeshName);
	void SwapMesh(UStaticMeshComponent* Part, const FString& MeshName);
	/** Tints every slot the player chooses a colour for, by slot name. */
	void Paint(UStaticMeshComponent* Part, const FDNIAppearance& Look);
}

/** The farmer on the menu stage: Astra's body with idle fidgets, a wave hello and a reaction to each change of clothes. */
UCLASS(NotPlaceable)
class ADNIFarmer : public AActor
{
	GENERATED_BODY()

public:
	ADNIFarmer();

	virtual void Tick(float DeltaTime) override;

	void SetAppearance(const FDNIAppearance& Look);
	/** A reaction to having that thing changed: looks at the boots, wipes his brow and so on. */
	void React(EDNILook Changed);
	void Wave();
	/** World position to look at, normally the camera. */
	void SetLookTarget(const FVector& Target) { LookTarget = Target; }

private:
	void Act(FName Clip);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UDNIFarmerBody> Body;

	FVector LookTarget = FVector::ZeroVector;
	float Clock = 0.f;
	float NextFidget = 7.f;
	/** Until then he looks down at his clothes rather than at the camera. */
	float LookDownUntil = -1.f;
};
