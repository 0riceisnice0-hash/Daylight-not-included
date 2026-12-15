#pragma once

#include "Core/DNIGame.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Story/DNIFarmerArms.h"
#include "DNICharacter.generated.h"

class UCameraComponent;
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

	// State
	UDNIInventoryComponent* GetInventory() const { return Inventory; }
	UDNIPlacementComponent* GetPlacement() const { return Placement; }
	UDNIHandMirrorComponent* GetHandMirror() const { return HandMirror; }
	UDNIFarmerArms* GetArms() const { return Arms; }
	UCameraComponent* GetCamera() const { return Camera; }
	EDNIHeldTool GetHeldTool() const { return Tool; }
	/** 0 empty .. 1 full. */
	float GetWaterFraction() const { return Water; }
	bool IsPouring() const { return bPouring; }
	bool IsRunning() const { return bRunning; }
	/** Light on the raised hand mirror; 1 = the whole shaft. */
	float GetHandMirrorLight() const;

	// Actions
	void SetRunning(bool bRun);
	/** Both hands on a piece of equipment: tools go down, steps get shorter. */
	void SetHandsBusy(bool bBusy);
	/** Left mouse. True if it did something at once. */
	bool PressUse();
	void ReleaseUse();
	/** Right mouse: steadier aim. */
	void SetSteady(bool bInSteady) { bSteady = bInSteady; }
	void RefillCan();
	void PlayHandMotion(EDNIHandMotion Motion);
	/** Puts the player back at the start of the terrace with everything they carry. */
	void ReturnToTerrace();

	// IDNISaveable. Only what the save system does not already keep for the player.
	virtual FName GetSaveId() const override { return TEXT("PlayerTools"); }
	virtual void SaveState(FArchive& Ar) override;

	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float WalkSpeed = 290.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float RunSpeed = 520.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float BusyWalkSpeed = 130.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float EyeHeight = 158.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float StrideLength = 78.f;
	/** Nothing the player may stand on is lower than this, or further out. */
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float LowestFeet = -250.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Walk") float FurthestX = 4500.f;

	/** Seconds of pouring in a full can. */
	UPROPERTY(EditAnywhere, Category = "DNI|Water") float CanSeconds = 20.f;
	/** Share of a spot soaked per second of pouring. */
	UPROPERTY(EditAnywhere, Category = "DNI|Water") float SoakPerSecond = 1.1f;

	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> FootstepSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> RefillSound;

private:
	void GiveStartingKit();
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

	/** Seed packet or tomato, in the palm. */
	UPROPERTY(VisibleAnywhere, Category = "DNI|Tools") TObjectPtr<UStaticMeshComponent> PalmMesh;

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
	bool bSteady = false;
	bool bRunning = false;
	bool bHandsBusy = false;

	float SmoothedBodyZ = 0.f;
	float DistanceSinceStep = 0.f;
	float BobClock = 0.f;
};
