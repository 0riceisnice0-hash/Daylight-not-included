// SIBLINGS (20 Dec 2026): the two people of the valley and the one action that swaps between them.
// - Ingrid runs the plot in the yard (the pawn the game mode spawns; she starts by the beds looking up at the ridge).
// - Tor got the old mirror station running (spawned here, at the Ridge marker, looking down at the yard).
// Both are ordinary ADNICharacters and plain possession moves the player between them, so a second player could later simply possess the
// other one (co-op is NOT in this build: no button, no menu). One farm, one wallet (UDNIFarmState), one world; each has their own bag,
// held item, place and view. The one not being played stands still and does nothing. Switching never moves time and never awards anything.
// Radio (T): short exchanges. Ingrid's call marks a light request at what she looks at (OPTICS draws the marker from GetRequest /
// OnLightRequested). Asking never moves a mirror.
#pragma once

#include "CoreMinimal.h"
#include "Core/DNIGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNISiblings.generated.h"

class ACameraActor;
class ADNICharacter;
class APlayerController;

DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnLightRequested, const FVector& /*Target*/);

UENUM()
enum class EDNISibling : uint8 { Ingrid, Tor };

UCLASS()
class DNI_API UDNISiblings : public UTickableWorldSubsystem, public IDNISaveable
{
	GENERATED_BODY()

public:
	static UDNISiblings* Get(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** G. Swaps the player to the other sibling. During the first (long) switch's camera move, skips it. False if nothing happened. */
	bool Switch(APlayerController* Player);
	/** T. A short radio exchange; Ingrid's marks a light request where she looks (asking never moves a mirror). */
	void Radio(APlayerController* Player);

	ADNICharacter* GetCharacter(EDNISibling Who) const;
	EDNISibling GetActive() const { return Active; }
	static FText GetName(EDNISibling Who);
	bool IsSwitching() const { return Flight.IsSet(); }

	/** The farmer's latest light request: where she wants the patch. OPTICS shows it to the ridge operator. */
	bool GetRequest(FVector& OutTarget) const { OutTarget = RequestTarget; return bHasRequest; }
	void ClearRequest() { bHasRequest = false; }
	FDNIOnLightRequested OnLightRequested;

	// IDNISaveable: both places, views and bags, who is being played, the open request.
	virtual FName GetSaveId() const override { return TEXT("DNI.Siblings"); }
	virtual void SaveState(FArchive& Ar) override;

	/** Seconds of the first switch's camera move, and of the later quick ones' fade. */
	static constexpr float LongSwitchSeconds = 4.f;
	static constexpr float QuickSwitchSeconds = 0.25f;

private:
	struct FSibling
	{
		TWeakObjectPtr<ADNICharacter> Body;
		/** The view while not being played (the controller holds it while they are). */
		FRotator View = FRotator::ZeroRotator;
	};
	struct FFlight
	{
		FVector From = FVector::ZeroVector;
		FQuat FromView = FQuat::Identity;
		FVector Look = FVector::ZeroVector;
		float Fov = 90.f;
		float Time = 0.f;
	};
	struct FLine
	{
		EDNISibling Who;
		FText Text;
		/** Not said on the radio: a hint to the player (no speaker name, no quotes). */
		bool bHint = false;
	};

	FSibling& Of(EDNISibling Who) { return Siblings[static_cast<int32>(Who)]; }
	const FSibling& Of(EDNISibling Who) const { return Siblings[static_cast<int32>(Who)]; }
	static EDNISibling Other(EDNISibling Who) { return Who == EDNISibling::Ingrid ? EDNISibling::Tor : EDNISibling::Ingrid; }

	APlayerController* GetPlayer() const;
	/** Finds Ingrid (the player's first pawn) and puts her in the yard on a new game. */
	void FindIngrid();
	void SpawnTor();
	bool GroundAt(const FVector& Near, FVector& OutFeet) const;
	void HideFirstPersonOf(ADNICharacter* Character) const;
	void OnGameStarted();
	/** Puts both back where the save had them and gives the player the one that was being played. */
	void ApplyLoaded();
	void Possess(APlayerController* Player, EDNISibling Who, bool bLong);
	void TickFlight(float DeltaTime);
	void EndFlight();
	void Say(const TArray<FLine>& Lines);

	FSibling Siblings[2];
	EDNISibling Active = EDNISibling::Ingrid;
	bool bShownDistance = false;
	bool bIngridPlaced = false;

	TOptional<FFlight> Flight;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> FlightCamera;

	// Loaded, waiting for OnGameStarted (the save system places "the player" last).
	bool bLoaded = false;
	FVector LoadedPlace[2];
	FRotator LoadedView[2];
	bool bLoadedValid[2] = { false, false };

	bool bHasRequest = false;
	FVector RequestTarget = FVector::ZeroVector;
	int32 RadioCount[2] = { 0, 0 };

	TArray<FLine> Queue;
	float NextLine = 0.f;
	FDelegateHandle StartedHandle;
};
