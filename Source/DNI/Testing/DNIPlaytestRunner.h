// Plays the game from the main menu on, through the same key, mouse and button events a person makes. Reads game state only
// to steer and to judge; never sets any. Saves go to Saved/SaveGames/Test (see UDNISaveSubsystem), never to the player's.
#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "InputCoreTypes.h"
#include "Testing/DNIPlaytestReport.h"

class ADNICharacter;
class ADNICropBed;
class ADNICropPlant;
class ADNIMirror;
class ADNIPlayerController;
class ADNIProduceLift;
class SWidget;
class UDNIFarmState;
class UDNIInventoryComponent;
class UDNIOpticsSubsystem;
class UDNISaveSubsystem;
class UGameInstance;

class FDNIPlaytestRunner
{
public:
	explicit FDNIPlaytestRunner(UGameInstance& InGame);
	~FDNIPlaytestRunner();

	/** The game instance is going away. If the run had not finished, that is a failure. */
	void OnGameClosing();

private:
	struct FAction
	{
		FString Name;
		double Timeout = 0.0;
		TFunction<bool()> Poll;        // true when done
	};

	struct FStep
	{
		int32 Number = 0;
		FString Name;
		double Timeout = 0.0;
		TFunction<void()> Build;
	};

	struct FGridPath
	{
		TArray<FVector2D> Points;
		int32 Next = 0;
	};

	// Running
	bool Tick(float DeltaTime);
	bool FindScene();
	void DeclareSteps();
	void TickStep();
	void AbortStep(const FString& Reason);
	void Finish();

	/** Queues an action. Called from inside an action, the new one runs next, before what was already queued. */
	void Do(const FString& Name, double Timeout, TFunction<bool()> Poll);
	void Once(const FString& Name, TFunction<void()> Work);
	void Wait(double Seconds);

	// The steps
	void StepNewGame();
	void StepPlant();
	void StepLightOnly();
	void StepWaterOnly();
	void StepGrow();
	void StepHarvest();
	void StepSell();
	void StepBuyMount();
	void StepPlaceMount();
	void StepMoveMount();
	void StepUnattended();
	void StepShopList();
	void StepLetters();
	void StepSaveAndReload();
	void StepRoam();

	// A clumsy first harvest, -DNIHarvest=1 or 2; DNIPlaytestHarvest.cpp
	void DeclareHarvestSteps(int32 Which, TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add);
	/** One press of this length with the can at a spot, then a look at the soil two seconds later. */
	void ClickWater(int32 Spot, double Press);
	void StepLearner();
	void StepLearnerSells();
	void StepNotes();
	void StepSloppyAim();
	void StepStaysWet();

	// The belt line, -DNILineTest; DNIPlaytestLine.cpp
	struct FLineWatch
	{
		int32 Frames = 0, WorstSum = 0, MostRun = 0;
		double LeastGap = 1.e9, MostLight = 0.0;
		double LightAt = -1.0, DarkAt = -1.0, FullSpeedAt = -1.0, StillAt = -1.0, FirstAt = -1.0, LastAt = -1.0;
	};
	void DeclareLineSteps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add);
	void StepLineMirror();
	void StepLineBuild();
	void StepLineUndo();
	void StepLineDark();
	void StepLineRide();
	void StepLineBlocked();
	void StepLineReload();
	void StepLineLift();
	void StepLineRefund();
	ADNIMirror* LineMirror() const;
	void PlacePart(FName Item, const FVector2D& At, double Yaw);
	void ExpectBlocked(const TCHAR* Check, FName Item, const FVector2D& At, const FString& Words);
	void AimMirrorAt(const FString& What, TFunction<FVector()> Point);
	void AimAtPanel();
	void AimAway();
	/** Walks up to what stands there, looks at it and presses the key. */
	void UseMachine(const TCHAR* What, const FVector2D& At, const FKey& Key);
	void WatchLine(double Seconds, int32 Total, TFunction<bool()> Until, TSharedRef<FLineWatch> Out);
	void EmptyCrateAndRefill();
	void StopLoaded();
	void WatchPanel();
	// Beta 2: the first 20 minutes in the Hollow, -DNIPlaytest -DNIBeta2; DNIPlaytestBeta2.cpp. Grows as features land.
	void DeclareBeta2Steps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add);
	void B2StepStart();
	void B2StepBeds();
	void B2StepPlant();
	void B2StepWater();
	void B2StepHandMirror();
	void B2StepHarvest();
	void B2StepSell();
	void B2StepBuyMirror();
	void B2StepPlaceMirror();
	void B2StepAim();
	// Beta 3 (FLOW): the user's route past the tutorial: splitter, generator, pylon, harvester, belt, chute, paid. -DNIAuto adds these.
	void B2StepFastForward();
	void B2StepSplitter();
	void B2StepGenerator();
	void B2StepAimSplitter();
	void B2StepHarvester();
	void B2StepBelts();
	void B2StepPaidByBelt();
	/** Opens B, picks the tab, then the item, so the ghost is in hand. */
	void B2TakeFromMenu(FName Item, const FString& Tab);
	/** Tries Cells in order: stands near, looks at the cell, turns the ghost to Rot (0 = +X), places at the first that fits. */
	void B2BuildAt(FName Item, const FString& Tab, const TArray<FIntPoint>& Cells, int32 Rot, const FString& Key);
	/** One belt drag from cell A to cell B on the floor, LMB held while the view moves. */
	void B2DragBelt(const FIntPoint& A, const FIntPoint& B);
	TMap<FString, FIntPoint> B2Built;
	double B2AutoStart = 0.0;
	/** The planted plant on tutorial bed cell Index (0..), or null. */
	ADNICropPlant* B2Plant(int32 Index) const;
	ADNICropBed* B2Bed(int32 Index) const;
	FVector B2CellFloor(int32 Index) const;
	/** The nearest actor whose class is named so (no header needed, so a not-yet-landed class just reads as missing). */
	AActor* FindByClass(const TCHAR* ClassName, const FVector& Near) const;
	/** Gets a buildable into the hand: from the hotbar if carried, else through the B menu. */
	void TakeBuildable(FName Item);
	void B2PickAll();
	void B2WaterAll();
	/** Hand mirror up, standing where the beam crosses it at chest height, facing the tutorial beds; tries small shifts. */
	void B2StandInSun();
	/** Hand mirror on whichever planted one is furthest behind, watering when dry, until all are ripe or Limit seconds pass. */
	void B2GrowAll(double Limit);
	/** A point beside the tutorial bed row, on the side nearer the start, Distance cm from cell Index. */
	FVector2D B2StandBeside(int32 Index, double Distance) const;
	ADNIMirror* B2Mirror() const;
	TArray<FIntPoint> B2Cells;
	FVector2D B2MirrorStand = FVector2D::ZeroVector;
	bool bBeta2 = false;

	// VALLEY (FARM, 20 Dec): the first loop on the valley map, -DNIPlaytest -DNIValleyRun; DNIPlaytestValley.cpp. Uses the B2 helpers
	// above (they read bValley for the yard's cells, trough, patch and mount). No console money or reputation anywhere in it.
	void DeclareValleySteps(TFunctionRef<void(const TCHAR*, double, void (FDNIPlaytestRunner::*)())> Add);
	void VStepStart();
	void VStepWater();
	void VStepCollector();
	void VStepHandMirror();
	void VStepSell();
	void VStepMount();
	void VStepAimCollectorAtMount();
	void VStepEarn();
	void VStepGenerator();
	void VStepHarvester();
	void VStepBelts();
	void VStepPaidByBelt();
	void VStepBlockGenerator();
	void VStepSaveContinue();
	void VStepJump();
	/** E on the yard control post (or the collector), point the crosshair at Point, confirm, wait for the motor. */
	void VAimCollector(const FString& What, TFunction<FVector()> Point);
	/** Walk to the market chute and sell everything carried by hand (E). */
	void VSellByHand();
	/** Pick everything ripe and sell it until Money() >= Want (or Limit s). Plants grow under the mount meanwhile. */
	void VEarnUntil(int32 Want, double Limit);
	/** Refill the can at the yard's trough (valley) or the spring (cave). */
	void B2Refill();
	/** Floor centre of a grid cell on its plot's ground (valley) or the Hollow floor. */
	FVector B2Floor(const FIntPoint& Cell) const;
	AActor* VCollector() const;
	AActor* VControl() const;
	bool bValley = false;
	FVector VTrough = FVector::ZeroVector;
	/** Where the collector's patch is sent for the hand mirror (on the ground), and the beam's travel direction once it is there. */
	FVector VPatch = FVector::ZeroVector;
	FVector VBeamDir = FVector(0.0, 0.0, -1.0);
	FIntVector VChuteCell = FIntVector::ZeroValue;
	FIntPoint VChuteFacing = FIntPoint(1, 0);
	int32 VHandSoldBeforeAuto = 0;
	/** Reference point the B2 helpers stand on the near side of a bed row from. */
	FVector2D B2SideRef = FVector2D(1700.0, 1950.0);
	/** B2Mirror() takes the mount nearest this. */
	FVector B2MirrorNear = FVector::ZeroVector;
	double GridBottom = -120.0;
	void SetWalkArea(const FVector2D& Min, const FVector2D& Max, double Top, double Bottom);
	/** Second start, -DNIAfterClose: Continue must bring back what was there when the first one's window was closed. */
	void StepAfterClose();
	/** Leaves by the pause menu's button to the desktop. The start after that, -DNILastStart, compares once more. */
	void StepQuit();
	void NoteForNextStart() const;
	/** What Alt+F4 and the X do. Ends the game, so it comes after the report. */
	void CloseWindow();

	// Input
	void SendKey(const FKey& Key, EInputEvent Event) const;
	void SetKey(const FKey& Key, bool bDown);
	void ReleaseAllKeys();
	void KeepKeysDown();
	void MoveMouse(int32 CountsX, int32 CountsY) const;
	int32 CountsFor(double ErrorDeg, double DegPerCount, double SettleTime, double MaxDegPerSec) const;
	void Pulse(int32 CountsX, int32 CountsY, int32 Frames);
	void PressKey(const FKey& Key);
	void PressKeyInMenu(const FKey& Key);
	/** A left click, as Slate sees one, in the middle of the first visible text that matches. Never moves the real cursor. */
	void Click(const FString& Text, double Timeout = 8.0);
	TSharedPtr<SWidget> FindText(const FString& Text) const;

	// Things a player does
	void LookAt(const FString& What, TFunction<FVector()> Point, double ToleranceDeg = 0.4);
	void LookTo(const FString& What, const FRotator& View, double ToleranceDeg = 0.3);
	void WalkTo(const FString& What, const FVector2D& Target, double Radius, bool bRequired, bool bSweepView = false);
	bool SteerView(const FRotator& Want, double ToleranceDeg, double MaxDegPerSec);
	void CalibrateLook();
	void Hold(FName Item);
	/** Stands where the shaft is at chest height, hand mirror up, tries small shifts until it catches light. */
	void StandInShaft();
	/** Walks to the bed and pours until every planted spot is well watered; refills the can when it runs dry. */
	void WaterAll(double Enough);
	void Refill();
	/** Hand mirror on whichever planted one is furthest behind, until all are ripe, watering in between. */
	void GrowAll(double Timeout);
	void PickAll();
	/** Walks to the lift and opens its screen with E. */
	void OpenLift();
	void Shot(const FString& Name);
	void NoteFarm(const FString& Prefix);

	// Reading the world
	FVector Feet() const;
	FVector2D At2D() const;
	UDNIInventoryComponent* Bag() const;
	UDNIFarmState* Farm() const;
	UDNISaveSubsystem* Saves() const;
	UDNIOpticsSubsystem* Optics() const;
	int32 Money() const;
	int32 Carried(FName Item) const;
	ADNICropPlant* Plant(int32 Spot) const;
	TArray<int32> Planted() const;
	TArray<float> GrowthNow() const;
	FVector PlantCentre(int32 Spot) const;
	FString Growth() const;
	/** Everything a reload must bring back, as lines of text. */
	TArray<FString> Describe() const;
	bool Probe(const FVector& From, const FVector& To, ECollisionChannel Channel, FHitResult& Hit, const AActor* AlsoIgnore = nullptr) const;
	static FString Describe(const AActor* Actor, const UPrimitiveComponent* Component);

	// Walking map: which 20 cm squares a standing body fits in, how high the ground is, and which connect to the player.
	void BuildGrid();
	bool CellOf(const FVector2D& P, FIntPoint& Out) const;
	FVector2D CellCentre(const FIntPoint& C) const;
	bool CanStep(int32 From, int32 To) const;
	bool NearestFree(const FVector2D& Wanted, double MaxShift, FVector2D& Out) const;
	bool FindPath(const FVector2D& From, const FVector2D& To, double MinClearance, TArray<FVector2D>& Out) const;
	bool StraightIsClear(const FVector2D& From, const FVector2D& To) const;

	void Watch();
	void NoteStuck(const FString& Where);
	FString ScreenshotPath(const FString& Name);

	TWeakObjectPtr<UGameInstance> Game;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<ADNIPlayerController> PC;
	TWeakObjectPtr<ADNICharacter> Body;
	TWeakObjectPtr<ADNICropBed> Bed;
	TWeakObjectPtr<ADNIProduceLift> Lift;

	FTSTicker::FDelegateHandle TickHandle;
	FString OutputDir;
	FDNIPlaytestReport Report;

	TArray<FStep> Steps;
	int32 StepIndex = INDEX_NONE;
	double StepStart = 0.0;
	double StepWallStart = 0.0;
	TArray<FAction> Queue;
	int32 InsertAt = 0;
	TOptional<FAction> Active;
	double ActiveStart = 0.0;
	double ActiveWallStart = 0.0;
	bool bAbort = false;
	bool bReady = false;
	bool bFinished = false;
	bool bAfterClose = false;
	bool bQuitting = false;

	double StartWall = 0.0;
	double ReadySince = -1.0;
	double WallLimit = 1800.0;
	double Now = 0.0;       // seconds of run
	double Delta = 0.0;

	TMap<FKey, double> KeysDown;
	int32 KeysRepressed = 0;
	double SettledFor = 0.0;
	FVector2D LookDegPerCount = FVector2D(0.1, 0.1);
	FVector2D MirrorStand = FVector2D::ZeroVector;
	TArray<FString> SavedState;
	FVector PausedAt = FVector::ZeroVector;
	FVector SavedFeet = FVector::ZeroVector;
	double LearnerStart = 0.0;
	bool bLineTest = false;
	bool bLineLit = false;
	double LineLitAt = -1.0, LineDarkAt = -1.0, LineStillAt = -1.0;

	FIntPoint GridSize = FIntPoint::ZeroValue;
	TArray<uint8> GridFree;
	TArray<float> GridHeight;
	TArray<float> GridClearance;
	FGridPath Path;

	int32 StuckCount = 0;
	int32 FallCount = 0;
	int32 ClipFrames = 0;
	int32 WatchedFrames = 0;
	double FallingFor = 0.0;
	TArray<FString> TroubleSpots;
	FVector LastClipSpot = FVector(UE_BIG_NUMBER);
	int32 ShotNumber = 0;
};

#endif
