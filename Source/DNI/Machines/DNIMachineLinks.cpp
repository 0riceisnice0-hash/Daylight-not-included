#include "Machines/DNIMachineLinks.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Core/DNIGame.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropDefs.h"
#include "Crops/DNICropPlant.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Optics/DNIAimable.h"
#include "Optics/DNIOpticStand.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"

#include <concepts>
#include <type_traits>

// The other owners' new APIs are landing during the day. Each call below asks the compiler whether the new call exists
// (a C++20 requires-expression on a template parameter) and otherwise uses what is in Source today. No switches to flip.

namespace
{
	// ---------------------------------------------------------------------------------------------------------------- belts
	template <class TFactory>
	bool CanAcceptImpl(TFactory* Factory, const FIntVector& Grid, const FIntPoint& From)
	{
		if constexpr (requires(TFactory* F, FIntVector G, FIntPoint P) { F->CanAcceptItem(G, P); })
		{
			return Factory->CanAcceptItem(Grid, From);
		}
		else
		{
			// Yesterday's belts: ground only, items enter mid-belt from above.
			if (Grid.Z != 0)
			{
				return false;
			}
			auto* Belt = Factory->FindBelt(FIntPoint(Grid.X, Grid.Y));
			if (!Belt)
			{
				return false;
			}
			using TBelt = std::remove_pointer_t<decltype(Belt)>;
			const double Middle = TBelt::LengthFor(0) * 0.5;
			for (const auto& Item : Belt->GetItems())
			{
				if (FMath::Abs(Item.Left - Middle) < TFactory::Spacing)
				{
					return false;
				}
			}
			return true;
		}
	}

	template <class TFactory>
	bool InsertImpl(TFactory* Factory, const FIntVector& Grid, FName Item, const FIntPoint& From, const FVector& DropAt)
	{
		if constexpr (requires(TFactory* F, FIntVector G, FName I, FIntPoint P, FVector V) { F->InsertItem(G, I, P, V); })
		{
			return Factory->InsertItem(Grid, Item, From, DropAt);
		}
		else
		{
			if (!CanAcceptImpl(Factory, Grid, From))
			{
				return false;
			}
			auto* Belt = Factory->FindBelt(FIntPoint(Grid.X, Grid.Y));
			using TBelt = std::remove_pointer_t<decltype(Belt)>;
			Belt->Enter(Item, 0, TBelt::LengthFor(0) * 0.5, static_cast<uint16>(FMath::Rand() & 0xffff), 0.f);
			return true;
		}
	}

	template <class TFactory>
	bool HasTakerImpl(TFactory* Factory, const FIntVector& Grid)
	{
		if constexpr (requires(TFactory* F, FIntVector G) { F->FindBelt(G); })
		{
			if (Factory->FindBelt(Grid))
			{
				return true;
			}
			// Crates and chutes: anything that would take an item from some side.
			for (int32 Rot = 0; Rot < 4; ++Rot)
			{
				const FIntPoint Side = DNIMachineLinks::Step(Rot);
				if (CanAcceptImpl(Factory, Grid, FIntPoint(Grid.X, Grid.Y) - Side))
				{
					return true;
				}
			}
			return false;
		}
		else
		{
			return Grid.Z == 0 && Factory->FindBelt(FIntPoint(Grid.X, Grid.Y)) != nullptr;
		}
	}

	// ---------------------------------------------------------------------------------------------------------------- crops
	template <class TBed>
	TBed* FindBedImpl(UWorld* World, const FIntVector& Grid)
	{
		if constexpr (requires(UWorld* W, FIntVector G) { { TBed::FindAt(W, G) } -> std::convertible_to<TBed*>; })
		{
			return TBed::FindAt(World, Grid);
		}
		else if constexpr (requires(UWorld* W, FIntPoint C) { { TBed::FindAt(W, C) } -> std::convertible_to<TBed*>; })
		{
			// Beds stand on the ground or on a deck; the look-up by cell finds the one there. Check the level by height.
			TBed* Bed = TBed::FindAt(World, FIntPoint(Grid.X, Grid.Y));
			if (Bed && DNIMachineLinks::ToGrid(Bed->GetActorLocation() + FVector(0.0, 0.0, 1.0)).Z != Grid.Z)
			{
				return nullptr;
			}
			return Bed;
		}
		else
		{
			return nullptr;
		}
	}

	template <class TBed>
	bool IsRipeImpl(const TBed* Bed)
	{
		if constexpr (requires(const TBed* B) { { B->IsRipe() } -> std::convertible_to<bool>; })
		{
			return Bed->IsRipe();
		}
		else
		{
			return false;
		}
	}

	template <class TBed>
	FVector FruitAtImpl(const TBed* Bed)
	{
		if constexpr (requires(const TBed* B) { { B->GetFruitWorldLocation() } -> std::convertible_to<FVector>; })
		{
			return Bed->GetFruitWorldLocation();
		}
		else
		{
			return Bed->GetActorLocation() + FVector(0.0, 0.0, 60.0);
		}
	}

	template <class TBed>
	FName HarvestImpl(TBed* Bed, int32& Count)
	{
		Count = 0;
		if constexpr (requires(TBed* B, int32& N) { { B->Harvest(N, nullptr) } -> std::convertible_to<FName>; })
		{
			const FName Item = Bed->Harvest(Count, nullptr);
			Count = Item.IsNone() ? 0 : FMath::Max(1, Count);
			return Item;
		}
		else if constexpr (requires(TBed* B) { { B->Harvest() } -> std::convertible_to<FName>; })
		{
			const FName Item = Bed->Harvest();
			Count = Item.IsNone() ? 0 : 1;
			return Item;
		}
		else
		{
			return NAME_None;
		}
	}

	template <class TBed>
	float MoistureImpl(const TBed* Bed)
	{
		if constexpr (requires(const TBed* B) { { B->GetMoisture() } -> std::convertible_to<float>; })
		{
			return Bed->GetMoisture();
		}
		else
		{
			return -1.f;
		}
	}

	template <class TBed>
	void WaterImpl(UWorld* World, TBed* Bed, float PerSecond, float DeltaTime)
	{
		if constexpr (requires(UWorld* W, FVector V, float A) { TBed::WaterAt(W, V, A); })
		{
			// CROPS: Amount is soil moisture per second, called every tick.
			TBed::WaterAt(World, Bed->GetActorLocation(), PerSecond * DeltaTime);
		}
		else if constexpr (requires(TBed* B, float A) { B->AddWater(A); })
		{
			Bed->AddWater(PerSecond * DeltaTime);
		}
	}

	template <class TBed>
	bool IsEmptyImpl(const TBed* Bed)
	{
		if constexpr (requires(const TBed* B) { { B->IsEmpty() } -> std::convertible_to<bool>; })
		{
			return Bed->IsEmpty();
		}
		else
		{
			return false;
		}
	}

	template <class TBed>
	bool PlantImpl(TBed* Bed, FName Seed)
	{
		if constexpr (requires(TBed* B, FName S) { { B->PlantSeedItem(S) } -> std::convertible_to<bool>; })
		{
			return Bed->PlantSeedItem(Seed);
		}
		else
		{
			return false;
		}
	}

	template <class TBed>
	FName LastSeedImpl(const TBed* Bed)
	{
		if constexpr (requires(const TBed* B) { { B->GetLastSeed() } -> std::convertible_to<FName>; })
		{
			return Bed->GetLastSeed();
		}
		else
		{
			return NAME_None;
		}
	}

	// ---------------------------------------------------------------------------------------------------------------- light
	template <class TOptics>
	int32 RegisterPanelImpl(TOptics* Optics, UObject* Owner, const FTransform& Panel, const FVector& Half, const FIntVector& First, const FIntPoint& Cells)
	{
		if constexpr (requires(TOptics* O, UObject* W, FTransform X, FVector E) { { O->RegisterVolume(W, { X, E, 1.0f }) } -> std::convertible_to<int32>; })
		{
			const int32 Handle = Optics->RegisterVolume(Owner, { Panel, Half, 1.0f });
			if constexpr (requires(TOptics* O, UObject* W, FIntPoint A, int32 L) { O->RegisterCells(W, A, A, L); })
			{
				Optics->RegisterCells(Owner, FIntPoint(First.X, First.Y), Cells, First.Z);
			}
			return Handle;
		}
		else
		{
			Optics->RegisterReceiver(Owner);
			return INDEX_NONE;
		}
	}

	template <class TOptics>
	void UpdatePanelImpl(TOptics* Optics, int32 Handle, const FTransform& Panel, const FVector& Half)
	{
		if constexpr (requires(TOptics* O, int32 H, FTransform X, FVector E) { O->UpdateVolume(H, { X, E, 1.0f }); })
		{
			if (Handle != INDEX_NONE)
			{
				Optics->UpdateVolume(Handle, { Panel, Half, 1.0f });
			}
		}
	}

	template <class TOptics>
	void UnregisterImpl(TOptics* Optics, UObject* Owner)
	{
		if constexpr (requires(TOptics* O, UObject* W) { O->UnregisterOwner(W); })
		{
			Optics->UnregisterOwner(Owner);
		}
		Optics->UnregisterReceiver(Owner);
	}

	template <class TOptics>
	float CreditImpl(const TOptics* Optics, const UObject* Owner)
	{
		if constexpr (requires(const TOptics* O, const UObject* W) { { O->GetCredit(W) } -> std::convertible_to<float>; })
		{
			return Optics->GetCredit(Owner);
		}
		else
		{
			return Optics->GetReceivedLight(Owner).Intensity();
		}
	}

	template <class TOptics>
	bool IncomingImpl(const TOptics* Optics, const AActor* Owner, FVector& Out)
	{
		if constexpr (requires(const TOptics* O, const UObject* W, FVector& D) { { O->GetIncomingFor(W, D) } -> std::convertible_to<bool>; })
		{
			return Optics->GetIncomingFor(Owner, Out);
		}
		else
		{
			float Power = 0.f;
			return Optics->GetIncoming(Owner, nullptr, Out, Power) && Power > 0.f;
		}
	}
}

namespace
{
	template <class TOptics>
	int32 CellLightImpl(TOptics* Optics, UObject* Owner, const FIntPoint& First, const FIntPoint& Size, int32 Level, float Power)
	{
		if constexpr (requires(TOptics* O, UObject* W, FIntPoint A, int32 L, float P) { { O->RegisterCellLight(W, A, A, L, P) } -> std::convertible_to<int32>; })
		{
			return Optics->RegisterCellLight(Owner, First, Size, Level, Power);
		}
		else
		{
			return INDEX_NONE;
		}
	}

	template <class TOptics>
	void UpdateCellLightImpl(TOptics* Optics, int32 Handle, float Power)
	{
		if constexpr (requires(TOptics* O, int32 H, float P) { O->UpdateCellLight(H, P); })
		{
			Optics->UpdateCellLight(Handle, Power);
		}
	}

	template <class TBed>
	bool FertiliseImpl(TBed* Bed)
	{
		if constexpr (requires(TBed* B) { { B->FertiliseAuto() } -> std::convertible_to<bool>; })
		{
			return Bed->FertiliseAuto();
		}
		else
		{
			return false;
		}
	}
}

namespace DNIMachineLinks
{
	FIntVector ToGrid(const FVector& World)
	{
		return FIntVector(FMath::FloorToInt32(World.X / Cell), FMath::FloorToInt32(World.Y / Cell), FMath::Max(0, FMath::FloorToInt32(World.Z / LevelHeight)));
	}

	FVector Floor(const FIntVector& Grid)
	{
		return FVector(Grid.X * Cell + Cell * 0.5, Grid.Y * Cell + Cell * 0.5, Grid.Z * LevelHeight);
	}

	FIntPoint Step(int32 Rot)
	{
		switch (((Rot % 4) + 4) % 4)
		{
		case 0: return FIntPoint(1, 0);
		case 1: return FIntPoint(0, 1);
		case 2: return FIntPoint(-1, 0);
		default: return FIntPoint(0, -1);
		}
	}

	int32 RotOf(double YawDeg)
	{
		return ((FMath::RoundToInt32(FRotator::NormalizeAxis(YawDeg) / 90.0) % 4) + 4) % 4;
	}

	double BeltSurface()
	{
		return 30.0;
	}

	bool CanAcceptItem(UWorld* World, const FIntVector& Grid, const FIntPoint& FromCell)
	{
		UDNIFactorySubsystem* Factory = World ? World->GetSubsystem<UDNIFactorySubsystem>() : nullptr;
		return Factory && CanAcceptImpl(Factory, Grid, FromCell);
	}

	bool InsertItem(UWorld* World, const FIntVector& Grid, FName Item, const FIntPoint& FromCell, const FVector& DropAt)
	{
		UDNIFactorySubsystem* Factory = World ? World->GetSubsystem<UDNIFactorySubsystem>() : nullptr;
		return Factory && InsertImpl(Factory, Grid, Item, FromCell, DropAt);
	}

	bool HasItemTaker(UWorld* World, const FIntVector& Grid)
	{
		UDNIFactorySubsystem* Factory = World ? World->GetSubsystem<UDNIFactorySubsystem>() : nullptr;
		return Factory && HasTakerImpl(Factory, Grid);
	}

	AActor* FindBed(UWorld* World, const FIntVector& Grid)
	{
		return World ? FindBedImpl<ADNICropBed>(World, Grid) : nullptr;
	}

	bool IsRipe(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop && IsRipeImpl(Crop);
	}

	FVector GetFruitLocation(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop ? FruitAtImpl(Crop) : (Bed ? Bed->GetActorLocation() : FVector::ZeroVector);
	}

	FName Harvest(AActor* Bed, int32& OutCount)
	{
		OutCount = 0;
		ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop ? HarvestImpl(Crop, OutCount) : NAME_None;
	}

	float GetMoisture(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop ? MoistureImpl(Crop) : -1.f;
	}

	void Water(UWorld* World, AActor* Bed, float AmountPerSecond, float DeltaTime)
	{
		if (ADNICropBed* Crop = Cast<ADNICropBed>(Bed))
		{
			WaterImpl(World, Crop, AmountPerSecond, DeltaTime);
		}
	}

	bool IsBedEmpty(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop && IsEmptyImpl(Crop);
	}

	bool PlantSeed(AActor* Bed, FName SeedItem)
	{
		ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop && IsSeed(SeedItem) && PlantImpl(Crop, SeedItem);
	}

	FName LastSeed(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop ? LastSeedImpl(Crop) : NAME_None;
	}

	bool IsSeed(FName Item)
	{
		return !Item.IsNone() && DNICrops::FromSeed(Item) != nullptr;
	}

	UStaticMesh* FruitMesh(FName Item)
	{
		if (UStaticMesh* Mesh = DNICrops::GetFruitMesh(Item))
		{
			return Mesh;
		}
		if (UStaticMesh* Mesh = DNICrops::GetBeltMesh(Item))
		{
			return Mesh;
		}
		if (UStaticMesh* Mesh = DNIArt::Mesh(TEXT("SM_Tomato_Fruit")))
		{
			return Mesh;
		}
		return DNIArt::Shape(TEXT("Sphere"));
	}

	int32 RegisterPanel(UObject* Owner, const FTransform& Panel, const FVector& HalfSize, const FIntVector& FirstCell, const FIntPoint& Cells)
	{
		UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
		return Optics ? RegisterPanelImpl(Optics, Owner, Panel, HalfSize, FirstCell, Cells) : INDEX_NONE;
	}

	void UpdatePanel(int32 Handle, const FTransform& Panel, const FVector& HalfSize)
	{
		// The handle belongs to whichever world registered it; there is only ever one game world.
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (World && World->IsGameWorld())
			{
				if (UDNIOpticsSubsystem* Optics = World->GetSubsystem<UDNIOpticsSubsystem>())
				{
					UpdatePanelImpl(Optics, Handle, Panel, HalfSize);
				}
			}
		}
	}

	void UnregisterReceiver(UObject* Owner)
	{
		UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		if (UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr)
		{
			UnregisterImpl(Optics, Owner);
		}
	}

	float GetCredit(const UObject* Owner)
	{
		const UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		const UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
		return Optics ? FMath::Max(0.f, CreditImpl(Optics, Owner)) : 0.f;
	}

	bool GetIncoming(const AActor* Owner, FVector& OutDirection)
	{
		const UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		const UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
		return Optics && IncomingImpl(Optics, Owner, OutDirection);
	}

	void PlaySfx(const UObject* WorldContext, FName Name, const FVector& At, float Volume, float Pitch)
	{
		UDNIAudioSubsystem::Sfx(WorldContext, Name, At, Volume, Pitch);
	}

	void SetLoop(FName Loop, AActor* Emitter, float Intensity)
	{
		if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(Emitter))
		{
			Audio->SetLoopEmitter(Loop, Emitter, Intensity);
		}
	}

	void ClearLoop(FName Loop, AActor* Emitter)
	{
		if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(Emitter))
		{
			Audio->ClearLoopEmitter(Loop, Emitter);
		}
	}

	int32 UpgradeLevel(const UWorld* World, FName Upgrade)
	{
		// PROGRESSION has not said yet how upgrades are read; a farm counter "Upgrade.<Name>" is the assumption.
		const UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
		return Farm ? FMath::Max(0, Farm->GetCounter(FName(*FString::Printf(TEXT("Upgrade.%s"), *Upgrade.ToString())))) : 0;
	}

	void Reach(UWorld* World, FName Milestone)
	{
		if (UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr)
		{
			Farm->Reach(Milestone);
		}
	}

	void Count(UWorld* World, FName Counter, int32 Amount)
	{
		if (UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr)
		{
			Farm->Count(Counter, Amount);
		}
	}

	void FindAimables(UWorld* World, const FVector& Near, double Radius, TArray<AActor*>& Out)
	{
		Out.Reset();
		if (!World)
		{
			return;
		}
		TArray<TPair<double, AActor*>> Found;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Actor = *It;
			const IDNIAimable* Aimable = Cast<IDNIAimable>(Actor);
			if (!Aimable || !Aimable->CanAim() || Actor->Tags.Contains(TEXT("DNIGhost")))
			{
				continue;
			}
			const double Dist = FVector::Dist2D(Aimable->GetHeadLocation(Aimable->GetAimHead()), Near);
			if (Dist <= Radius)
			{
				Found.Emplace(Dist, Actor);
			}
		}
		Found.Sort([](const TPair<double, AActor*>& A, const TPair<double, AActor*>& B) { return A.Key < B.Key; });
		for (const TPair<double, AActor*>& Pair : Found)
		{
			Out.Add(Pair.Value);
		}
	}

	bool GetOpticBeam(const AActor* Optic, FVector& OutHead, FVector& OutBeam)
	{
		const IDNIAimable* Aimable = Cast<IDNIAimable>(Optic);
		if (!Aimable || !Aimable->CanAim())
		{
			return false;
		}
		const int32 Head = Aimable->GetAimHead();
		OutHead = Aimable->GetHeadLocation(Head);
		OutBeam = Aimable->GetBeamDirection(Head).GetSafeNormal();
		return !OutBeam.IsZero();
	}

	void AimOptic(AActor* Optic, const FVector& Direction)
	{
		if (IDNIAimable* Aimable = Cast<IDNIAimable>(Optic))
		{
			Aimable->AimBeam(Aimable->GetAimHead(), Direction);
		}
	}

	bool IsPlayerAiming(const AActor* Optic)
	{
		const UWorld* World = Optic ? Optic->GetWorld() : nullptr;
		const UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
		return Optics && Optics->GetAimedEmitter() == Optic;
	}

	float OpticLight(const AActor* Optic)
	{
		float Power = 0.f;
		if (const ADNIOpticStand* Stand = Cast<ADNIOpticStand>(Optic))
		{
			Stand->GetIncomingDirection(&Power);
		}
		return Power;
	}

	void FindBedsNear(UWorld* World, const FVector& Near, double Radius, TArray<AActor*>& Out)
	{
		Out.Reset();
		if (!World)
		{
			return;
		}
		for (TActorIterator<ADNICropBed> It(World); It; ++It)
		{
			if (!It->Tags.Contains(TEXT("DNIGhost")) && FVector::Dist2D(It->GetActorLocation(), Near) <= Radius)
			{
				Out.Add(*It);
			}
		}
	}

	FVector BedAimPoint(const AActor* Bed)
	{
		return Bed ? Bed->GetActorLocation() + FVector(0.0, 0.0, ADNICropBed::SoilTop) : FVector::ZeroVector;
	}

	int32 RegisterCellLight(UObject* Owner, const FIntPoint& FirstCell, const FIntPoint& Size, int32 Level, float PowerPerCell)
	{
		UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
		return Optics ? CellLightImpl(Optics, Owner, FirstCell, Size, Level, PowerPerCell) : INDEX_NONE;
	}

	void UpdateCellLight(UObject* Owner, int32 Handle, float PowerPerCell)
	{
		UWorld* World = Owner ? Owner->GetWorld() : nullptr;
		UDNIOpticsSubsystem* Optics = World ? World->GetSubsystem<UDNIOpticsSubsystem>() : nullptr;
		if (Optics && Handle != INDEX_NONE)
		{
			UpdateCellLightImpl(Optics, Handle, PowerPerCell);
		}
	}

	bool Fertilise(AActor* Bed)
	{
		ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop && !Crop->IsFertilised() && FertiliseImpl(Crop);
	}

	bool IsFertilised(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		return Crop && Crop->IsFertilised();
	}

	float GetGrowth(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		const ADNICropPlant* Plant = Crop ? Crop->GetPlant() : nullptr;
		return Plant && Plant->IsPlanted() ? Plant->GetGrowth() : -1.f;
	}

	float GetLightPercent(const AActor* Bed)
	{
		const ADNICropBed* Crop = Cast<ADNICropBed>(Bed);
		const ADNICropPlant* Plant = Crop ? Crop->GetPlant() : nullptr;
		return Plant && Plant->IsPlanted() ? Plant->GetLightPercent() : -1.f;
	}

	float SecondsToRipen(FName CropId, float Light)
	{
		const FDNICropDef* Def = DNICrops::Find(CropId);
		const float Rate = Def ? Def->RateForLight(Light) : 0.f;
		return Rate > 0.f ? Def->SecondsToRipen / Rate : -1.f;
	}
}
