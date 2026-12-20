// Solves where light goes. Everything visible and everything gameplay reads comes from this one solve.
// Rules and numbers: docs/OPTICS.md. Interface for other roles: docs/design/OPTICS.md.
#pragma once

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "DNIOpticsSubsystem.generated.h"

class ADNISunSource;
class ADNIBeamVisuals;
class UPrimitiveComponent;

/** One sample ray between two surfaces. A beam is many of these side by side: sum Power, do not average it. */
USTRUCT(BlueprintType)
struct FDNIBeamSegment
{
	GENERATED_BODY()

	UPROPERTY() FVector Start = FVector::ZeroVector;
	UPROPERTY() FVector End = FVector::ZeroVector;

	/** Power carried by this ray as it leaves Start. */
	UPROPERTY() FLinearColor Power = FLinearColor::Black;

	/** Power still in the ray when it reaches End: after loss with distance and after every plant or volume it crossed. */
	UPROPERTY() FLinearColor Arrived = FLinearColor::Black;

	/** Luminance taken by an opaque volume (a generator's panel, a test receiver) that ended this ray. Arrived is black then, so the
	 * patch is not drawn on the panel, but the light did arrive: ReportBeam counts it. */
	UPROPERTY() float Stopped = 0.f;

	/** Radius of the whole bundle (not of this ray) at each end, cm. */
	UPROPERTY() float StartRadius = 0.f;
	UPROPERTY() float EndRadius = 0.f;

	/** 0 = straight from the source, 1 = after one optic. */
	UPROPERTY() int32 Bounce = 0;

	/** Segment whose end emitted this one; INDEX_NONE for source rays. Walk it to find every optic a ray passed. */
	UPROPERTY() int32 Parent = INDEX_NONE;

	UPROPERTY() FVector HitNormal = FVector::ZeroVector;
	UPROPERTY() TWeakObjectPtr<AActor> HitActor;
	UPROPERTY() TWeakObjectPtr<UPrimitiveComponent> HitComponent;

	/** Source or optic this ray left from. */
	UPROPERTY() TWeakObjectPtr<AActor> Emitter;

	/** Which output of the emitter (splitter: 0 passes, 1 turned; prism 0..3). */
	UPROPERTY() int32 Head = 0;

	/** False when the ray ran out of range without touching anything. */
	UPROPERTY() bool bHit = false;

	/** True when an optic at End sent at least some of this ray onwards. */
	UPROPERTY() bool bContinues = false;
};

/** A box that light passes through and partly gives up (plants), or stops in (a generator's panel). */
USTRUCT(BlueprintType)
struct FDNILightVolume
{
	GENERATED_BODY()

	/** World transform of the box centre. Scale is ignored: use Extent. */
	UPROPERTY() FTransform Transform = FTransform::Identity;
	/** Half size, cm. */
	UPROPERTY() FVector Extent = FVector(25.0);
	/** Share of each crossing ray kept and credited to the owner. 1 = opaque: the ray ends on the face. */
	UPROPERTY() float Absorb = 0.65f;
};

/** Where one beam lands, for HUDs: the centre of its patch, and what it feeds. */
struct FDNIBeamReport
{
	bool bValid = false;
	/** Power-weighted mean of where the output rays leave, and where they end. */
	FVector Origin = FVector::ZeroVector;
	FVector Landing = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	/** Beam units (1 = whole source beam) leaving, and reaching the landing surface. */
	float Leaving = 0.f;
	float Arriving = 0.f;
	/** Ray ends of this beam, for a patch outline. */
	TArray<FVector> Ends;
	/** Everything credited downstream of this output, with how much. */
	TArray<TPair<TWeakObjectPtr<UObject>, float>> Fed;
};

UCLASS(Config = Game)
class DNI_API UDNIOpticsSubsystem : public UTickableWorldSubsystem, public IDNISaveable
{
	GENERATED_BODY()

public:
	static UDNIOpticsSubsystem* Get(const UObject* WorldContext);

	// ------------------------------------------------------------------ receivers
	/** Object must implement IDNILightReceiver. It hears from every solve from now on, lit or not. */
	void RegisterReceiver(UObject* Receiver);
	void UnregisterReceiver(UObject* Receiver);

	/** A box light crosses. Owner is credited with what it absorbs. Returns a handle for UpdateVolume / UnregisterVolume. */
	int32 RegisterVolume(UObject* Owner, const FDNILightVolume& Volume);
	void UpdateVolume(int32 Handle, const FDNILightVolume& Volume);
	void UnregisterVolume(int32 Handle);

	/** A rectangle of grid cells on one level: credited with every ray that ends on a surface there, and with diffuser glow. */
	int32 RegisterCells(UObject* Owner, FIntPoint FirstCell, FIntPoint Size, int32 Level);
	void UnregisterCells(int32 Handle);

	/**
	 * A light that is not a beam (MACHINES' Grow Lamp). Every solve, each of the Size cells from FirstCell at Level gets PowerPerCell
	 * (1.0 = a whole Perfect Mirror beam), credited to that cell's owners exactly like beam light: GetCredit / GetReceivedLight /
	 * IDNILightReceiver see it, with the direction straight down. Set the power to 0 while unpowered rather than unregistering.
	 */
	int32 RegisterCellLight(UObject* Owner, FIntPoint FirstCell, FIntPoint Size, int32 Level, float PowerPerCell);
	void UpdateCellLight(int32 Handle, float PowerPerCell);
	void UnregisterCellLight(int32 Handle);

	/** Drops every volume and cell area of Owner, and its old-style registration. */
	void UnregisterOwner(UObject* Owner);

	/** What a receiver got in the last solve; zero if unlit or unknown. */
	FDNIReceivedLight GetReceivedLight(const UObject* Receiver) const;
	/** Same, as one number in beam units. */
	float GetCredit(const UObject* Owner) const { return GetReceivedLight(Owner).Intensity(); }
	/** Travel direction of the strongest light credited to Owner (volumes, cells or old-style). False when dark. */
	bool GetIncomingFor(const UObject* Owner, FVector& OutDirection) const;

	/** What ended in this cell in the last solve, beams and glow together. */
	float GetCellPower(FIntPoint Cell, int32 Level) const;

	/**
	 * Direction and total power of the light landing on an actor (one component of it, if given) in the last solve.
	 * When several beams land there, the direction is the strongest beam's. False when dark.
	 */
	bool GetIncoming(const AActor* Actor, const UPrimitiveComponent* Component, FVector& OutDirection, float& OutPower) const;

	// ------------------------------------------------------------------ sources and optics
	void RegisterSource(ADNISunSource* Source);
	void UnregisterSource(ADNISunSource* Source);

	/** Every ray segment of the last solve. Valid until the next solve. */
	TConstArrayView<FDNIBeamSegment> GetLastSegments() const { return Segments; }

	/** True if the segment's ray passed through Optic (or was emitted by it), at output Head if Head >= 0. */
	bool Descends(int32 SegmentIndex, const AActor* Optic, int32 Head = -1) const;

	/** One output beam of an optic in the last solve: where it lands, how much arrives, what it feeds. */
	FDNIBeamReport ReportBeam(const AActor* Optic, int32 Head) const;

	/** Direction the source light travels, whether or not it reaches anything. In the valley: THE sun (see the sun path below). */
	FVector GetSunDirection() const;

	// ------------------------------------------------------------------ the valley sun (OPTICS owns it; ADNIValleyLook READS it)
	// A fictional low arc from south-east (bearing 135) to south-west (225), peaking at SunPeakElevation in the south. The position on
	// the arc is a game clock (minutes of play, saved with the game). It moves only while the world ticks: switching characters, menus
	// and loading never move it. Terrain does the shading: the ridge terrace is in sun, the town floor is not.
	/** Compass bearing the sun stands in now (0 north, 90 east), degrees. */
	double GetSunBearing() const;
	/** Elevation of the arc at a bearing, degrees (<= 0 outside the arc). */
	double GetArcElevation(double BearingDeg) const;
	/** The arc's sun at a bearing, as a travel direction. */
	FVector GetArcSun(double BearingDeg) const { return ArcSun(BearingDeg, GetArcElevation(BearingDeg)); }
	/** Bearing degrees per minute of play now (config, or the dni.Sun.Rate override). */
	double GetSunRate() const;
	/** Minutes of play on the sun clock. */
	double GetSunMinutes() const { return SunMinutes; }
	/** Tests and the console: put the sun at a bearing on the arc (moves the clock, not the rate). */
	void SetSunBearing(double BearingDeg);
	/** The sun a new game starts with, from config alone: for the editor view and anything without a world. */
	static FVector DefaultSunDirection();
	static FVector ArcSun(double BearingDeg, double ElevationDeg);

	/** Old route (the look used to push its own sun). Still wins over the arc if somebody calls it; nothing in the game does now. */
	void SetSunDirection(const FVector& TravelDirection);
	/** Tests: a sun that wins over everything. Zero clears it. */
	void SetTestSun(const FVector& TravelDirection) { TestSun = TravelDirection.GetSafeNormal(); RequestSolve(); }
	/** Back to the arc. */
	void ClearSunDirection() { bExternalSun = false; RequestSolve(); }
	/** True once SetSunDirection was called in this world. */
	bool HasExternalSun() const { return bExternalSun; }

	// ------------------------------------------------------------------ the target mark (the farmer's "put it here")
	// One mark in the world. The farmer sets it (SIBLINGS binds the key: MarkFromView); the ridge aim view shows it and a landing
	// readout. Setting or asking never moves a mirror.
	/** Place the mark at a world point (ground under it is the caller's job; MarkFromView does it). Spawns/moves the flag. */
	void SetTargetMark(const FVector& Point);
	void ClearTargetMark();
	bool HasTargetMark() const { return bHasMark; }
	FVector GetTargetMark() const { return MarkPoint; }
	/** Trace from this player's view (up to 60 m) and mark what it hits. False if nothing in reach. */
	bool MarkFromView(const class APlayerController* Player);
	/** Patch to mark, for a readout: distance (cm, horizontal) and the offset in a view's frame (X = right, Y = beyond). */
	bool MeasureToMark(const AActor* Optic, const FRotator& View, double& OutDistance, FVector2D& OutOffset) const;
	/** Within this (cm, horizontal) of the mark = on target. */
	UPROPERTY(Config) float OnTargetRadius = 50.f;

	// IDNISaveable: the sun clock and the mark.
	virtual FName GetSaveId() const override { return TEXT("OpticsSun"); }
	virtual void SaveState(FArchive& Ar) override;

	/** A long-range (valley) source is registered: kilometre rays, valley loss, heightfield occlusion. */
	bool IsValleyScale() const { return bValleyScale; }
	/** Longest ray in the current mode, cm. */
	double GetMaxRayLength() const { return bValleyScale ? ValleyMaxRayLength : MaxRayLength; }

	/** The coarse always-resident terrain the solver also checks, so terrain that is streamed out still blocks light. */
	const struct FDNIValleyHeightfield& GetHeightfield() const;
	struct FDNIValleyHeightfield& GetMutableHeightfield();

	/** Solve immediately, call every receiver, refresh the visible beam. */
	void SolveNow();

	/** Solve at the end of this frame. Cheap to call many times; optics call it when they move. */
	void RequestSolve() { bSolveRequested = true; }

	/** Says which optic a player is pointing right now. For looks only: the beam leaving it is drawn clearer. */
	void SetAiming(AActor* Emitter, bool bAiming);
	/** Null when nobody is aiming. */
	const AActor* GetAimedEmitter() const { return Aimed.Get(); }

	/** BUILDER calls this every frame while the ghost of an optic shows (null when it goes). Draws the predicted beam. */
	void PreviewGhost(AActor* Ghost);

	// ------------------------------------------------------------------ used by optics during a solve
	/** A diffuser hands over light to spread as glow. Only valid from inside InteractWithLight. */
	void AddGlowInput(AActor* Diffuser, const FLinearColor& Power);

	/** Loss per cm of travel in the cave right now (base x clarity upgrade). */
	float GetLossPerCm() const;

	/** Increases by one per solve. */
	int32 GetSolveCount() const { return SolveCount; }

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Optics a ray may pass through before it is dropped. */
	UPROPERTY(Config) int32 MaxBounces = 8;

	/** Hard cap on segments per solve, whatever the optics do. */
	UPROPERTY(Config) int32 MaxSegments = 8192;

	/** Rays below this fraction of the full source beam are dropped. One source ray starts at about 0.004. */
	UPROPERTY(Config) float MinRayPower = 0.00002f;

	UPROPERTY(Config) float MaxRayLength = 15000.f;

	/** Solves per second when nothing has asked for one, so moved crates and doors are noticed. */
	UPROPERTY(Config) float IdleSolveRate = 12.f;

	/** Share of a beam's power lost per metre travelled inside the cave, before upgrades. */
	UPROPERTY(Config) float LossPerMetre = 0.004f;

	// ---- valley scale (used while a long-range source such as ADNIRidgeCollector is registered)
	/** 6 km: ridge to town and well beyond. */
	UPROPERTY(Config) double ValleyMaxRayLength = 600000.0;
	/** Valley: kilometre traces cost more, and nothing drifts in a few hundred ms. Anything that moves still asks for a solve at once. */
	UPROPERTY(Config) float ValleyIdleSolveRate = 4.f;
	/** Open air: 0.01% per metre, so 1.5 km keeps ~86% (before the beam clarity upgrade). */
	UPROPERTY(Config) float ValleyLossPerMetre = 0.0001f;
	/** The sun arc: bearings SunArcCentre +- SunArcHalfWidth (135..225 = SE..SW), highest (SunPeakElevation) at the centre. */
	UPROPERTY(Config) float SunArcCentre = 180.f;
	UPROPERTY(Config) float SunArcHalfWidth = 45.f;
	UPROPERTY(Config) float SunPeakElevation = 13.f;
	/** Where a new game's sun stands: just east of the peak (12.9 deg), so the arc climbs a touch and then sinks while you play. */
	UPROPERTY(Config) float SunStartBearing = 176.f;
	/**
	 * Bearing degrees per minute of play. A FIXED mirror's patch walks by the same angle: 0.008 deg/min x the ~860 m from the ridge
	 * collector to the yard beds = ~12 cm a minute, so an aimed patch stays on a 1 m bed for 3+ minutes (the tutorial window) and is off
	 * it after ~8-10 minutes: the cue to switch up and re-aim (or buy tracking). dni.Sun.Rate overrides it for tuning.
	 */
	UPROPERTY(Config) float SunDegPerMinute = 0.008f;
	/** Heightfield blocks only where a ray is this far below it (cm), and never this close to either end of a ray (cm). */
	UPROPERTY(Config) double HeightfieldMargin = 150.0;
	UPROPERTY(Config) double HeightfieldSkip = 4000.0;
	/** Streamed valley without a baked heightfield: sample loaded terrain this far around each long-range source, at this spacing (cm). */
	UPROPERTY(Config) double LiveHeightfieldReach = 400000.0;
	UPROPERTY(Config) double LiveHeightfieldSpacing = 1000.0;

private:
	struct FVolumeEntry
	{
		TWeakObjectPtr<UObject> Owner;
		FDNILightVolume Volume;
		FBox Bounds;
		bool bLive = false;
	};
	struct FCellEntry
	{
		TWeakObjectPtr<UObject> Owner;
		FIntPoint First;
		FIntPoint Size;
		int32 Level = 0;
		bool bLive = false;
	};
	struct FCredit
	{
		FObjectKey Owner;
		int32 Segment = INDEX_NONE;
		float Power = 0.f;
	};
	struct FGlowInput
	{
		TWeakObjectPtr<AActor> Diffuser;
		FLinearColor Power = FLinearColor::Black;
		int32 Segment = INDEX_NONE;
		float Strongest = 0.f;
	};
	struct FIncomingSum
	{
		FVector Direction = FVector::ZeroVector;
		float Power = 0.f;
	};

	void Trace();
	void SpreadGlow();
	void AddCellLights();
	void CreditCells();
	void Dispatch();
	void RebuildVolumeGrid();
	void Credit(UObject* Owner, int32 Segment, const FLinearColor& Power, const FVector& Direction);
	void DrawDebug() const;
	void SampleHeightfield();
	int32 HeightfieldCursor = 0;
	double HeightfieldNextPass = 0.0;

	TArray<TWeakObjectPtr<ADNISunSource>> Sources;
	TArray<TWeakObjectPtr<UObject>> Receivers;
	TMap<FObjectKey, FDNIReceivedLight> Received;
	TMap<FObjectKey, FIncomingSum> IncomingSums;
	TArray<FDNIBeamSegment> Segments;
	TArray<FDNILightRay> Pending;
	TArray<int32> PendingParent;
	TArray<int32> PendingHead;
	TArray<float> PendingFree;
	TArray<FDNILightRay> Emitted;
	TArray<FCredit> Credits;
	TArray<FGlowInput> GlowInputs;
	int32 CurrentSegment = INDEX_NONE;

	TArray<FVolumeEntry> Volumes;
	TArray<int32> FreeVolumes;
	TMultiMap<FIntPoint, int32> VolumeGrid;
	TArray<uint32> VolumeStamp;
	uint32 Stamp = 0;
	bool bVolumeGridDirty = true;

	TArray<FCellEntry> CellAreas;

	struct FCellLight
	{
		TWeakObjectPtr<UObject> Owner;
		FIntPoint First = FIntPoint::ZeroValue;
		FIntPoint Size = FIntPoint(1, 1);
		int32 Level = 0;
		float Power = 0.f;
		bool bLive = false;
	};
	TArray<FCellLight> CellLights;
	TArray<int32> FreeCellLights;
	TArray<int32> FreeCellAreas;
	/** Cell (x, y, level) -> deposits of (segment, power). */
	TMap<FIntVector, float> CellPower;
	TArray<TPair<FIntVector, FCredit>> CellDeposits;

	UPROPERTY(Transient) TObjectPtr<ADNIBeamVisuals> Visuals;

	TWeakObjectPtr<AActor> Aimed;
	TWeakObjectPtr<AActor> Ghost;
	FVector ExternalSun = FVector::ZeroVector;
	FVector TestSun = FVector::ZeroVector;
	bool bExternalSun = false;
	bool bValleyScale = false;
	/** Global bounds of every live volume: rays only walk the grid where they cross it. */
	FBox VolumeBoundsAll = FBox(ForceInit);
	/** Minutes of play on the sun clock (saved). */
	double SunMinutes = 0.0;
	bool bHasMark = false;
	FVector MarkPoint = FVector::ZeroVector;
	TWeakObjectPtr<AActor> MarkActor;
	TSharedPtr<struct FDNIValleyHeightfield> Heightfield;
	float TimeSinceSolve = 0.f;
	int32 SolveCount = 0;
	bool bSolveRequested = true;
	bool bSolving = false;
	bool bHumming = false;
	FDelegateHandle AfterReadHandle;
};
