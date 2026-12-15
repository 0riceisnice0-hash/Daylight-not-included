// Every call MACHINES makes into other owners' areas (grid, belts, crops, light, sound, upgrades) goes through here, so a change
// in their API is a change in one file. Where their new API is not in Source yet, each call falls back to what exists today.
#pragma once

#include "CoreMinimal.h"

class AActor;
class UObject;
class UStaticMesh;
class UWorld;

namespace DNIMachineLinks
{
	// ---- Grid (BUILDER's DNIGrid rules: cell X spans [100 X, 100 X + 100), levels of 100 cm, ground = level 0)
	constexpr double Cell = 100.0;
	constexpr double LevelHeight = 100.0;
	FIntVector ToGrid(const FVector& World);
	/** Centre of the cell, on the floor of its level. */
	FVector Floor(const FIntVector& Grid);
	/** 0:+X 1:+Y 2:-X 3:-Y */
	FIntPoint Step(int32 Rot);
	int32 RotOf(double YawDeg);

	// ---- Belts and other item sinks (BUILDER)
	/** Height of a belt's surface above its level's floor. */
	double BeltSurface();
	/** Is there something in Grid that takes an item coming from FromCell right now (belt, crate, chute)? */
	bool CanAcceptItem(UWorld* World, const FIntVector& Grid, const FIntPoint& FromCell);
	/** Hands it over; false when refused (the caller keeps holding it). DropAt is where it leaves the claw. */
	bool InsertItem(UWorld* World, const FIntVector& Grid, FName Item, const FIntPoint& FromCell, const FVector& DropAt);
	/** True if there is any belt-like thing in that cell at all, full or not. */
	bool HasItemTaker(UWorld* World, const FIntVector& Grid);

	// ---- Crops (CROPS). A bed is one cell, one plant.
	AActor* FindBed(UWorld* World, const FIntVector& Grid);
	bool IsRipe(const AActor* Bed);
	/** Where the claw should close. */
	FVector GetFruitLocation(const AActor* Bed);
	/** Takes what is ripe; None when there was nothing. OutCount is how many came off (at least 1 when not None). */
	FName Harvest(AActor* Bed, int32& OutCount);
	/** Plant growth 0..1 (1 = grown, first fruit ripe); negative when there is no plant. */
	float GetGrowth(const AActor* Bed);
	/** Light the plant gets, percent of "enough" (CROPS' GetLightPercent); negative when there is no plant. */
	float GetLightPercent(const AActor* Bed);
	/** Seconds a crop takes from seed to ripe at this much light (beam units), at growth speed 1; negative if it would not grow. */
	float SecondsToRipen(FName Crop, float Light);
	/** 0 dry .. 1 soaked; negative when unknown. */
	float GetMoisture(const AActor* Bed);
	/** Amount per second of soil moisture, for DeltaTime seconds. */
	void Water(UWorld* World, AActor* Bed, float AmountPerSecond, float DeltaTime);
	/** No plant in it. False when unknown. */
	bool IsBedEmpty(const AActor* Bed);
	/** Plants without a pawn. False if occupied or the seed is not a seed. */
	bool PlantSeed(AActor* Bed, FName SeedItem);
	/** What was last planted there, None if never. */
	FName LastSeed(const AActor* Bed);
	/** True for a seed item a bed can take. */
	bool IsSeed(FName Item);
	/** Mesh for a fruit held in the claw. Never null (engine sphere as a stand-in). */
	UStaticMesh* FruitMesh(FName Item);

	// ---- Light (OPTICS)
	/** Registers Owner as a light receiver with an opaque panel box (world transform, half size) and its cells. Returns a handle. */
	int32 RegisterPanel(UObject* Owner, const FTransform& Panel, const FVector& HalfSize, const FIntVector& FirstCell, const FIntPoint& Cells);
	void UpdatePanel(int32 Handle, const FTransform& Panel, const FVector& HalfSize);
	void UnregisterReceiver(UObject* Owner);
	/** Credited power in beam units, 1 = the whole Perfect Mirror beam. */
	float GetCredit(const UObject* Owner);
	/** Direction the strongest light travels into Owner. False when dark. */
	bool GetIncoming(const AActor* Owner, FVector& OutDirection);

	// ---- Optics that can be pointed (OPTICS' IDNIAimable: mirror, splitter, prism)
	/** Aimable optics within Radius of Near (head positions), nearest first. */
	void FindAimables(UWorld* World, const FVector& Near, double Radius, TArray<AActor*>& Out);
	/** Head position and where its beam leaves now. False if Optic cannot be aimed. */
	bool GetOpticBeam(const AActor* Optic, FVector& OutHead, FVector& OutBeam);
	/** Turns the optic's head so its beam leaves along Direction (OPTICS' AimBeam; re-solves the light). */
	void AimOptic(AActor* Optic, const FVector& Direction);
	/** The player is aiming this optic by hand right now (aim mode): machines keep their hands off. */
	bool IsPlayerAiming(const AActor* Optic);
	/** Light arriving at the optic in the last solve, 1 = whole beam; 0 when dark or unknown. */
	float OpticLight(const AActor* Optic);
	/** Lamp light on cells (OPTICS' RegisterCellLight): PowerPerCell in beam units, straight down. INDEX_NONE when OPTICS lacks it. */
	int32 RegisterCellLight(UObject* Owner, const FIntPoint& FirstCell, const FIntPoint& Size, int32 Level, float PowerPerCell);
	void UpdateCellLight(UObject* Owner, int32 Handle, float PowerPerCell);
	/** Gives a bed fertiliser without a player (CROPS' FertiliseAuto). False if it was already fertilised or the API is missing. */
	bool Fertilise(AActor* Bed);
	bool IsFertilised(const AActor* Bed);
	/** Crop beds within Radius of Near. */
	void FindBedsNear(UWorld* World, const FVector& Near, double Radius, TArray<AActor*>& Out);
	/** Where light should land on a bed: the middle of its soil. */
	FVector BedAimPoint(const AActor* Bed);

	// ---- Sound (AUDIO)
	void PlaySfx(const UObject* WorldContext, FName Name, const FVector& At, float Volume = 1.f, float Pitch = 1.f);
	/** A looping sound on Emitter; Intensity 0..1 drives its volume and pitch. Call again to change it. */
	void SetLoop(FName Loop, AActor* Emitter, float Intensity);
	void ClearLoop(FName Loop, AActor* Emitter);

	// ---- Upgrades and milestones (PROGRESSION)
	int32 UpgradeLevel(const UWorld* World, FName Upgrade);
	void Reach(UWorld* World, FName Milestone);
	void Count(UWorld* World, FName Counter, int32 Amount = 1);
}
