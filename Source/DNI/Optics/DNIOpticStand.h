// Base of every placed optic (mirror, beam splitter, prism, diffuser, lens): a grid buildable that light interacts with and the player can aim.
#pragma once

#include "Core/DNITypes.h"
#include "Factory/DNIBuildable.h"
#include "Optics/DNIAimable.h"
#include "DNIOpticStand.generated.h"

class ULineBatchComponent;
class USoundBase;
class UStaticMeshComponent;

UCLASS(Abstract)
class DNI_API ADNIOpticStand : public ADNIBuildable, public IDNIOpticalSurface, public IDNIAimable
{
	GENERATED_BODY()

public:
	ADNIOpticStand();

	/** Called once when a player has just built it, never for a load. The head swings up and settles; if it stands in light it aims itself. */
	virtual void OnPlaced(APawn* Player) override;

	/** The base writes its header, then SaveContents, which writes the aim. Subclasses override SaveAim. */
	virtual void SaveContents(FArchive& Ar) override;
	virtual void SaveAim(FArchive& Ar) {}

	// IDNIInteractable: E aims (aim mode), F picks up (the buildable base).
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	// IDNIOpticalSurface and IDNIAimable are completed by the subclasses.
	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override {}
	virtual FVector GetHeadLocation(int32 Head) const override { return GetActorLocation() + FVector(0.0, 0.0, PivotHeight); }
	virtual FVector GetBeamDirection(int32 Head) const override { return GetActorForwardVector(); }
	virtual void AimBeam(int32 Head, const FVector& Direction) override {}

	/** Direction of the strongest light arriving at the optic in the last solve, or the source's when it is dark. */
	FVector GetIncomingDirection(float* OutPower = nullptr) const;

	/** Turn to something sensible for light arriving along Incoming: back towards the farm, low. */
	virtual void AutoAim(const FVector& Incoming);

	/** dni.Beam.Debug 2: glass outline, normal and aim. */
	virtual void DrawOpticDebug(ULineBatchComponent* Lines) const;

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Stand") float PivotHeight = 150.f;

	/** The stand telescopes: when placed, the head rises or drops (within these, cm above the floor) to meet the light crossing its cell. */
	static constexpr float MinPivot = 45.f;
	static constexpr float MaxPivot = 195.f;
	virtual bool FitsHeightToLight() const { return true; }
	/** Lowest head height for this optic: its glass must clear the floor. */
	virtual float GetMinPivot() const { return MinPivot; }

	/** Move the head to the height that catches the most light in the last solve. True if it found light. */
	bool FitHeightToLight();
	UPROPERTY(EditAnywhere, Category = "Stand") float FootRadius = 30.f;

	/** How far ahead an auto-aimed beam should land, cm. */
	UPROPERTY(EditAnywhere, Category = "Stand") float AutoAimReach = 700.f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Move everything above the foot to match the aim plus the current swing, and ask for a solve. */
	virtual void ApplyAim() {}
	/** Build or re-fit the meshes to PivotHeight and the part sizes. */
	virtual void ApplyMeshes() {}
	void RequestSolve() const;

	/** Meshes and materials are only loaded for actors in a game world: never for class defaults or in the editor's level build,
	 * where a loaded material would be held and the material script could no longer rebuild it. */
	bool CanDress() const;

	/** Degrees the head is still swinging after being placed, and how far it still has to rise. Both end at exactly 0. */
	float GetSwing() const { return Swing; }
	float GetDrop() const { return Drop; }

	/** A query-only box that answers the LightBeam and Visibility channels and nothing else. */
	static void MakeSensor(class UShapeComponent* Shape);
	/** A visible part: blocks the player, but light passes it (only sensors answer light). */
	static void MakeVisible(UStaticMeshComponent* Mesh);

	UPROPERTY(VisibleAnywhere, Category = "Stand") TObjectPtr<USceneComponent> FloorRoot;
	UPROPERTY(VisibleAnywhere, Category = "Stand") TObjectPtr<UStaticMeshComponent> Base;

private:
	float SettleTime = -1.f;
	float Swing = 0.f;
	float Drop = 0.f;
	/** Solve count after which auto-aim looks at the light, or -1. */
	int32 AutoAimAfterSolve = -1;
	float AutoAimWait = 0.f;
};
