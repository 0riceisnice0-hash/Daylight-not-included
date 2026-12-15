#include "Save/DNISaveFormat.h"

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	constexpr int32 StateVersion = 1;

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
		TArray<uint8> Data;

		friend FArchive& operator<<(FArchive& Ar, FRecord& R)
		{
			return Ar << R.Id << R.Class << R.Transform << R.Data;
		}
	};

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
		Records.Add({ Id, Class, Transform, MoveTemp(Data) });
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

	TArray<FFixed> Fixed;
	CollectFixed(World, Fixed);
	for (const FFixed& Thing : Fixed)
	{
		Add(Thing.Id, Thing.Object->GetClass()->GetPathName(), FTransform::Identity, Pack([&Thing](FArchive& Ar) { Thing.Saveable->SaveState(Ar); }));
	}
	for (AActor* Actor : CollectBuilt(World))
	{
		Add(FString(), Actor->GetClass()->GetPathName(), Actor->GetActorTransform(), Pack([Actor](FArchive& Ar) { AsSaveable(Actor)->SaveState(Ar); }));
	}

	FStateWriter Ar(Out);
	int32 Version = StateVersion;
	Ar << Version << Records;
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
		UE_LOG(LogDNI, Error, TEXT("Save: state version %d, this game reads %d"), Version, StateVersion);
		return false;
	}
	Ar << Records;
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
	TArray<TPair<AActor*, const FRecord*>> Built;
	for (const FRecord& Record : Records)
	{
		if (!Record.Id.IsEmpty())
		{
			continue;
		}
		UClass* Class = LoadObject<UClass>(nullptr, *Record.Class);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Actor = Class && Class->IsChildOf<AActor>() ? World.SpawnActor(Class, &Record.Transform, Spawn) : nullptr;
		if (!Actor || !AsSaveable(Actor))
		{
			UE_LOG(LogDNI, Error, TEXT("Save: could not put back a %s"), *Record.Class);
			continue;
		}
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
			Unpack(Pair.Key->GetName(), Pair.Value->Data, [&Pair](FArchive& A) { AsSaveable(Pair.Key)->SaveState(A); });
		}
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
