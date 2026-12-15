// Home: what the bed, the cat and the respawn point remember. HOME owns this folder.
#pragma once

#include "Core/DNIGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIHomeSubsystem.generated.h"

class APawn;

DECLARE_MULTICAST_DELEGATE_OneParam(FDNIOnRested, int32 /*TimesRested*/);

/** Saved with the farm (id "Home"). Rest in the bed: fades out, sets the respawn point, saves, fades in. */
UCLASS()
class DNI_API UDNIHomeSubsystem : public UWorldSubsystem, public IDNISaveable
{
	GENERATED_BODY()

public:
	static UDNIHomeSubsystem* Get(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	/** The bed's E. Sets the respawn to RespawnAt, saves the farm in the middle of a short fade, tells the HUD. False if one rest is already running. */
	bool Rest(APawn* Player, const FVector& RespawnAt, float RespawnYaw);

	/** The place the player comes back to (after a fall, say). False until the first rest. PLAYER may call this. */
	bool GetRespawn(FVector& OutLocation, float& OutYaw) const;
	int32 GetRestCount() const { return RestCount; }

	void AddPet() { ++PetCount; }
	int32 GetPetCount() const { return PetCount; }
	void AddFed() { ++FedCount; }
	/** True once the cat has been fed a tomato: it then follows you about. */
	bool IsCatFriend() const { return FedCount > 0; }

	FDNIOnRested OnRested;

	virtual FName GetSaveId() const override { return TEXT("Home"); }
	virtual void SaveState(FArchive& Ar) override;

private:
	int32 RestCount = 0;
	int32 PetCount = 0;
	int32 FedCount = 0;
	bool bHasRespawn = false;
	FVector RespawnLocation = FVector::ZeroVector;
	float RespawnYaw = 0.f;
	bool bResting = false;
};
