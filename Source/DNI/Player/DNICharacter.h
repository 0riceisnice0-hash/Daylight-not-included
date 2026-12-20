#pragma once

#include "Core/DNIGame.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Story/DNIFarmerArms.h"
#include "DNICharacter.generated.h"

class UCameraComponent;
class UDNIFarmerBody;
class UDNIHandMirrorComponent;
class UDNIPlacementComponent;
class UInstancedStaticMeshComponent;
class USoundBase;
class UStaticMeshComponent;

/** What is in the farmer's hands right now. */
enum class EDNIHeldTool : uint8 { Nothing, HandMirror, WateringCan, Seed, Produce, Buildable };

/**
 * The farmer: a first-person body, a bag, and the tools. The controller passes on buttons; what they do is decided here,
 * in functions that could each become a server call.
 */
UCLASS()
class DNI_API ADNICharacter : public ACharacter, public IDNISaveable
{
	GENERATED_BODY()

public:
	ADNICharacter(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;

	// State
	UDNIInventoryComponent* GetInventory() const { return Inventory; }
	UDNIPlacementComponent* GetPlacement() const { return Placement; }
	UDNIHandMirrorComponent* GetHandMirror() const { return HandMirror; }
	UDNIFarmerArms* GetArms() const { return Arms; }
	/** OPTICS' aim mode component, or null until that header exists. Use DNIAim:: in the controller to call it. */
	UActorComponent* GetAimModeComponent() const { return AimMode; }
	UCameraComponent* GetCamera() const { return Camera; }
	EDNIHeldTool GetHeldTool() const { return Tool; }
	/** 0 empty .. 1 full. */
	float GetWaterFraction() const { return Water; }
	bool IsPouring() const { return bPouring; }
	/** Light on the raised hand mirror; 1 = the whole shaft. */
	float GetHandMirrorLight() const;

	// Actions
	/** Both hands on a piece of equipment: tools go down. */
	void SetHandsBusy(bool bBusy);
	/** Left mouse. True if it did something at once. */
	bool PressUse();
	void ReleaseUse();
	/** Right mouse: steadier aim. */
	void SetSteady(bool bInSteady) { bSteady = bInSteady; }
	void RefillCan();
	/** Can contents in whole waterings (a full can is about 6). */
	float GetWaterings() const;
	/** C or Ctrl held. Standing back up waits for headroom. */
	void SetCrouchHeld(bool bHeld);
	void PlayHandMotion(EDNIHandMotion Motion);
	/** Puts the player back at the start of the terrace with everything they carry. */
	void ReturnToTerrace(bool bFade = true);
	virtual void PossessedBy(AController* NewController) override;
	/** Where a fall, or Rest, puts the player: the hut bed once they have slept in it. */
	void GetRespawn(FVector& OutFeet, FRotator& OutFacing) const;
	/** The hut bed's E: sets the respawn point, tops up the can and saves. */
	void RestAtBed(const FVector& BedFeet, float BedYaw);

	// IDNISaveable. Only what the save system does not already keep for the player.
	virtual FName GetSaveId() const override { return SaveId; }
	virtual void SaveState(FArchive& Ar) override;

	// SIBLINGS (valley): two authored characters share this class, Ingrid in the yard and Tor at the mirror station (Siblings/DNISiblings).
	/** Where a fall or the start puts this one (unless a bed is set; for a second character, always): overrides the map's PlayerStart. */
	void SetHome(const FVector& Feet, const FRotator& Facing) { bHasHome = true; HomeFeet = Feet; HomeFacing = Facing; }
	bool HasHome() const { return bHasHome; }
	/** Already standing where they belong: their first possession must not move them to the start. */
	void SkipStartPlacement() { bStartPlaced = true; }
	/** A second character needs its own save id for its tools (water, bed). Default "PlayerTools". */
	void SetSaveId(FName Id) { SaveId = Id; }
	/** Their own face and clothes instead of the customised farmer's. Before or after BeginPlay. */
	void SetLook(const FDNIAppearance& Look);
	/** Set before BeginPlay (deferred spawn): false = starts with an empty bag. */
	bool bGiveStartingKit = true;

	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float JogSpeed = 450.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float EyeHeight = 158.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float CrouchEyeHeight = 95.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float CrouchSpeed = 250.f;
	/** Where the body stands from the capsule centre line, cm: back a little so the boots show ahead when looking down. */
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float BodyBack = 14.f;
	/** Camera pitch (degrees, down is negative) below which the body shows. */
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float BodyShowPitch = -32.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float StrideLength = 140.f;
	/** Nothing the player may stand on is lower than this, or further out. */
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float LowestFeet = -250.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float FurthestX = 4500.f;

	/** Seconds of pouring in a full can. */
	UPROPERTY(EditAnywhere, Category = "DNI|Water") float CanSeconds = 6.6f;
	/** Share of a spot soaked per second of pouring. */
	UPROPERTY(EditAnywhere, Category = "DNI|Water") float SoakPerSecond = 2.f;
	/** One click pours this long, enough for a whole soaking. The water needs a moment to get there. */
	UPROPERTY(EditAnywhere, Category = "DNI|Water") float ShortestPour = 1.1f;

	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> FootstepSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> RefillSound;

private:
	void GiveStartingKit();
	FVector HeldBob(double Amount) const;
	EDNIHeldTool ToolFor(const FDNIStack& Stack) const;
	void UpdateTool(float DeltaSeconds);
	void ShowTool(EDNIHeldTool NewTool);
	void UpdateHandMirror();
	void UpdatePouring(float DeltaSeconds);
	void DrawStream(const FVector& From, const FVector& To, float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDNIInventoryComponent> Inventory;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDNIPlacementComponent> Placement;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDNIFarmerArms> Arms;

	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UDNIHandMirrorComponent> HandMirror;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> MirrorMesh;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<USceneComponent> MirrorGrip;

	/** At the can's top handle, so it tips about the hand. */
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<USceneComponent> CanPivot;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> CanMesh;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<USceneComponent> CanGrip;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<USceneComponent> CanRose;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UInstancedStaticMeshComponent> Stream;

	/** The water in the can, a cylinder fitted inside the can mesh whose height follows the level. */
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> CanWater;
	/** The farmer's own body, seen only when looking down. Head hidden from the owner. */
	UPROPERTY(Transient) TObjectPtr<UDNIFarmerBody> Body;
	void UpdateBody();
	void UpdateCanWater();

	/** Build mode (B menu open, or placing): a claw hammer in the right hand. Head along the pivot's +X, handle down its -Z. */
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<USceneComponent> HammerPivot;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> HammerHandle;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> HammerHead;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> HammerClaw;
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<USceneComponent> HammerGrip;
	void UpdateHammer(float DeltaSeconds);
	bool IsInBuildMode() const;
	float HammerSwing = 0.f;        // 1 just struck .. 0 at rest

	/** Seed packet or tomato, in the palm. */
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> PalmMesh;

	/** Owned by the actor, so it is kept alive without a UPROPERTY (the class may not exist yet). */
	UActorComponent* AimMode = nullptr;

	EDNIHeldTool Tool = EDNIHeldTool::Nothing;
	float Raised = 0.f;             // 0 below the view .. 1 in position
	float Steady = 0.f;
	float Ready = 0.f;              // 0 hand mirror held low .. 1 up, because it has caught light
	double TargetDistance = 600.0;  // how far the thing under the crosshair is, eased

	float Water = 1.f;
	float Tip = 0.f;                // 0 level .. 1 pouring
	float StreamHead = 0.f;
	float StreamTail = 1.f;
	FVector StreamTo = FVector::ZeroVector;
	float StreamClock = 0.f;

	bool bUsing = false;
	bool bPouring = false;
	float PourLeft = 0.f;
	bool bSteady = false;
	bool bHandsBusy = false;

	float SmoothedBodyZ = 0.f;
	/** Jump-glide guard (Beta 3): time spent "falling" while not actually going down, and air time for the log. */
	void GuardAgainstGlide(float DeltaSeconds);
	/** Step.Stone/Wood/Soil/Grass from what the feet stand on (mesh, material and actor names). */
	FName SurfaceSound(const FHitResult& Floor) const;
	void LogMovement(float DeltaSeconds);
	float StuckFalling = 0.f;
	/** Height last frame and how long we have been stuck in the air in total (velocity can say falling while the capsule is pinned). */
	double GuardLastZ = 0.0;
	float StuckTotal = 0.f;
	/** A small eye dip on landing, by how hard we came down (cm), easing back out. */
	float LandDip = 0.f;
	double AirSince = -1.0;
	FVector AirFrom = FVector::ZeroVector;
	float MoveLogClock = 0.f;
	float EyeNow = 158.f;
	bool bLeftFoot = false;
	FName ShownItem;
	FName BodyClip;
	bool bStartPlaced = false;
	bool bHasBed = false;
	FVector BedFeet = FVector::ZeroVector;
	float BedYaw = 0.f;
	float DistanceSinceStep = 0.f;
	float BobClock = 0.f;

	FName SaveId = TEXT("PlayerTools");
	bool bHasHome = false;
	FVector HomeFeet = FVector::ZeroVector;
	FRotator HomeFacing = FRotator::ZeroRotator;
	bool bOwnLook = false;
	FDNIAppearance OwnLook;
	/** The valley has no cave bounds (LowestFeet, FurthestX): only the world's kill height. */
	bool bValley = false;
};
