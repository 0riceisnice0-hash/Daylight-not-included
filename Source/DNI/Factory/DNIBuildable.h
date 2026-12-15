// Base of everything the player builds: beds, belts, machines, optics, structures, decor. It stands on the grid and claims its cells.
#pragma once

#include "Core/DNIGame.h"
#include "Factory/DNIGrid.h"
#include "GameFramework/Actor.h"
#include "DNIBuildable.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

UCLASS(Abstract)
class DNI_API ADNIBuildable : public AActor, public IDNIInteractable, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNIBuildable();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	// ---------------------------------------------------------------- the grid
	const FDNIFootprint& GetFootprint() const { return Footprint; }
	/** Own-frame back-left cell of the lowest level. */
	FIntVector GetGrid() const;
	int32 GetLevel() const { return GetGrid().Z; }
	/** The level a deck on top of it is at. */
	int32 GetTopLevel() const { return GetLevel() + Footprint.Size.Z; }
	/** 0..3 quarter turns: 0 faces +X. */
	int32 GetRot() const { return DNIGrid::RotOf(GetActorRotation().Yaw); }
	FIntPoint GetFacing() const { return DNIGrid::Step(GetRot()); }
	TArray<FIntVector> GetCells() const;
	/** A cell next to it on the same level changed (something was built or removed). Beds pick their merge pieces here. */
	virtual void OnNeighbourChanged() {}

	// ---------------------------------------------------------------- building
	/** Called once, right after a player has placed it (never on load). Plays the landing by default. */
	virtual void OnPlaced(APawn* Player);
	/** Bounce, dust puff and sound. */
	void PlayLanding();
	/** False with a reason when it may not be picked up right now. */
	virtual bool CanPickUp(FText& Why) const;
	/** Coins paid for it, refunded on pick-up. */
	int32 GetPaid() const { return Paid; }
	/** How many of its item came out of the bag for it; they go back to the bag on pick-up. */
	int32 GetBagUnits() const { return BagUnits; }
	void SetPaid(int32 Coins, int32 InBagUnits) { Paid = Coins; BagUnits = InBagUnits; }

	/** What is inside or on top, returned to the player along with the building. */
	virtual void GetContents(TArray<FDNIStack>& Out) const {}
	/** Called after GetContents has been handed over, right before the actor goes away. */
	virtual void ClearContents() {}

	/** True for the throw-away copy the ghost is made from: no registering, no sounds. */
	bool IsGhost() const { return ActorHasTag(TEXT("DNIGhost")); }
	/** Ticks all the time once in the world (not only for the landing bounce). See bKeepsTicking. */
	bool KeepsTicking() const { return bKeepsTicking; }
	/** The landing bounce is playing. */
	bool IsLanding() const { return LandTime >= 0.f; }

	// ---------------------------------------------------------------- IDNIInteractable. F picks it up at full value.
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override { return FText::GetEmpty(); }
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override {}
	virtual FText GetAltHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void AltInteract(APawn* Player, UPrimitiveComponent* Part) override;

	// ---------------------------------------------------------------- IDNISaveable. Player-built, so there is no fixed id.
	/** Writes the base's own data, then SaveContents. Subclasses may override either; an override of SaveState calls Super first. */
	virtual void SaveState(FArchive& Ar) override;
	virtual void SaveContents(FArchive& Ar) {}

protected:
	UStaticMeshComponent* MakePart(const TCHAR* Name, USceneComponent* Parent = nullptr, bool bCollides = true);

	/** Set in the constructor. Origin = bottom centre of the footprint. */
	FDNIFootprint Footprint;

	/**
	 * True (the default): Tick runs from BeginPlay on, for good (machines, optics, beds, lamps). False: Tick runs only while the
	 * landing bounce plays, then switches off. Belts, crates, structures and plain decor set it false in their constructor, so a
	 * thousand belts cost nothing. Ghosts never keep ticking. Set it in the constructor; do not toggle tick yourself for this.
	 */
	bool bKeepsTicking = true;
	/** Ghosts (the placement preview) tick too, for previews drawn in Tick (machines' cable beads and reach ring). Off by default. */
	bool bGhostTicks = false;

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> Root;
	/** Everything visible hangs off this, so the landing can bounce it without moving the actor. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<USceneComponent> LandingPivot;

private:
	int32 Paid = 0;
	int32 BagUnits = 0;
	float LandTime = -1.f;
	bool bClaimed = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FDNIOnLanded, AActor* /*Built*/, const FVector& /*Where*/);

namespace DNIFactoryArt
{
	/** Fires whenever a building lands: LOOK hangs the dust puff on it. */
	DNI_API FDNIOnLanded& OnLanded();

	/** Scale of an item drawn on a belt. */
	inline constexpr double FruitScale = 1.55;
	/** Transform for a tomato-sized item with its underside at At. */
	FTransform FruitAt(const FVector& At, const FQuat& Tilt, double Scale = FruitScale);
	/** The mesh an item rides a belt as; tomato or a sphere until CROPS' mesh exists. Cached. */
	UStaticMesh* BeltMesh(FName Item, bool& bOutTomatoStyle);
	/** Null when missing. */
	UStaticMesh* Mesh(const TCHAR* Name);
	UMaterialInterface* Material(const TCHAR* Name);
	/** The first of the names that exists, or an engine shape of this size (cm) and centre until the art exists. Returns the name used or null. */
	const TCHAR* DressAny(UStaticMeshComponent* Component, std::initializer_list<const TCHAR*> Names, const FVector& GreySize, const FVector& GreyCentre, const TCHAR* GreyShape = TEXT("Cube"));
	/** One name; kept for the lift. */
	void Dress(UStaticMeshComponent* Component, const TCHAR* Name, const FVector& GreySize, const FVector& GreyCentre, const TCHAR* GreyShape = TEXT("Cube"));
	/** Sets fruit mesh and ripe material (the lift's load). */
	void DressFruit(class UInstancedStaticMeshComponent* Component);
	/** Through AUDIO's PlaySfx. Names starting "S_" are old asset names, played straight from /Game/Sounds. */
	void Play(const UObject* World, FName Sfx, const FVector& At, float Volume = 1.f, float Pitch = 1.f);
}
