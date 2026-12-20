#include "Optics/DNIOpticsSubsystem.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Save/DNISaveFormat.h"
#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Optics/DNIBeamVisuals.h"
#include "Optics/DNIDiffuser.h"
#include "Optics/DNIOpticStand.h"
#include "Optics/DNIOpticsLayout.h"
#include "Optics/DNIOpticsPreview.h"
#include "Optics/DNIOpticsTuning.h"
#include "Optics/DNIRidgeCollector.h"
#include "Optics/DNISunSource.h"
#include "Optics/DNITargetMark.h"
#include "Optics/DNIValleyHeightfield.h"
#include "Siblings/DNISiblings.h"
#include "Story/DNIValley.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

static TAutoConsoleVariable<int32> CVarBeamDebug(
	TEXT("dni.Beam.Debug"), 0,
	TEXT("1 = draw every solver ray. 2 = also light volumes and lit cells with their credit, optic normals and the aimed optic's beam report."),
	ECVF_Cheat);

static TAutoConsoleVariable<float> CVarSunRate(
	TEXT("dni.Sun.Rate"), -1.f,
	TEXT("Valley sun: bearing degrees per minute of play (-1 = config SunDegPerMinute, 0.008). Tuning only; switching never moves the sun."),
	ECVF_Cheat);

namespace
{
	template <typename InterfaceType>
	UObject* FindInterface(const FHitResult& Hit)
	{
		if (UPrimitiveComponent* Component = Hit.GetComponent(); Cast<InterfaceType>(Component))
		{
			return Component;
		}
		AActor* Actor = Hit.GetActor();
		return Cast<InterfaceType>(Actor) ? Actor : nullptr;
	}

	/** Ray against an oriented box. Distances along the (unit) direction; false if missed. */
	bool SlabTest(const FVector& Origin, const FVector& Direction, const FDNILightVolume& Volume, double& OutEnter, double& OutExit, int32& OutAxis, double& OutSign)
	{
		const FTransform& T = Volume.Transform;
		const FVector O = T.InverseTransformPositionNoScale(Origin);
		const FVector D = T.InverseTransformVectorNoScale(Direction);
		double Enter = -UE_BIG_NUMBER, Exit = UE_BIG_NUMBER;
		OutAxis = 0;
		OutSign = -1.0;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const double E = Volume.Extent[Axis];
			if (FMath::Abs(D[Axis]) < 1.e-9)
			{
				if (O[Axis] < -E || O[Axis] > E)
				{
					return false;
				}
				continue;
			}
			double A = (-E - O[Axis]) / D[Axis];
			double B = (E - O[Axis]) / D[Axis];
			double Sign = -1.0;
			if (A > B)
			{
				Swap(A, B);
				Sign = 1.0;
			}
			if (A > Enter)
			{
				Enter = A;
				OutAxis = Axis;
				OutSign = Sign;
			}
			Exit = FMath::Min(Exit, B);
			if (Enter > Exit)
			{
				return false;
			}
		}
		OutEnter = Enter;
		OutExit = Exit;
		return Exit > 0.0;
	}

	FIntPoint GridCell(const FVector& P)
	{
		return DNIOpticsLayout::CellOf(P);
	}

	/** Volumes are indexed in plan on tiles this big (cm). A ray walks tiles, so a 1.5 km valley ray is ~400 steps, not 1500. */
	constexpr double VolumeTile = 400.0;
	FIntPoint TileOf(const FVector& P)
	{
		return FIntPoint(FMath::FloorToInt32(P.X / VolumeTile), FMath::FloorToInt32(P.Y / VolumeTile));
	}

	/** Ray (unit Direction) against an axis-aligned box: the part of [0, Length] inside it. */
	bool ClipToBox(const FVector& Origin, const FVector& Direction, double Length, const FBox& Box, double& OutT0, double& OutT1)
	{
		double T0 = 0.0, T1 = Length;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (FMath::Abs(Direction[Axis]) < 1.e-12)
			{
				if (Origin[Axis] < Box.Min[Axis] || Origin[Axis] > Box.Max[Axis])
				{
					return false;
				}
				continue;
			}
			double A = (Box.Min[Axis] - Origin[Axis]) / Direction[Axis];
			double B = (Box.Max[Axis] - Origin[Axis]) / Direction[Axis];
			if (A > B)
			{
				Swap(A, B);
			}
			T0 = FMath::Max(T0, A);
			T1 = FMath::Min(T1, B);
			if (T0 > T1)
			{
				return false;
			}
		}
		OutT0 = T0;
		OutT1 = T1;
		return true;
	}

}

UDNIOpticsSubsystem* UDNIOpticsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
}

bool UDNIOpticsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDNIOpticsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIOpticsSubsystem, STATGROUP_Tickables);
}

void UDNIOpticsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// While a save is read nothing is solved; one solve once everything is back.
	AfterReadHandle = DNISaveFormat::OnAfterRead().AddWeakLambda(this, [this](UWorld& Loaded)
	{
		if (&Loaded == GetWorld())
		{
			SolveNow();
		}
	});
}

void UDNIOpticsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// A placed ADNIBeamVisuals wins, so its look can be tuned in the level.
	for (TActorIterator<ADNIBeamVisuals> It(&InWorld); It; ++It)
	{
		Visuals = *It;
		break;
	}
	if (!Visuals)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Visuals = InWorld.SpawnActor<ADNIBeamVisuals>(Params);
	}

	// The valley's always-resident terrain for the solver, if TERRAIN baked one (dni.Optics.HeightfieldBake or tools/valley_heightfield.py).
	const FString Path = FPaths::ProjectContentDir() / TEXT("Valley/Data/valley_height.r32");
	FDNIValleyHeightfield& Field = GetMutableHeightfield();
	if (Field.LoadFile(Path))
	{
		UE_LOG(LogDNI, Display, TEXT("Optics: valley heightfield %d x %d at %.0f m from %s"), Field.SizeX, Field.SizeY, Field.Spacing / 100.0, *Path);
	}
}

const FDNIValleyHeightfield& UDNIOpticsSubsystem::GetHeightfield() const
{
	return const_cast<UDNIOpticsSubsystem*>(this)->GetMutableHeightfield();
}

FDNIValleyHeightfield& UDNIOpticsSubsystem::GetMutableHeightfield()
{
	if (!Heightfield)
	{
		Heightfield = MakeShared<FDNIValleyHeightfield>();
	}
	return *Heightfield;
}

void UDNIOpticsSubsystem::SetSunDirection(const FVector& TravelDirection)
{
	const FVector Clean = TravelDirection.GetSafeNormal();
	if (Clean.IsZero())
	{
		return;
	}
	const bool bWas = bExternalSun;
	bExternalSun = true;
	// 0.001 degrees: the patch 1.5 km away moves ~2.6 cm.
	if (!bWas || (Clean | ExternalSun) < FMath::Cos(FMath::DegreesToRadians(0.001)))
	{
		ExternalSun = Clean;
		RequestSolve();
	}
}

void UDNIOpticsSubsystem::Deinitialize()
{
	DNISaveFormat::OnAfterRead().Remove(AfterReadHandle);
	Sources.Reset();
	Receivers.Reset();
	Received.Reset();
	Segments.Reset();
	Volumes.Reset();
	CellAreas.Reset();
	CellLights.Reset();
	Visuals = nullptr;
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------------------------------------------- registration

void UDNIOpticsSubsystem::RegisterReceiver(UObject* Receiver)
{
	if (!Cast<IDNILightReceiver>(Receiver))
	{
		UE_LOG(LogDNI, Warning, TEXT("RegisterReceiver: %s does not implement IDNILightReceiver"), *GetNameSafe(Receiver));
		return;
	}
	Receivers.AddUnique(Receiver);
	RequestSolve();
}

void UDNIOpticsSubsystem::UnregisterReceiver(UObject* Receiver)
{
	Receivers.Remove(Receiver);
	Received.Remove(Receiver);
}

int32 UDNIOpticsSubsystem::RegisterVolume(UObject* Owner, const FDNILightVolume& Volume)
{
	if (!Owner)
	{
		return INDEX_NONE;
	}
	const int32 Handle = FreeVolumes.Num() ? FreeVolumes.Pop(EAllowShrinking::No) : Volumes.AddDefaulted();
	FVolumeEntry& Entry = Volumes[Handle];
	Entry.Owner = Owner;
	Entry.bLive = true;
	UpdateVolume(Handle, Volume);
	return Handle;
}

void UDNIOpticsSubsystem::UpdateVolume(int32 Handle, const FDNILightVolume& Volume)
{
	if (!Volumes.IsValidIndex(Handle) || !Volumes[Handle].bLive)
	{
		return;
	}
	FVolumeEntry& Entry = Volumes[Handle];
	FDNILightVolume Clean = Volume;
	Clean.Transform.SetScale3D(FVector::OneVector);
	Clean.Extent = Clean.Extent.ComponentMax(FVector(0.5));
	Clean.Absorb = FMath::Clamp(Clean.Absorb, 0.f, 1.f);
	if (Entry.Volume.Transform.Equals(Clean.Transform, 0.01) && Entry.Volume.Extent.Equals(Clean.Extent, 0.01) && Entry.Volume.Absorb == Clean.Absorb
		&& Entry.Bounds.IsValid)
	{
		return;
	}
	Entry.Volume = Clean;
	Entry.Bounds = FBox(-Clean.Extent, Clean.Extent).TransformBy(Clean.Transform);
	bVolumeGridDirty = true;
	RequestSolve();
}

void UDNIOpticsSubsystem::UnregisterVolume(int32 Handle)
{
	if (Volumes.IsValidIndex(Handle) && Volumes[Handle].bLive)
	{
		Volumes[Handle] = FVolumeEntry();
		FreeVolumes.Add(Handle);
		bVolumeGridDirty = true;
		RequestSolve();
	}
}

int32 UDNIOpticsSubsystem::RegisterCells(UObject* Owner, FIntPoint FirstCell, FIntPoint Size, int32 Level)
{
	if (!Owner)
	{
		return INDEX_NONE;
	}
	const int32 Handle = FreeCellAreas.Num() ? FreeCellAreas.Pop(EAllowShrinking::No) : CellAreas.AddDefaulted();
	FCellEntry& Entry = CellAreas[Handle];
	Entry.Owner = Owner;
	Entry.First = FirstCell;
	Entry.Size = Size.ComponentMax(FIntPoint(1, 1));
	Entry.Level = Level;
	Entry.bLive = true;
	RequestSolve();
	return Handle;
}

void UDNIOpticsSubsystem::UnregisterCells(int32 Handle)
{
	if (CellAreas.IsValidIndex(Handle) && CellAreas[Handle].bLive)
	{
		CellAreas[Handle] = FCellEntry();
		FreeCellAreas.Add(Handle);
		RequestSolve();
	}
}

int32 UDNIOpticsSubsystem::RegisterCellLight(UObject* Owner, FIntPoint FirstCell, FIntPoint Size, int32 Level, float PowerPerCell)
{
	if (!Owner)
	{
		return INDEX_NONE;
	}
	const int32 Handle = FreeCellLights.Num() ? FreeCellLights.Pop(EAllowShrinking::No) : CellLights.AddDefaulted();
	FCellLight& Light = CellLights[Handle];
	Light.Owner = Owner;
	Light.First = FirstCell;
	Light.Size = Size.ComponentMax(FIntPoint(1, 1));
	Light.Level = Level;
	Light.Power = FMath::Max(PowerPerCell, 0.f);
	Light.bLive = true;
	RequestSolve();
	return Handle;
}

void UDNIOpticsSubsystem::UpdateCellLight(int32 Handle, float PowerPerCell)
{
	if (CellLights.IsValidIndex(Handle) && CellLights[Handle].bLive && !FMath::IsNearlyEqual(CellLights[Handle].Power, PowerPerCell, 1.e-4f))
	{
		CellLights[Handle].Power = FMath::Max(PowerPerCell, 0.f);
		RequestSolve();
	}
}

void UDNIOpticsSubsystem::UnregisterCellLight(int32 Handle)
{
	if (CellLights.IsValidIndex(Handle) && CellLights[Handle].bLive)
	{
		CellLights[Handle] = FCellLight();
		FreeCellLights.Add(Handle);
		RequestSolve();
	}
}

void UDNIOpticsSubsystem::AddCellLights()
{
	for (const FCellLight& Light : CellLights)
	{
		if (!Light.bLive || Light.Power <= 0.f || !Light.Owner.IsValid())
		{
			continue;
		}
		for (int32 X = 0; X < Light.Size.X; ++X)
		{
			for (int32 Y = 0; Y < Light.Size.Y; ++Y)
			{
				const FIntVector Key(Light.First.X + X, Light.First.Y + Y, Light.Level);
				CellPower.FindOrAdd(Key) += Light.Power;
				CellDeposits.Emplace(Key, FCredit{ FObjectKey(), INDEX_NONE, Light.Power });
			}
		}
	}
}

void UDNIOpticsSubsystem::UnregisterOwner(UObject* Owner)
{
	for (int32 Index = 0; Index < CellLights.Num(); ++Index)
	{
		if (CellLights[Index].bLive && CellLights[Index].Owner.Get() == Owner)
		{
			UnregisterCellLight(Index);
		}
	}
	for (int32 Index = 0; Index < Volumes.Num(); ++Index)
	{
		if (Volumes[Index].bLive && Volumes[Index].Owner.Get() == Owner)
		{
			UnregisterVolume(Index);
		}
	}
	for (int32 Index = 0; Index < CellAreas.Num(); ++Index)
	{
		if (CellAreas[Index].bLive && CellAreas[Index].Owner.Get() == Owner)
		{
			UnregisterCells(Index);
		}
	}
	UnregisterReceiver(Owner);
}

void UDNIOpticsSubsystem::RegisterSource(ADNISunSource* Source)
{
	if (Source)
	{
		Sources.AddUnique(Source);
		RequestSolve();
	}
}

void UDNIOpticsSubsystem::UnregisterSource(ADNISunSource* Source)
{
	Sources.Remove(Source);
	RequestSolve();
}

// ---------------------------------------------------------------------------------------------------------------- queries

FDNIReceivedLight UDNIOpticsSubsystem::GetReceivedLight(const UObject* Receiver) const
{
	const FDNIReceivedLight* Found = Received.Find(Receiver);
	return Found ? *Found : FDNIReceivedLight();
}

bool UDNIOpticsSubsystem::GetIncomingFor(const UObject* Owner, FVector& OutDirection) const
{
	const FIncomingSum* Found = IncomingSums.Find(Owner);
	if (!Found || Found->Power <= UE_SMALL_NUMBER)
	{
		return false;
	}
	OutDirection = Found->Direction.GetSafeNormal();
	return !OutDirection.IsZero();
}

float UDNIOpticsSubsystem::GetCellPower(FIntPoint Cell, int32 Level) const
{
	const float* Found = CellPower.Find(FIntVector(Cell.X, Cell.Y, Level));
	return Found ? *Found : 0.f;
}

bool UDNIOpticsSubsystem::GetIncoming(const AActor* Actor, const UPrimitiveComponent* Component, FVector& OutDirection, float& OutPower) const
{
	struct FBeam
	{
		const AActor* Emitter;
		FVector Sum;
		float Power;
	};
	TArray<FBeam, TInlineAllocator<8>> Beams;
	OutPower = 0.f;
	for (const FDNIBeamSegment& Segment : Segments)
	{
		if (!Segment.bHit || Segment.HitActor.Get() != Actor || (Component && Segment.HitComponent.Get() != Component))
		{
			continue;
		}
		const FVector Direction = (Segment.End - Segment.Start).GetSafeNormal();
		const float Power = Segment.Arrived.GetLuminance();
		const AActor* Emitter = Segment.Emitter.Get();
		FBeam* Beam = Beams.FindByPredicate([&](const FBeam& Known) { return Known.Emitter == Emitter && (Known.Sum | Direction) > 0.9 * Known.Power; });
		if (!Beam)
		{
			Beam = &Beams.Add_GetRef({ Emitter, FVector::ZeroVector, 0.f });
		}
		Beam->Sum += Direction * Power;
		Beam->Power += Power;
		OutPower += Power;
	}
	const FBeam* Best = nullptr;
	for (const FBeam& Beam : Beams)
	{
		Best = !Best || Beam.Power > Best->Power ? &Beam : Best;
	}
	if (!Best)
	{
		return false;
	}
	OutDirection = Best->Sum.GetSafeNormal();
	return !OutDirection.IsZero();
}

bool UDNIOpticsSubsystem::Descends(int32 SegmentIndex, const AActor* Optic, int32 Head) const
{
	for (int32 Guard = 0; Segments.IsValidIndex(SegmentIndex) && Guard < 64; ++Guard)
	{
		const FDNIBeamSegment& Segment = Segments[SegmentIndex];
		if (Segment.Emitter.Get() == Optic && (Head < 0 || Segment.Head == Head))
		{
			return true;
		}
		SegmentIndex = Segment.Parent;
	}
	return false;
}

FDNIBeamReport UDNIOpticsSubsystem::ReportBeam(const AActor* Optic, int32 Head) const
{
	FDNIBeamReport Report;
	if (!Optic)
	{
		return Report;
	}
	FVector OriginSum = FVector::ZeroVector, LandingSum = FVector::ZeroVector, DirectionSum = FVector::ZeroVector;
	double LeaveWeight = 0.0, LandWeight = 0.0;
	for (const FDNIBeamSegment& Segment : Segments)
	{
		if (Segment.Emitter.Get() != Optic || (Head >= 0 && Segment.Head != Head))
		{
			continue;
		}
		const double Power = Segment.Power.GetLuminance();
		OriginSum += Segment.Start * Power;
		DirectionSum += (Segment.End - Segment.Start).GetSafeNormal() * Power;
		LeaveWeight += Power;
		Report.Leaving += static_cast<float>(Power);
		if (Segment.bHit)
		{
			const double Arrived = Segment.Arrived.GetLuminance();
			LandingSum += Segment.End * Power;
			LandWeight += Power;
			Report.Arriving += static_cast<float>(Arrived) + Segment.Stopped;
			Report.Ends.Add(Segment.End);
		}
	}
	if (LeaveWeight <= UE_SMALL_NUMBER)
	{
		return Report;
	}
	Report.bValid = true;
	Report.Origin = OriginSum / LeaveWeight;
	Report.Direction = DirectionSum.GetSafeNormal();
	Report.Landing = LandWeight > UE_SMALL_NUMBER ? LandingSum / LandWeight : Report.Origin + Report.Direction * GetMaxRayLength();

	TMap<FObjectKey, int32> Index;
	for (const FCredit& Entry : Credits)
	{
		if (Entry.Power <= 0.f || !Descends(Entry.Segment, Optic, Head))
		{
			continue;
		}
		UObject* Owner = Entry.Owner.ResolveObjectPtr();
		if (!Owner)
		{
			continue;
		}
		if (const int32* Found = Index.Find(Entry.Owner))
		{
			Report.Fed[*Found].Value += Entry.Power;
		}
		else
		{
			Index.Add(Entry.Owner, Report.Fed.Emplace(Owner, Entry.Power));
		}
	}
	Report.Fed.Sort([](const TPair<TWeakObjectPtr<UObject>, float>& A, const TPair<TWeakObjectPtr<UObject>, float>& B) { return A.Value > B.Value; });
	return Report;
}

void UDNIOpticsSubsystem::SetAiming(AActor* Emitter, bool bAiming)
{
	if (bAiming && Aimed != Emitter)
	{
		Aimed = Emitter;
		RequestSolve();
	}
	else if (!bAiming && Aimed == Emitter)
	{
		Aimed.Reset();
		RequestSolve();
	}
}

FVector UDNIOpticsSubsystem::GetSunDirection() const
{
	if (!TestSun.IsZero())
	{
		return TestSun;
	}
	if (bExternalSun)
	{
		return ExternalSun;
	}
	if (bValleyScale || DNIValley::IsValley(this))
	{
		return GetArcSun(GetSunBearing());
	}
	for (const TWeakObjectPtr<ADNISunSource>& Source : Sources)
	{
		if (Source.IsValid())
		{
			return Source->GetLightDirection();
		}
	}
	return DNIOpticsLayout::SourceDirection();
}

// ---------------------------------------------------------------------------------------------------------------- the valley sun

FVector UDNIOpticsSubsystem::ArcSun(double BearingDeg, double ElevationDeg)
{
	// Bearing 0 = north (-Y), 90 = east (+X); +Z up. Returns the travel direction (from the sun).
	const double B = FMath::DegreesToRadians(BearingDeg), E = FMath::DegreesToRadians(FMath::Max(ElevationDeg, -10.0));
	const FVector ToSun(FMath::Sin(B) * FMath::Cos(E), -FMath::Cos(B) * FMath::Cos(E), FMath::Sin(E));
	return -ToSun.GetSafeNormal();
}

double UDNIOpticsSubsystem::GetArcElevation(double BearingDeg) const
{
	const double Half = FMath::Max(1.0, static_cast<double>(SunArcHalfWidth));
	const double X = (BearingDeg - SunArcCentre) / Half;
	return SunPeakElevation * FMath::Cos(X * UE_DOUBLE_HALF_PI);
}

double UDNIOpticsSubsystem::GetSunRate() const
{
	const float Override = CVarSunRate.GetValueOnGameThread();
	return Override >= 0.f ? Override : SunDegPerMinute;
}

double UDNIOpticsSubsystem::GetSunBearing() const
{
	// Along the arc, then round again from its start (a new day) rather than ever leaving it.
	const double Span = 2.0 * FMath::Max(1.0, static_cast<double>(SunArcHalfWidth));
	const double Start = SunArcCentre - Span * 0.5;
	const double Along = FMath::Fmod(SunStartBearing - Start + SunMinutes * SunDegPerMinute, Span);
	return Start + (Along < 0.0 ? Along + Span : Along);
}

void UDNIOpticsSubsystem::SetSunBearing(double BearingDeg)
{
	// The clock is kept in minutes at the config rate, so a tuning override (dni.Sun.Rate) only changes how fast it runs from here on.
	SunMinutes = (BearingDeg - SunStartBearing) / FMath::Max(1.e-6, static_cast<double>(SunDegPerMinute));
	RequestSolve();
}

FVector UDNIOpticsSubsystem::DefaultSunDirection()
{
	const UDNIOpticsSubsystem* Defaults = GetDefault<UDNIOpticsSubsystem>();
	return ArcSun(Defaults->SunStartBearing, Defaults->GetArcElevation(Defaults->SunStartBearing));
}

void UDNIOpticsSubsystem::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	Ar << SunMinutes;
	Ar << bHasMark;
	Ar << MarkPoint;
	if (Ar.IsLoading())
	{
		if (bHasMark)
		{
			SetTargetMark(MarkPoint);
		}
		else
		{
			ClearTargetMark();
		}
		RequestSolve();
	}
}

// ---------------------------------------------------------------------------------------------------------------- the target mark

void UDNIOpticsSubsystem::SetTargetMark(const FVector& Point)
{
	MarkPoint = Point;
	bHasMark = true;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AActor* Flag = MarkActor.Get();
	if (!Flag)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Flag = World->SpawnActor<ADNITargetMark>(Point, FRotator::ZeroRotator, Params);
		MarkActor = Flag;
	}
	if (Flag)
	{
		Flag->SetActorLocation(Point);
	}
}

void UDNIOpticsSubsystem::ClearTargetMark()
{
	bHasMark = false;
	if (AActor* Flag = MarkActor.Get())
	{
		Flag->Destroy();
	}
	MarkActor.Reset();
}

bool UDNIOpticsSubsystem::MarkFromView(const APlayerController* Player)
{
	UWorld* World = GetWorld();
	if (!Player || !World)
	{
		return false;
	}
	FVector Eye;
	FRotator Look;
	Player->GetPlayerViewPoint(Eye, Look);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIMark), true, Player->GetPawn());
	if (AActor* Flag = MarkActor.Get())
	{
		Params.AddIgnoredActor(Flag);
	}
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * 6000.0, ECC_Visibility, Params))
	{
		return false;
	}
	SetTargetMark(Hit.ImpactPoint);
	return true;
}

bool UDNIOpticsSubsystem::MeasureToMark(const AActor* Optic, const FRotator& View, double& OutDistance, FVector2D& OutOffset) const
{
	if (!bHasMark || !Optic)
	{
		return false;
	}
	const FDNIBeamReport Report = ReportBeam(Optic, 0);
	if (!Report.bValid || Report.Arriving <= 0.f)
	{
		return false;
	}
	const FVector Delta = MarkPoint - Report.Landing;
	const FVector Beyond = FRotator(0.0, View.Yaw, 0.0).Vector();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Beyond);
	OutDistance = FVector(Delta.X, Delta.Y, 0.0).Size();
	OutOffset = FVector2D(Delta | Right, Delta | Beyond);
	return true;
}

float UDNIOpticsSubsystem::GetLossPerCm() const
{
	return FMath::Max(0.f, bValleyScale ? ValleyLossPerMetre : LossPerMetre) * 0.01f * DNIOpticsTuning::BeamClarity(this);
}

void UDNIOpticsSubsystem::AddGlowInput(AActor* Diffuser, const FLinearColor& Power)
{
	if (!Diffuser)
	{
		return;
	}
	FGlowInput* Input = GlowInputs.FindByPredicate([Diffuser](const FGlowInput& Known) { return Known.Diffuser.Get() == Diffuser; });
	if (!Input)
	{
		Input = &GlowInputs.AddDefaulted_GetRef();
		Input->Diffuser = Diffuser;
	}
	Input->Power += Power;
	if (Power.GetLuminance() > Input->Strongest)
	{
		Input->Strongest = Power.GetLuminance();
		Input->Segment = CurrentSegment;
	}
}

void UDNIOpticsSubsystem::PreviewGhost(AActor* InGhost)
{
	Ghost = InGhost;
}

// ---------------------------------------------------------------------------------------------------------------- solve

void UDNIOpticsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	TimeSinceSolve += DeltaTime;
	if (DNISaveFormat::IsLoading())
	{
		return;
	}
	// The sun clock: game time only (a paused or loading world does not tick this). A tuning rate override is folded in here.
	SunMinutes += DeltaTime / 60.0 * (GetSunRate() / FMath::Max(1.e-6, static_cast<double>(SunDegPerMinute)));
	// Ingrid's radio call (SIBLINGS) is the mark: follow her latest request. Reading only; it never moves a mirror.
	if (const UDNISiblings* Siblings = UDNISiblings::Get(this))
	{
		FVector Request;
		if (Siblings->GetRequest(Request) && (!bHasMark || !Request.Equals(MarkPoint, 1.0)))
		{
			SetTargetMark(Request);
		}
	}
	if (bSolveRequested || TimeSinceSolve * (bValleyScale ? ValleyIdleSolveRate : IdleSolveRate) >= 1.f)
	{
		SolveNow();
	}
	if (Visuals)
	{
		Visuals->Animate(DeltaTime);
		// A soft hum while the player stands in a beam.
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			FVector Eye;
			FRotator Look;
			PC->GetPlayerViewPoint(Eye, Look);
			const bool bInBeam = Visuals->IsInBeam(Eye) || Visuals->IsInBeam(Eye - FVector(0.0, 0.0, 80.0));
			if (bInBeam != bHumming)
			{
				bHumming = bInBeam;
				if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
				{
					Audio->SetLoop2D(TEXT("Beam.Hum"), bHumming, 1.f);
				}
			}
		}
	}
	if (AActor* GhostActor = Ghost.Get())
	{
		DNIOpticsPreview::DrawGhost(this, GhostActor);
	}
	SampleHeightfield();
	DrawDebug();
}

void UDNIOpticsSubsystem::SampleHeightfield()
{
	// Only a streamed (World Partition) valley with no baked file needs this: everything else is loaded and the traces are exact.
	UWorld* World = GetWorld();
	FDNIValleyHeightfield& Field = GetMutableHeightfield();
	if (!bValleyScale || !World || !World->IsPartitionedWorld() || (Field.IsValid() && Field.Source != TEXT("live")))
	{
		return;
	}
	if (!Field.IsValid())
	{
		FBox2D Area(ForceInit);
		for (const TWeakObjectPtr<ADNISunSource>& Source : Sources)
		{
			if (Source.IsValid())
			{
				const FVector At = Source->GetActorLocation();
				Area += FVector2D(At.X - LiveHeightfieldReach, At.Y - LiveHeightfieldReach);
				Area += FVector2D(At.X + LiveHeightfieldReach, At.Y + LiveHeightfieldReach);
			}
		}
		if (!Area.bIsValid)
		{
			return;
		}
		Field.Allocate(Area, LiveHeightfieldSpacing);
		Field.Source = TEXT("live");
		HeightfieldCursor = 0;
		UE_LOG(LogDNI, Display, TEXT("Optics: no baked valley heightfield; sampling loaded terrain into %d x %d at %.0f m"), Field.SizeX, Field.SizeY, Field.Spacing / 100.0);
	}
	const double Now = World->GetTimeSeconds();
	if (HeightfieldCursor >= Field.SizeX * Field.SizeY)
	{
		if (Now < HeightfieldNextPass)
		{
			return;
		}
		HeightfieldCursor = 0;
	}
	Field.SampleLoaded(World, 400, HeightfieldCursor);
	if (HeightfieldCursor >= Field.SizeX * Field.SizeY)
	{
		HeightfieldNextPass = Now + 20.0;
	}
}

void UDNIOpticsSubsystem::SolveNow()
{
	// A receiver or optic reacting to this solve may ask for another; it runs next tick.
	if (bSolving)
	{
		bSolveRequested = true;
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_OpticsSolve);
	TGuardValue<bool> Guard(bSolving, true);
	bSolveRequested = false;
	TimeSinceSolve = 0.f;
	++SolveCount;

	Trace();
	SpreadGlow();
	AddCellLights();
	CreditCells();
	if (Visuals)
	{
		Visuals->Refresh(Segments);
	}
	Dispatch();
}

void UDNIOpticsSubsystem::RebuildVolumeGrid()
{
	VolumeGrid.Reset();
	VolumeBoundsAll = FBox(ForceInit);
	for (int32 Index = 0; Index < Volumes.Num(); ++Index)
	{
		const FVolumeEntry& Entry = Volumes[Index];
		if (!Entry.bLive || !Entry.Owner.IsValid())
		{
			continue;
		}
		VolumeBoundsAll += Entry.Bounds;
		const FIntPoint Low = TileOf(Entry.Bounds.Min - FVector(1.0));
		const FIntPoint High = TileOf(Entry.Bounds.Max + FVector(1.0));
		for (int32 X = Low.X; X <= High.X; ++X)
		{
			for (int32 Y = Low.Y; Y <= High.Y; ++Y)
			{
				VolumeGrid.Add(FIntPoint(X, Y), Index);
			}
		}
	}
	VolumeStamp.SetNumZeroed(Volumes.Num());
	bVolumeGridDirty = false;
}

void UDNIOpticsSubsystem::Credit(UObject* Owner, int32 Segment, const FLinearColor& Power, const FVector& Direction)
{
	const float Luminance = Power.GetLuminance();
	if (!Owner || Luminance <= 0.f)
	{
		return;
	}
	FDNIReceivedLight& Light = Received.FindOrAdd(Owner);
	Light.Power += Power;
	++Light.RayCount;
	FIncomingSum& Sum = IncomingSums.FindOrAdd(Owner);
	Sum.Direction += Direction * Luminance;
	Sum.Power += Luminance;
	Credits.Add(FCredit{ FObjectKey(Owner), Segment, Luminance });
}

void UDNIOpticsSubsystem::Trace()
{
	Segments.Reset();
	Pending.Reset();
	PendingParent.Reset();
	PendingHead.Reset();
	PendingFree.Reset();
	Received.Reset();
	IncomingSums.Reset();
	Credits.Reset();
	GlowInputs.Reset();
	CellPower.Reset();
	CellDeposits.Reset();

	if (bVolumeGridDirty)
	{
		RebuildVolumeGrid();
	}
	VolumeStamp.SetNumZeroed(Volumes.Num());

	bValleyScale = false;
	for (const TWeakObjectPtr<ADNISunSource>& Source : Sources)
	{
		bValleyScale |= Source.IsValid() && Source->IsLongRange();
	}
	const double RayLength = GetMaxRayLength();
	const FDNIValleyHeightfield* Field = bValleyScale && Heightfield && Heightfield->IsValid() ? Heightfield.Get() : nullptr;

	for (int32 Index = Sources.Num() - 1; Index >= 0; --Index)
	{
		if (const ADNISunSource* Source = Sources[Index].Get())
		{
			const int32 Before = Pending.Num();
			Source->EmitRays(Pending);
			for (int32 Ray = Before; Ray < Pending.Num(); ++Ray)
			{
				PendingParent.Add(INDEX_NONE);
				PendingHead.Add(0);
				PendingFree.Add(Source->GetFreeLength());
			}
		}
		else
		{
			Sources.RemoveAt(Index);
		}
	}

	const UWorld* World = GetWorld();
	const double Loss = GetLossPerCm();

	struct FCrossing
	{
		double Enter;
		int32 Volume;
		int32 Axis;
		double Sign;
	};
	TArray<FCrossing, TInlineAllocator<16>> Crossings;

	// Breadth first: if the cap is ever reached, the source's own rays have all been handled.
	for (int32 Next = 0; Next < Pending.Num() && Segments.Num() < MaxSegments; ++Next)
	{
		const FDNILightRay Ray = Pending[Next];
		const int32 Parent = PendingParent[Next];
		const int32 Head = PendingHead[Next];
		const double Free = PendingFree[Next];

		// Complex so the light stops on the rock you see, not on a hull around it.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DNILightBeam), /*bTraceComplex*/ true);
		const AActor* Emitter = Ray.Emitter.Get();
		if (Emitter)
		{
			Params.AddIgnoredActor(Emitter);
			if (const ADNISunSource* Sun = Cast<ADNISunSource>(Emitter))
			{
				for (const TWeakObjectPtr<UPrimitiveComponent>& Part : Sun->GetHousing())
				{
					if (const UPrimitiveComponent* Component = Part.Get())
					{
						Params.AddIgnoredComponent(Component);
					}
				}
			}
		}

		FHitResult Hit;
		const FVector Far = Ray.Origin + Ray.Direction * RayLength;
		bool bHit = World->LineTraceSingleByChannel(Hit, Ray.Origin, Far, DNI_LightBeam, Params);
		// A source ray stopped by a small part right at the source (the Perfect Mirror's own panel): that part is the housing.
		if (const ADNISunSource* Sun = Cast<ADNISunSource>(Emitter))
		{
			for (int32 Retry = 0; Retry < 4 && bHit && Sun->AdoptHousing(Hit.GetComponent(), Hit.Distance); ++Retry)
			{
				Params.AddIgnoredComponent(Hit.GetComponent());
				bHit = World->LineTraceSingleByChannel(Hit, Ray.Origin, Far, DNI_LightBeam, Params);
			}
		}
		double Length = bHit ? Hit.Distance : RayLength;

		// Terrain that is streamed out (or not loaded yet) still blocks: the coarse heightfield, away from both ends of the ray where
		// the loaded collision is exact.
		if (Field)
		{
			double BlockAt;
			if (Field->FirstBlock(Ray.Origin, Ray.Direction, HeightfieldSkip, Length - (bHit ? HeightfieldSkip : 0.0), HeightfieldMargin, BlockAt))
			{
				bHit = true;
				Hit = FHitResult();
				Hit.Distance = static_cast<float>(BlockAt);
				Hit.ImpactPoint = Ray.Origin + Ray.Direction * BlockAt;
				Hit.Location = Hit.ImpactPoint;
				Hit.ImpactNormal = FVector::UpVector;
				Hit.Normal = FVector::UpVector;
				Hit.bBlockingHit = true;
				Length = BlockAt;
			}
		}

		// Volumes along the way: walk the grid cells the ray crosses in plan.
		Crossings.Reset();
		double ClipT0 = 0.0, ClipT1 = 0.0;
		if (VolumeGrid.Num() > 0 && ClipToBox(Ray.Origin, Ray.Direction, Length, VolumeBoundsAll.ExpandBy(2.0), ClipT0, ClipT1))
		{
			++Stamp;
			const FVector Begin = Ray.Origin + Ray.Direction * ClipT0;
			const FVector End = Ray.Origin + Ray.Direction * ClipT1;
			const FVector2D A(Begin.X / VolumeTile, Begin.Y / VolumeTile);
			const FVector2D B(End.X / VolumeTile, End.Y / VolumeTile);
			FIntPoint CellNow(FMath::FloorToInt32(A.X), FMath::FloorToInt32(A.Y));
			const FIntPoint CellLast(FMath::FloorToInt32(B.X), FMath::FloorToInt32(B.Y));
			const FVector2D Delta = B - A;
			const int32 StepX = Delta.X > 0 ? 1 : -1;
			const int32 StepY = Delta.Y > 0 ? 1 : -1;
			const double DtX = FMath::Abs(Delta.X) > 1.e-9 ? FMath::Abs(1.0 / Delta.X) : UE_BIG_NUMBER;
			const double DtY = FMath::Abs(Delta.Y) > 1.e-9 ? FMath::Abs(1.0 / Delta.Y) : UE_BIG_NUMBER;
			double NextX = FMath::Abs(Delta.X) > 1.e-9 ? ((StepX > 0 ? (CellNow.X + 1 - A.X) : (A.X - CellNow.X)) * DtX) : UE_BIG_NUMBER;
			double NextY = FMath::Abs(Delta.Y) > 1.e-9 ? ((StepY > 0 ? (CellNow.Y + 1 - A.Y) : (A.Y - CellNow.Y)) * DtY) : UE_BIG_NUMBER;
			for (int32 Steps = 0; Steps < 8192; ++Steps)
			{
				// Volumes are listed on every tile their bounds touch (plus 1 cm), so the tile alone is enough.
				{
					{
						for (auto It = VolumeGrid.CreateConstKeyIterator(CellNow); It; ++It)
						{
							const int32 VolumeIndex = It.Value();
							if (VolumeStamp[VolumeIndex] == Stamp)
							{
								continue;
							}
							VolumeStamp[VolumeIndex] = Stamp;
							const FVolumeEntry& Entry = Volumes[VolumeIndex];
							const UObject* Owner = Entry.Owner.Get();
							if (!Entry.bLive || !Owner || Owner == Emitter || (Emitter && Owner->GetTypedOuter<AActor>() == Emitter))
							{
								continue;
							}
							double Enter, Exit, Sign;
							int32 Axis;
							if (SlabTest(Ray.Origin, Ray.Direction, Entry.Volume, Enter, Exit, Axis, Sign) && Enter < Length)
							{
								Crossings.Add(FCrossing{ FMath::Max(0.0, Enter), VolumeIndex, Axis, Sign });
							}
						}
					}
				}
				if (CellNow == CellLast)
				{
					break;
				}
				if (NextX < NextY)
				{
					CellNow.X += StepX;
					NextX += DtX;
				}
				else
				{
					CellNow.Y += StepY;
					NextY += DtY;
				}
				if (FMath::Min(NextX, NextY) > 1.0 + 1.0 / FMath::Max(Delta.Size(), 1.0) && CellNow != CellLast)
				{
					// Past the end in both axes: numerical drift. Finish on the last cell.
					CellNow = CellLast;
				}
			}
			Crossings.Sort([](const FCrossing& X, const FCrossing& Y) { return X.Enter < Y.Enter; });
		}

		const int32 SegmentIndex = Segments.AddDefaulted();
		const FVector Direction = Ray.Direction;
		const auto Decay = [Loss, Free](double At) { return static_cast<float>(FMath::Exp(-Loss * FMath::Max(0.0, At - Free))); };

		float Transmitted = 1.f;
		float StoppedPower = 0.f;
		UObject* StoppedBy = nullptr;
		FVector StopNormal = FVector::ZeroVector;
		for (const FCrossing& Crossing : Crossings)
		{
			const FVolumeEntry& Entry = Volumes[Crossing.Volume];
			const FLinearColor Here = Ray.Power * (Transmitted * Decay(Crossing.Enter));
			UObject* Owner = Entry.Owner.Get();
			if (Entry.Volume.Absorb >= 0.999f)
			{
				Credit(Owner, SegmentIndex, Here, Direction);
				StoppedPower = Here.GetLuminance();
				Length = Crossing.Enter;
				StoppedBy = Owner;
				FVector Local = FVector::ZeroVector;
				Local[Crossing.Axis] = Crossing.Sign;
				StopNormal = Entry.Volume.Transform.TransformVectorNoScale(Local);
				Transmitted = 0.f;
				break;
			}
			Credit(Owner, SegmentIndex, Here * Entry.Volume.Absorb, Direction);
			Transmitted *= 1.f - Entry.Volume.Absorb;
		}

		{
			FDNIBeamSegment& Segment = Segments[SegmentIndex];
			Segment.Start = Ray.Origin;
			Segment.End = Ray.Origin + Direction * Length;
			Segment.Power = Ray.Power;
			Segment.Arrived = StoppedBy ? FLinearColor::Black : Ray.Power * (Transmitted * Decay(Length));
			Segment.Stopped = StoppedPower;
			Segment.Bounce = Ray.Bounce;
			Segment.Parent = Parent;
			Segment.Head = Head;
			Segment.Emitter = Ray.Emitter;
			Segment.StartRadius = Ray.BundleRadius;
			Segment.EndRadius = FMath::Max(0.f, Ray.BundleRadius + Ray.Spread * static_cast<float>(Length));
			Segment.bHit = bHit || StoppedBy;
			if (StoppedBy)
			{
				Segment.HitNormal = StopNormal;
				Segment.HitActor = Cast<AActor>(StoppedBy) ? Cast<AActor>(StoppedBy) : StoppedBy->GetTypedOuter<AActor>();
				Segment.HitComponent = Cast<UPrimitiveComponent>(StoppedBy);
			}
			else if (bHit)
			{
				Segment.HitNormal = Hit.ImpactNormal;
				Segment.HitActor = Hit.GetActor();
				Segment.HitComponent = Hit.GetComponent();
			}
		}
		if (StoppedBy || !bHit)
		{
			continue;
		}

		const FLinearColor Arrived = Segments[SegmentIndex].Arrived;
		FLinearColor Absorbed = Arrived;
		UObject* Surface = FindInterface<IDNIOpticalSurface>(Hit);
		if (Surface)
		{
			FDNILightRay In = Ray;
			In.Power = Arrived;
			Emitted.Reset();
			CurrentSegment = SegmentIndex;
			Cast<IDNIOpticalSurface>(Surface)->InteractWithLight(In, Hit, Emitted);
			CurrentSegment = INDEX_NONE;

			FLinearColor Sent = FLinearColor::Black;
			for (const FDNILightRay& Out : Emitted)
			{
				Sent += Out.Power;
			}
			// An optic cannot create light, whatever it claims.
			const FLinearColor Scale(
				Sent.R > Arrived.R ? Arrived.R / Sent.R : 1.f,
				Sent.G > Arrived.G ? Arrived.G / Sent.G : 1.f,
				Sent.B > Arrived.B ? Arrived.B / Sent.B : 1.f);

			// Outputs are appended in head order: the index is the head.
			for (int32 OutHead = 0; OutHead < Emitted.Num(); ++OutHead)
			{
				FDNILightRay Out = Emitted[OutHead];
				Out.Power *= Scale;
				Out.Direction = Out.Direction.GetSafeNormal();
				Out.Bounce = Ray.Bounce + 1;
				Out.Emitter = Hit.GetActor();
				Absorbed -= Out.Power;
				if (Out.Bounce <= MaxBounces && !Out.Direction.IsZero() && Out.Power.GetLuminance() >= MinRayPower)
				{
					Pending.Add(Out);
					PendingParent.Add(SegmentIndex);
					PendingHead.Add(OutHead);
					PendingFree.Add(static_cast<float>(FMath::Max(0.0, Free - Length)));
					Segments[SegmentIndex].bContinues = true;
				}
			}
			Absorbed = FLinearColor(FMath::Max(0.f, Absorbed.R), FMath::Max(0.f, Absorbed.G), FMath::Max(0.f, Absorbed.B));
		}

		// Something that both redirects and uses light is credited with what it kept.
		if (UObject* Receiver = FindInterface<IDNILightReceiver>(Hit))
		{
			Receivers.AddUnique(Receiver);
			Credit(Receiver, SegmentIndex, Absorbed, Direction);
		}
		else if (!Surface)
		{
			// Light ending on a surface lights that grid cell.
			const FVector At = Segments[SegmentIndex].End;
			const FIntPoint Cell = GridCell(At - Direction * 0.5);
			const FIntVector Key(Cell.X, Cell.Y, DNIOpticsLayout::LevelOf(At.Z));
			const float Power = Absorbed.GetLuminance();
			CellPower.FindOrAdd(Key) += Power;
			CellDeposits.Emplace(Key, FCredit{ FObjectKey(), SegmentIndex, Power });
		}
	}
}

void UDNIOpticsSubsystem::SpreadGlow()
{
	TArray<FDNIGlowCell, TInlineAllocator<96>> Cells;
	for (const FGlowInput& Input : GlowInputs)
	{
		ADNIDiffuser* Diffuser = Cast<ADNIDiffuser>(Input.Diffuser.Get());
		if (!Diffuser)
		{
			continue;
		}
		Cells.Reset();
		Diffuser->GetGlowCells(Cells);
		const float Total = Input.Power.GetLuminance();
		for (const FDNIGlowCell& Cell : Cells)
		{
			const FIntVector Key(Cell.Cell.X, Cell.Cell.Y, Cell.Level);
			const float Power = Total * Cell.Share * (Cell.bBlocked ? 0.f : 1.f);
			if (Power <= 0.f)
			{
				continue;
			}
			CellPower.FindOrAdd(Key) += Power;
			CellDeposits.Emplace(Key, FCredit{ FObjectKey(), Input.Segment, Power });
		}
		Diffuser->SetGlowPower(Input.Power);
	}
}

void UDNIOpticsSubsystem::CreditCells()
{
	if (CellDeposits.Num() == 0)
	{
		return;
	}
	TMultiMap<FIntVector, int32> Owners;
	for (int32 Index = 0; Index < CellAreas.Num(); ++Index)
	{
		const FCellEntry& Area = CellAreas[Index];
		if (!Area.bLive || !Area.Owner.IsValid())
		{
			continue;
		}
		for (int32 X = 0; X < Area.Size.X; ++X)
		{
			for (int32 Y = 0; Y < Area.Size.Y; ++Y)
			{
				Owners.Add(FIntVector(Area.First.X + X, Area.First.Y + Y, Area.Level), Index);
			}
		}
	}
	if (Owners.Num() == 0)
	{
		return;
	}
	for (const TPair<FIntVector, FCredit>& Deposit : CellDeposits)
	{
		for (auto It = Owners.CreateConstKeyIterator(Deposit.Key); It; ++It)
		{
			UObject* Owner = CellAreas[It.Value()].Owner.Get();
			const FDNIBeamSegment* Segment = Segments.IsValidIndex(Deposit.Value.Segment) ? &Segments[Deposit.Value.Segment] : nullptr;
			const FVector Direction = Segment ? (Segment->End - Segment->Start).GetSafeNormal() : FVector::DownVector;
			Credit(Owner, Deposit.Value.Segment, FLinearColor(Deposit.Value.Power, Deposit.Value.Power, Deposit.Value.Power), Direction);
		}
	}
}

void UDNIOpticsSubsystem::Dispatch()
{
	// Everyone who asked to hear, plus volume and cell owners that implement the interface. Copied: a receiver may unregister from inside.
	TArray<TWeakObjectPtr<UObject>> Targets = Receivers;
	for (const FVolumeEntry& Entry : Volumes)
	{
		if (Entry.bLive && Cast<IDNILightReceiver>(Entry.Owner.Get()))
		{
			Targets.AddUnique(Entry.Owner);
		}
	}
	for (const FCellEntry& Entry : CellAreas)
	{
		if (Entry.bLive && Cast<IDNILightReceiver>(Entry.Owner.Get()))
		{
			Targets.AddUnique(Entry.Owner);
		}
	}
	for (const TWeakObjectPtr<UObject>& Target : Targets)
	{
		UObject* Object = Target.Get();
		if (IDNILightReceiver* Receiver = Cast<IDNILightReceiver>(Object))
		{
			Receiver->ReceiveLight(GetReceivedLight(Object));
		}
	}
	Receivers.RemoveAll([](const TWeakObjectPtr<UObject>& Entry) { return !Entry.IsValid(); });
}

// ---------------------------------------------------------------------------------------------------------------- debug views

void UDNIOpticsSubsystem::DrawDebug() const
{
	const int32 Mode = CVarBeamDebug.GetValueOnGameThread();
	if (Mode <= 0)
	{
		return;
	}
	ULineBatchComponent* Lines = GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::Foreground);
	if (!Lines)
	{
		return;
	}
	for (const FDNIBeamSegment& Segment : Segments)
	{
		// Brightness shows the power the ray still carries at each end.
		const float Lum = FMath::Clamp(Segment.Power.GetLuminance() * 256.f, 0.15f, 1.f);
		const FLinearColor Colour = Segment.Bounce == 0 ? FLinearColor(0.2f, 1.f, 0.2f) : Segment.Bounce == 1 ? FLinearColor(1.f, 1.f, 0.1f) : FLinearColor(1.f, 0.5f, 0.05f);
		Lines->DrawLine(Segment.Start, Segment.End, Colour * Lum, SDPG_Foreground, 0.f, 0.f);
	}
	if (Mode < 2)
	{
		return;
	}
	// Volumes: white edges, red when they absorb all.
	for (const FVolumeEntry& Entry : Volumes)
	{
		if (!Entry.bLive)
		{
			continue;
		}
		const FLinearColor Colour = Entry.Volume.Absorb >= 0.999f ? FLinearColor::Red : FLinearColor(0.85f, 0.85f, 1.f);
		Lines->DrawBox(Entry.Volume.Transform.GetLocation(), Entry.Volume.Extent, Entry.Volume.Transform.GetRotation(), Colour, 0.f, SDPG_Foreground, 0.6f);
	}
	// Lit cells: an outline, brighter with more power.
	for (const TPair<FIntVector, float>& Cell : CellPower)
	{
		const float Strength = FMath::Clamp(Cell.Value * 8.f, 0.1f, 1.f);
		const FVector Centre = DNIOpticsLayout::CellCentre(FIntPoint(Cell.Key.X, Cell.Key.Y), Cell.Key.Z * DNIOpticsLayout::Cell + 3.0);
		Lines->DrawBox(Centre, FVector(48.0, 48.0, 0.5), FQuat::Identity, FLinearColor(1.f, 0.6f, 0.1f) * Strength, 0.f, SDPG_Foreground, 1.f);
	}
	// Optic glass normals and aim.
	for (TActorIterator<ADNIOpticStand> It(GetWorld()); It; ++It)
	{
		It->DrawOpticDebug(Lines);
	}
#if ENABLE_DRAW_DEBUG
	for (const TPair<FObjectKey, FDNIReceivedLight>& Pair : Received)
	{
		const UObject* Owner = Pair.Key.ResolveObjectPtr();
		const AActor* Actor = Cast<AActor>(Owner) ? Cast<AActor>(Owner) : Owner ? Owner->GetTypedOuter<AActor>() : nullptr;
		if (Actor && Pair.Value.Intensity() > 0.0001f)
		{
			DrawDebugString(GetWorld(), Actor->GetActorLocation() + FVector(0.0, 0.0, 90.0),
				FString::Printf(TEXT("%.3f"), Pair.Value.Intensity()), nullptr, FColor::White, 0.f, true, 1.1f);
		}
	}
	for (const TPair<FIntVector, float>& Cell : CellPower)
	{
		if (Cell.Value > 0.002f)
		{
			DrawDebugString(GetWorld(), DNIOpticsLayout::CellCentre(FIntPoint(Cell.Key.X, Cell.Key.Y), Cell.Key.Z * DNIOpticsLayout::Cell + 8.0),
				FString::Printf(TEXT("%.3f"), Cell.Value), nullptr, FColor(255, 170, 60), 0.f, true, 0.9f);
		}
	}
#endif
}
