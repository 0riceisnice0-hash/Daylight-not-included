#include "Save/DNISaveFormat.h"

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	constexpr int32 StateVersion = DNISaveFormat::CurrentVersion;

	// The stock memory archives reject or mangle FName; saves need them as text, valid in any later build.
	class FStateWriter : public FMemoryWriter
	{
	public:
		explicit FStateWriter(TArray<uint8>& Bytes) : FMemoryWriter(Bytes, true) {}
		using FMemoryWriter::operator<<;
		virtual FArchive& operator<<(FName& Name) override
		{
			FString Text = Name.ToString();
			return *this << Text;
		}
	};

	class FStateReader : public FMemoryReader
	{
	public:
		explicit FStateReader(const TArray<uint8>& Bytes) : FMemoryReader(Bytes, true) {}
		using FMemoryReader::operator<<;
		virtual FArchive& operator<<(FName& Name) override
		{
			FString Text;
			*this << Text;
			Name = FName(*Text);
			return *this;
		}
	};

	/** One saved thing. Its data is a separate block, so a mistake in one reader cannot spoil the next. */
	struct FRecord
	{
		FString Id;            // empty = respawn
		FString Class;
		FTransform Transform;
		/** Built things only: grid cell (X, Y), level (Z) and rotation in quarter turns. Redundant with Transform, kept so a save can be read and checked without the game. */
		FIntVector Cell = FIntVector::ZeroValue;
		uint8 Quarter = 0;
		TArray<uint8> Data;

		friend FArchive& operator<<(FArchive& Ar, FRecord& R)
		{
			return Ar << R.Id << R.Class << R.Transform << R.Cell << R.Quarter << R.Data;
		}
	};

	/** Counts at the front, so a menu or a test can say what is in a file without reading it all. */
	struct FHeader
	{
		int32 Fixed = 0;
		int32 Built = 0;
		int32 MaxLevel = 0;

		friend FArchive& operator<<(FArchive& Ar, FHeader& H)
		{
			return Ar << H.Fixed << H.Built << H.MaxLevel;
		}
	};

	// References between built actors while SaveState runs (see ActorToRef).
	TMap<const AActor*, int32> GRefIndex;
	TArray<TWeakObjectPtr<AActor>> GRefActor;

	struct FRefScope
	{
		FRefScope() { GRefIndex.Reset(); GRefActor.Reset(); }
		~FRefScope() { GRefIndex.Reset(); GRefActor.Reset(); }
	};

	DNISaveFormat::FOnAfterRead GAfterRead;
	bool GLoading = false;

	/** Time per class, to see what a slow load is made of. */
	struct FClassTime { int32 Count = 0; double Spawn = 0.0; double Load = 0.0; };
	TMap<FString, FClassTime> GLoadTimes;

	FString ShortClass(const FString& Path)
	{
		FString Left, Right;
		return Path.Split(TEXT("."), &Left, &Right, ESearchCase::CaseSensitive, ESearchDir::FromEnd) ? Right : Path;
	}

	TArray<uint8> Pack(TFunctionRef<void(FArchive&)> Save)
	{
		TArray<uint8> Bytes;
		FStateWriter Ar(Bytes);
		Save(Ar);
		return Bytes;
	}

	void Unpack(const FString& What, const TArray<uint8>& Bytes, TFunctionRef<void(FArchive&)> Load)
	{
		FStateReader Ar(Bytes);
		Load(Ar);
		if (Ar.IsError())
		{
			UE_LOG(LogDNI, Error, TEXT("Save: %s read past the end of its %d bytes; its state may be incomplete"), *What, Bytes.Num());
		}
		else if (Ar.Tell() != Bytes.Num())
		{
			UE_LOG(LogDNI, Warning, TEXT("Save: %s read %lld of its %d bytes"), *What, Ar.Tell(), Bytes.Num());
		}
	}

	IDNISaveable* AsSaveable(UObject* Object)
	{
		return Object ? Cast<IDNISaveable>(Object) : nullptr;
	}

	/** Level-placed actors without a name of their own fall back to the one the level gave them: respawning would double them. */
	FString ActorId(AActor& Actor)
	{
		const FName Own = AsSaveable(&Actor) ? AsSaveable(&Actor)->GetSaveId() : NAME_None;
		if (!Own.IsNone())
		{
			return Own.ToString();
		}
		return Actor.IsNetStartupActor() ? TEXT("Level.") + Actor.GetName() : FString();
	}

	struct FFixed
	{
		FString Id;
		IDNISaveable* Saveable = nullptr;
		UObject* Object = nullptr;
	};

	/** Everything that keeps its identity: subsystems, named actors, and components of actors. */
	void CollectFixed(UWorld& World, TArray<FFixed>& Out)
	{
		const auto Add = [&Out](UObject* Object, const FString& Id)
		{
			if (Id.IsEmpty() || Id == TEXT("None"))
			{
				UE_LOG(LogDNI, Error, TEXT("Save: %s needs a fixed GetSaveId; it is not being saved"), *GetNameSafe(Object));
				return;
			}
			if (Out.ContainsByPredicate([&Id](const FFixed& F) { return F.Id == Id; }))
			{
				UE_LOG(LogDNI, Error, TEXT("Save: two things are called '%s'; %s is not being saved"), *Id, *GetNameSafe(Object));
				return;
			}
			Out.Add({ Id, AsSaveable(Object), Object });
		};
		for (UWorldSubsystem* Subsystem : World.GetSubsystemArrayCopy<UWorldSubsystem>())
		{
			if (AsSaveable(Subsystem))
			{
				Add(Subsystem, AsSaveable(Subsystem)->GetSaveId().ToString());
			}
		}
		if (const UGameInstance* Game = World.GetGameInstance())
		{
			for (UGameInstanceSubsystem* Subsystem : Game->GetSubsystemArrayCopy<UGameInstanceSubsystem>())
			{
				if (AsSaveable(Subsystem))
				{
					Add(Subsystem, AsSaveable(Subsystem)->GetSaveId().ToString());
				}
			}
		}
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			AActor* Actor = *It;
			// The engine marks the player's body transient too; only the placement ghosts are to be skipped.
			if (Actor->HasAnyFlags(RF_Transient) && !Actor->IsA<APawn>())
			{
				continue;
			}
			if (AsSaveable(Actor) && !ActorId(*Actor).IsEmpty())
			{
				Add(Actor, ActorId(*Actor));
			}
			for (UActorComponent* Component : Actor->GetComponents())
			{
				if (AsSaveable(Component))
				{
					Add(Component, AsSaveable(Component)->GetSaveId().ToString());
				}
			}
		}
	}

	TArray<AActor*> CollectBuilt(UWorld& World)
	{
		TArray<AActor*> Out;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			// Transient = the placement ghost: a picture of a building, not one.
			if (AsSaveable(*It) && !It->HasAnyFlags(RF_Transient) && ActorId(**It).IsEmpty())
			{
				Out.Add(*It);
			}
		}
		return Out;
	}

	/** Same world, same order, so two saves of one farm are byte for byte alike (the round trip test relies on it). */
	void SortBuilt(TArray<AActor*>& Built)
	{
		const auto Key = [](const AActor* A)
		{
			const DNISaveFormat::FGridPlace Place = DNISaveFormat::GridPlaceOf(A->GetActorTransform());
			return MakeTuple(Place.Cell.Z, Place.Cell.Y, Place.Cell.X, A->GetClass()->GetPathName(), Place.Quarter,
				static_cast<int32>(FMath::RoundToInt(A->GetActorLocation().Z)));
		};
		Built.StableSort([&Key](const AActor& A, const AActor& B) { return Key(&A) < Key(&B); });
	}

	const FString FarmId(TEXT("DNI.FarmState"));
	const FString InventoryId(TEXT("DNI.Inventory"));
	const FString PlayerId(TEXT("DNI.PlayerPlace"));
}

bool DNISaveFormat::IsComplete(const TArray<uint8>& In)
{
	FStateReader Ar(In);
	int32 Version = 0;
	TArray<FRecord> Records;
	Ar << Version;
	if (Version != StateVersion)
	{
		return true;      // not ours to judge; ReadWorld says what is wrong with it
	}
	if (Version >= 3)
	{
		FHeader Header;
		Ar << Header;
	}
	Ar << Records;
	const auto Holds = [&Records](const FString& Id) { return Records.ContainsByPredicate([&Id](const FRecord& R) { return R.Id == Id; }); };
	return !Ar.IsError() && Holds(FarmId) && Holds(InventoryId) && Holds(PlayerId);
}

bool DNISaveFormat::WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out)
{
	Out.Reset();
	if (!World.GetSubsystem<UDNIFarmState>() || !IsValid(Pawn) || !Pawn->FindComponentByClass<UDNIInventoryComponent>())
	{
		return false;
	}
	TArray<FRecord> Records;
	const auto Add = [&Records](const FString& Id, const FString& Class, const FTransform& Transform, TArray<uint8> Data)
	{
		FRecord& R = Records.AddDefaulted_GetRef();
		R.Id = Id;
		R.Class = Class;
		R.Transform = Transform;
		R.Data = MoveTemp(Data);
	};

	if (UDNIFarmState* Farm = World.GetSubsystem<UDNIFarmState>())
	{
		Add(FarmId, FString(), FTransform::Identity, Pack([Farm](FArchive& Ar) { Farm->SaveState(Ar); }));
	}
	if (Pawn)
	{
		if (UDNIInventoryComponent* Inventory = Pawn->FindComponentByClass<UDNIInventoryComponent>())
		{
			Add(InventoryId, FString(), FTransform::Identity, Pack([Inventory](FArchive& Ar) { Inventory->SaveState(Ar); }));
		}
		Add(PlayerId, FString(), FTransform(Pawn->GetController() ? Pawn->GetControlRotation() : Pawn->GetActorRotation(), Pawn->GetActorLocation()), {});
	}

	// Built things are numbered first, so any of them may point at any other (a cable at its pylons) while saving.
	FRefScope Refs;
	TArray<AActor*> Built = CollectBuilt(World);
	SortBuilt(Built);
	for (int32 i = 0; i < Built.Num(); ++i)
	{
		GRefIndex.Add(Built[i], i);
		GRefActor.Add(Built[i]);
	}

	FHeader Header;
	TArray<FFixed> Fixed;
	CollectFixed(World, Fixed);
	for (const FFixed& Thing : Fixed)
	{
		Add(Thing.Id, Thing.Object->GetClass()->GetPathName(), FTransform::Identity, Pack([&Thing](FArchive& Ar) { Thing.Saveable->SaveState(Ar); }));
		++Header.Fixed;
	}
	for (AActor* Actor : Built)
	{
		const DNISaveFormat::FGridPlace Place = DNISaveFormat::GridPlaceOf(Actor->GetActorTransform());
		FRecord& R = Records.AddDefaulted_GetRef();
		R.Class = Actor->GetClass()->GetPathName();
		R.Transform = Actor->GetActorTransform();
		R.Cell = Place.Cell;
		R.Quarter = static_cast<uint8>(Place.Quarter);
		R.Data = Pack([Actor](FArchive& Ar) { AsSaveable(Actor)->SaveState(Ar); });
		++Header.Built;
		Header.MaxLevel = FMath::Max(Header.MaxLevel, Place.Cell.Z);
	}

	FStateWriter Ar(Out);
	int32 Version = StateVersion;
	Ar << Version << Header << Records;
	return true;
}

bool DNISaveFormat::ReadWorld(UWorld& World, APawn* Pawn, const TArray<uint8>& In)
{
	FStateReader Ar(In);
	int32 Version = 0;
	TArray<FRecord> Records;
	Ar << Version;
	if (Version != StateVersion)
	{
		UE_LOG(LogDNI, Error, TEXT("Save: state version %d, this game reads %d (%s)"), Version, StateVersion,
			DNISaveFormat::IsOldFarm(Version) ? TEXT("a Beta 1 farm: start a new one") : TEXT("written by a newer game"));
		return false;
	}
	FHeader Header;
	Ar << Header << Records;
	if (Ar.IsError())
	{
		UE_LOG(LogDNI, Error, TEXT("Save: the list of saved things is cut short"));
		return false;
	}

	// The farm and inventory first: other things may ask what has been unlocked while they load.
	for (const FRecord& Record : Records)
	{
		UDNIFarmState* Farm = World.GetSubsystem<UDNIFarmState>();
		if (Record.Id == FarmId && Farm)
		{
			Unpack(TEXT("the farm state"), Record.Data, [Farm](FArchive& A) { Farm->SaveState(A); });
		}
		UDNIInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
		if (Record.Id == InventoryId && Inventory)
		{
			Unpack(TEXT("the inventory"), Record.Data, [Inventory](FArchive& A) { Inventory->SaveState(A); });
		}
	}

	for (AActor* Actor : CollectBuilt(World))
	{
		Actor->Destroy();
	}

	// Every actor exists before any of them loads, so they may look each other up.
	FRefScope Refs;
	struct FLoadingFlag { FLoadingFlag() { GLoading = true; GLoadTimes.Reset(); } ~FLoadingFlag() { GLoading = false; } } LoadingFlag;
	const double ReadStarted = FPlatformTime::Seconds();
	TArray<TPair<AActor*, const FRecord*>> Built;
	for (const FRecord& Record : Records)
	{
		if (!Record.Id.IsEmpty())
		{
			continue;
		}
		// Numbered like the writer did, whether or not this one can be put back, so the others' references still line up.
		const int32 Number = GRefActor.Add(nullptr);
		UClass* Class = LoadObject<UClass>(nullptr, *Record.Class);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const double SpawnStarted = FPlatformTime::Seconds();
		AActor* Actor = Class && Class->IsChildOf<AActor>() ? World.SpawnActor(Class, &Record.Transform, Spawn) : nullptr;
		FClassTime& Time = GLoadTimes.FindOrAdd(ShortClass(Record.Class));
		Time.Count++;
		Time.Spawn += FPlatformTime::Seconds() - SpawnStarted;
		if (!Actor || !AsSaveable(Actor))
		{
			UE_LOG(LogDNI, Error, TEXT("Save: could not put back a %s"), *Record.Class);
			continue;
		}
		GRefActor[Number] = Actor;
		GRefIndex.Add(Actor, Number);
		Built.Emplace(Actor, &Record);
	}

	// After spawning: a named thing may have been made by one of the actors above.
	TArray<FFixed> Fixed;
	CollectFixed(World, Fixed);
	for (const FRecord& Record : Records)
	{
		if (Record.Id.IsEmpty() || Record.Id == FarmId || Record.Id == InventoryId || Record.Id == PlayerId)
		{
			continue;
		}
		const FFixed* Thing = Fixed.FindByPredicate([&Record](const FFixed& F) { return F.Id == Record.Id; });
		if (!Thing)
		{
			UE_LOG(LogDNI, Warning, TEXT("Save: nothing is called '%s' any more; its state is dropped"), *Record.Id);
			continue;
		}
		Unpack(Record.Id, Record.Data, [Thing](FArchive& A) { Thing->Saveable->SaveState(A); });
	}
	for (const TPair<AActor*, const FRecord*>& Pair : Built)
	{
		if (IsValid(Pair.Key))
		{
			const double LoadStarted = FPlatformTime::Seconds();
			struct FStop { FClassTime& T; double S; ~FStop() { T.Load += FPlatformTime::Seconds() - S; } } Stop{ GLoadTimes.FindOrAdd(ShortClass(Pair.Value->Class)), LoadStarted };
			Unpack(Pair.Key->GetName(), Pair.Value->Data, [&Pair](FArchive& A) { AsSaveable(Pair.Key)->SaveState(A); });
		}
	}

	const double AfterStarted = FPlatformTime::Seconds();
	GLoading = false;
	GAfterRead.Broadcast(World);
	{
		FString Lines;
		for (const TPair<FString, FClassTime>& P : GLoadTimes)
		{
			Lines += FString::Printf(TEXT("\n  %s x%d: spawn %.0f ms, state %.0f ms"), *P.Key, P.Value.Count, P.Value.Spawn * 1000.0, P.Value.Load * 1000.0);
		}
		UE_LOG(LogDNI, Display, TEXT("Save: load took %.0f ms to spawn and load, %.0f ms in OnAfterRead.%s"),
			(AfterStarted - ReadStarted) * 1000.0, (FPlatformTime::Seconds() - AfterStarted) * 1000.0, *Lines);
	}

	for (const FRecord& Record : Records)
	{
		if (!Pawn)
		{
			break;
		}
		if (Record.Id == PlayerId)
		{
			// Nudged free if something is in the way now; if there is no room at all the normal start is kept.
			FVector Where = Record.Transform.GetLocation();
			const FRotator View = Record.Transform.Rotator();
			if (!World.FindTeleportSpot(Pawn, Where, FRotator(0.0, View.Yaw, 0.0))
				|| !Pawn->TeleportTo(Where, FRotator(0.0, View.Yaw, 0.0)))
			{
				UE_LOG(LogDNI, Warning, TEXT("Save: no room at %s; the player starts at the entrance"), *Where.ToCompactString());
			}
			else if (AController* Controller = Pawn->GetController())
			{
				Controller->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0.0));
			}
		}
	}
	return true;
}


// ---------------------------------------------------------------- helpers

int32 DNISaveFormat::PeekVersion(const TArray<uint8>& In)
{
	if (In.Num() < static_cast<int32>(sizeof(int32)))
	{
		return 0;
	}
	FStateReader Ar(In);
	int32 Version = 0;
	Ar << Version;
	return Ar.IsError() ? 0 : Version;
}

int32 DNISaveFormat::ActorToRef(const AActor* Actor)
{
	const int32* Found = Actor ? GRefIndex.Find(Actor) : nullptr;
	return Found ? *Found : -1;
}

AActor* DNISaveFormat::RefToActor(int32 Ref)
{
	return GRefActor.IsValidIndex(Ref) ? GRefActor[Ref].Get() : nullptr;
}

DNISaveFormat::FGridPlace DNISaveFormat::GridPlaceOf(const FTransform& Transform)
{
	FGridPlace Place;
	const FVector At = Transform.GetLocation();
	Place.Cell = FIntVector(FMath::FloorToInt32(At.X / 100.0), FMath::FloorToInt32(At.Y / 100.0), FMath::FloorToInt32((At.Z + 1.0) / 100.0));
	const double Yaw = FRotator::NormalizeAxis(Transform.Rotator().Yaw);
	const double Quarters = Yaw / 90.0;
	Place.bSquare = FMath::Abs(Quarters - FMath::RoundToDouble(Quarters)) < 0.02 && FMath::Abs(Transform.Rotator().Pitch) < 1.0 && FMath::Abs(Transform.Rotator().Roll) < 1.0;
	Place.Quarter = ((FMath::RoundToInt32(Quarters) % 4) + 4) % 4;
	return Place;
}

bool DNISaveFormat::IsLoading()
{
	return GLoading;
}

DNISaveFormat::FOnAfterRead& DNISaveFormat::OnAfterRead()
{
	return GAfterRead;
}

namespace
{
	bool Parse(const TArray<uint8>& In, int32& Version, FHeader& Header, TArray<FRecord>& Records)
	{
		FStateReader Ar(In);
		Ar << Version;
		if (Version != StateVersion)
		{
			return false;
		}
		Ar << Header << Records;
		return !Ar.IsError();
	}

	FString ClassShort(const FString& Path)
	{
		FString Left, Right;
		return Path.Split(TEXT("."), &Left, &Right, ESearchCase::CaseSensitive, ESearchDir::FromEnd) ? Right : Path;
	}
}

bool DNISaveFormat::RoundTrip(UWorld& World, APawn* Pawn, FString& Report)
{
	TArray<uint8> A, B;
	const double T0 = FPlatformTime::Seconds();
	if (!WriteWorld(World, Pawn, A))
	{
		Report = TEXT("round trip: nothing to save (no player or bag)");
		return false;
	}
	const double T1 = FPlatformTime::Seconds();
	if (!ReadWorld(World, Pawn, A))
	{
		Report = TEXT("round trip: the first save could not be read back");
		return false;
	}
	const double T2 = FPlatformTime::Seconds();
	if (!WriteWorld(World, Pawn, B))
	{
		Report = TEXT("round trip: nothing to save after loading");
		return false;
	}
	int32 VA = 0, VB = 0;
	FHeader HA, HB;
	TArray<FRecord> RA, RB;
	if (!Parse(A, VA, HA, RA) || !Parse(B, VB, HB, RB))
	{
		Report = TEXT("round trip: a save could not be parsed");
		return false;
	}
	int32 Diffs = 0;
	TMap<FString, int32> PerClass;
	TMap<FString, int32> Count;
	TArray<FString> Examples;
	const auto Note = [&](const FRecord& R, const FString& What)
	{
		++Diffs;
		PerClass.FindOrAdd(ClassShort(R.Class))++;
		if (Examples.Num() < 12)
		{
			Examples.Add(FString::Printf(TEXT("  %s %s at cell %d,%d level %d: %s"), *ClassShort(R.Class), R.Id.IsEmpty() ? TEXT("(built)") : *R.Id, R.Cell.X, R.Cell.Y, R.Cell.Z, *What));
		}
	};
	if (RA.Num() != RB.Num())
	{
		Diffs += FMath::Abs(RA.Num() - RB.Num());
		Examples.Add(FString::Printf(TEXT("  record count %d before, %d after"), RA.Num(), RB.Num()));
	}
	for (int32 i = 0; i < FMath::Min(RA.Num(), RB.Num()); ++i)
	{
		const FRecord& X = RA[i];
		const FRecord& Y = RB[i];
		Count.FindOrAdd(ClassShort(X.Class))++;
		if (X.Id != Y.Id || X.Class != Y.Class)
		{
			Note(X, FString::Printf(TEXT("is now %s %s"), *Y.Class, *Y.Id));
		}
		else if (X.Id == PlayerId)
		{
			if (!X.Transform.GetLocation().Equals(Y.Transform.GetLocation(), 5.0))
			{
				Note(X, TEXT("the player moved more than 5 cm"));
			}
		}
		else if (X.Cell != Y.Cell || X.Quarter != Y.Quarter || !X.Transform.GetLocation().Equals(Y.Transform.GetLocation(), 0.01) || !X.Transform.GetRotation().Equals(Y.Transform.GetRotation(), 1e-4))
		{
			Note(X, TEXT("moved or turned"));
		}
		else if (X.Data != Y.Data)
		{
			int32 At = 0;
			while (At < X.Data.Num() && At < Y.Data.Num() && X.Data[At] == Y.Data[At]) { ++At; }
			Note(X, FString::Printf(TEXT("state differs from byte %d (%d vs %d bytes long)"), At, X.Data.Num(), Y.Data.Num()));
		}
	}
	const double T3 = FPlatformTime::Seconds();
	int32 OffGrid = 0;
	for (const FRecord& R : RA)
	{
		OffGrid += (R.Id.IsEmpty() && !GridPlaceOf(R.Transform).bSquare) ? 1 : 0;
	}
	FString Lines;
	for (const TPair<FString, int32>& Pair : Count)
	{
		Lines += FString::Printf(TEXT("%s x%d%s  "), *Pair.Key, Pair.Value, PerClass.Contains(Pair.Key) ? *FString::Printf(TEXT(" (%d differ)"), PerClass[Pair.Key]) : TEXT(""));
	}
	Report = FString::Printf(TEXT("round trip: %d records (%d named, %d built, top level %d), %d bytes. Write %.1f ms, read %.1f ms. %d DIFFERENCES. %d built things not on a quarter turn.\n%s\n%s"),
		RA.Num(), HA.Fixed, HA.Built, HA.MaxLevel, A.Num(), (T1 - T0) * 1000.0, (T2 - T1) * 1000.0, Diffs, OffGrid, *Lines, *FString::Join(Examples, TEXT("\n")));
	return Diffs == 0;
}

void DNISaveFormat::Coverage(UWorld& World, FString& Report)
{
	TMap<FString, int32> Saved, Respawned, Unsaved;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->HasAnyFlags(RF_Transient) && !Actor->IsA<APawn>())
		{
			continue;
		}
		const FString Class = Actor->GetClass()->GetPathName();
		if (AsSaveable(Actor))
		{
			(ActorId(*Actor).IsEmpty() ? Respawned : Saved).FindOrAdd(ClassShort(Class))++;
		}
		else if (Class.StartsWith(TEXT("/Script/DNI.")))
		{
			Unsaved.FindOrAdd(ClassShort(Class))++;
		}
	}
	TArray<FFixed> Fixed;
	CollectFixed(World, Fixed);
	const auto Dump = [](const TMap<FString, int32>& Map)
	{
		FString Out;
		for (const TPair<FString, int32>& P : Map) { Out += FString::Printf(TEXT("%s x%d, "), *P.Key, P.Value); }
		return Out.IsEmpty() ? FString(TEXT("none")) : Out;
	};
	FString Names;
	for (const FFixed& F : Fixed) { Names += F.Id + TEXT(", "); }
	Report = FString::Printf(TEXT("save coverage:\n built and respawned: %s\n named actors: %s\n named things (subsystems, components): %s\n DNI actors NOT saved: %s"),
		*Dump(Respawned), *Dump(Saved), *Names, *Dump(Unsaved));
}
