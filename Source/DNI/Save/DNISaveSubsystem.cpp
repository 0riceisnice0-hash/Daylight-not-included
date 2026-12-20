#include "Save/DNISaveSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameMapsSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Save/DNISaveFormat.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	constexpr uint32 FileMagic = 0x494E4444;   // "DDNI"
	constexpr int32 FileVersion = 2;      // 1 = Beta 1; the farm inside has its own version (DNISaveFormat::CurrentVersion)
	constexpr double AutosaveEvery = 120.0;
	constexpr double AutosaveDelay = 2.0;      // lets the thing that caused it finish first

	struct FFileContent
	{
		FDateTime SavedAt;
		double PlaySeconds = 0.0;
		int32 Money = 0;
		TArray<uint8> State;
	};

	TArray<uint8> Encode(FFileContent& Content)
	{
		TArray<uint8> Body;
		FMemoryWriter BodyAr(Body, true);
		BodyAr << Content.SavedAt << Content.PlaySeconds << Content.Money << Content.State;

		TArray<uint8> File;
		FMemoryWriter Ar(File, true);
		uint32 Magic = FileMagic;
		int32 Version = FileVersion;
		uint32 Check = FCrc::MemCrc32(Body.GetData(), Body.Num());
		Ar << Magic << Version << Check << Body;
		return File;
	}

	bool Decode(const FString& Path, FFileContent& Out)
	{
		TArray<uint8> File;
		if (!FFileHelper::LoadFileToArray(File, *Path, FILEREAD_Silent))
		{
			return false;
		}
		FMemoryReader Ar(File, true);
		uint32 Magic = 0, Check = 0;
		int32 Version = 0;
		Ar << Magic << Version << Check;
		if (Ar.IsError() || Magic != FileMagic || Version < 1 || Version > FileVersion)
		{
			return false;
		}
		TArray<uint8> Body;
		Ar << Body;
		if (Ar.IsError() || Check != FCrc::MemCrc32(Body.GetData(), Body.Num()))
		{
			return false;
		}
		FMemoryReader BodyAr(Body, true);
		BodyAr << Out.SavedAt << Out.PlaySeconds << Out.Money << Out.State;
		return !BodyAr.IsError();
	}

	/** Through to the disk, not just to the operating system's cache. */
	bool WriteThrough(const FString& Path, const TArray<uint8>& Bytes)
	{
		IPlatformFile& Files = FPlatformFileManager::Get().GetPlatformFile();
		const TUniquePtr<IFileHandle> Handle(Files.OpenWrite(*Path));
		return Handle && Handle->Write(Bytes.GetData(), Bytes.Num()) && Handle->Flush(true);
	}
}

UDNISaveSubsystem* UDNISaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UDNISaveSubsystem>() : nullptr;
}

void UDNISaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Automated runs get their own folder: a test must never touch the player's farms.
	const TCHAR* CommandLine = FCommandLine::Get();
	// -DNIMap=/Game/Maps/Name picks the level New game and Continue open (trial caves); otherwise the shipped one.
	FString Map;
	LevelName = FParse::Value(CommandLine, TEXT("DNIMap="), Map) && !Map.IsEmpty() ? Map : UGameMapsSettings::GetGameDefaultMap();
	// VALLEY (FARM, 20 Dec): this branch's farms live in SaveGames/Valley, ALWAYS, whatever map is open. The cave builds (Beta 1/2/3)
	// write SaveGames/Farm<N>.dni in the same Saved folder (a packaged game shares %LOCALAPPDATA%/DaylightNotIncluded/Saved), and a
	// valley build must never overwrite, convert or even back up one of those. Tests go one deeper: SaveGames/Valley/Test.
	Folder = FPaths::ProjectSavedDir() / TEXT("SaveGames") / TEXT("Valley");
	if (FParse::Param(CommandLine, TEXT("DNIPlaytest")) || FParse::Param(CommandLine, TEXT("DNIPerf")) || FParse::Param(CommandLine, TEXT("DNITestSaves")))
	{
		Folder /= TEXT("Test");
	}
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UDNISaveSubsystem::OnTearDown);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDNISaveSubsystem::Tick));
}

void UDNISaveSubsystem::Deinitialize()
{
	FTSTicker::RemoveTicker(TickHandle);
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
	{
		Viewport->OnCloseRequested().Remove(ClosingHandle);
	}
	Super::Deinitialize();
}

// ---------------------------------------------------------------- slots

FString UDNISaveSubsystem::SlotFile(int32 Slot) const
{
	return Folder / FString::Printf(TEXT("Farm%d.dni"), Slot + 1);
}

UDNISaveSubsystem::ERead UDNISaveSubsystem::ReadSlot(int32 Slot, FDNISaveSlotInfo& OutInfo, TArray<uint8>* OutState) const
{
	OutInfo = FDNISaveSlotInfo();
	OutInfo.Slot = Slot;
	if (!IsValidSlot(Slot))
	{
		return ERead::Missing;
	}
	const FString File = SlotFile(Slot);
	bool bAny = false;
	bool bOld = false;
	bool bNewer = false;
	for (const bool bWholeOnly : { true, false })
	for (const TCHAR* Suffix : { TEXT(""), TEXT(".new"), TEXT(".old") })
	{
		const FString Path = File + Suffix;
		if (!IFileManager::Get().FileExists(*Path))
		{
			continue;
		}
		FFileContent Content;
		if (Decode(Path, Content))
		{
			const int32 StateVersion = DNISaveFormat::PeekVersion(Content.State);
			if (DNISaveFormat::IsOldFarm(StateVersion) || DNISaveFormat::IsNewerFarm(StateVersion))
			{
				bOld |= DNISaveFormat::IsOldFarm(StateVersion);
				bNewer |= DNISaveFormat::IsNewerFarm(StateVersion);
				// Said once, when the slot is read for loading; the menu asks about every slot every frame.
				if (OutState && bWholeOnly)
				{
					UE_LOG(LogDNI, Warning, TEXT("Save: %s holds a farm of version %d; this game reads %d"), *Path, StateVersion, DNISaveFormat::CurrentVersion);
				}
				OutInfo.SavedAt = Content.SavedAt;
				OutInfo.PlaySeconds = static_cast<float>(Content.PlaySeconds);
				OutInfo.Money = Content.Money;
				continue;
			}
			if (!DNISaveFormat::IsComplete(Content.State))
			{
				if (bWholeOnly)
				{
					continue;
				}
				UE_LOG(LogDNI, Error, TEXT("Save: %s has no bag or player in it, and there is no whole copy"), *Path);
			}
			if (*Suffix && OutState)
			{
				UE_LOG(LogDNI, Warning, TEXT("Save: slot %d is being read from %s"), Slot, *Path);
			}
			OutInfo.bUsed = true;
			OutInfo.SavedAt = Content.SavedAt;
			OutInfo.PlaySeconds = static_cast<float>(Content.PlaySeconds);
			OutInfo.Money = Content.Money;
			if (OutState)
			{
				*OutState = MoveTemp(Content.State);
			}
			return ERead::Ok;
		}
		// A lone .new is what a crash during the very first save leaves behind: nothing was lost that had been saved.
		bAny |= FCString::Strcmp(Suffix, TEXT(".new")) != 0;
	}
	OutInfo.bUsed = OutInfo.bUnreadable = bAny || bOld || bNewer;
	OutInfo.bOldFarm = bOld;
	if (bOld || bNewer)
	{
		return ERead::Unreadable;
	}
	return bAny ? ERead::Unreadable : ERead::Missing;
}

FDNISaveSlotInfo UDNISaveSubsystem::GetSlotInfo(int32 Slot) const
{
	FDNISaveSlotInfo Info;
	ReadSlot(Slot, Info, nullptr);
	return Info;
}

TArray<FDNISaveSlotInfo> UDNISaveSubsystem::GetSlots() const
{
	TArray<FDNISaveSlotInfo> Out;
	for (int32 Slot = 0; Slot < SlotCount; ++Slot)
	{
		Out.Add(GetSlotInfo(Slot));
	}
	return Out;
}

FText UDNISaveSubsystem::GetOldFarmMessage()
{
	return NSLOCTEXT("DNI", "OldFarm", "This farm was grown in Beta 1, in the old cave. The new Hollow is a different place, so your plants and machines cannot move in. Nothing is lost: the old file stays safe beside this one. Start a new farm whenever you like.");
}

int32 UDNISaveSubsystem::GetLatestSlot() const
{
	int32 Best = INDEX_NONE;
	FDateTime BestTime;
	for (const FDNISaveSlotInfo& Info : GetSlots())
	{
		if (Info.bUsed && !Info.bUnreadable && (Best == INDEX_NONE || Info.SavedAt > BestTime))
		{
			Best = Info.Slot;
			BestTime = Info.SavedAt;
		}
	}
	return Best;
}

int32 UDNISaveSubsystem::GetFreeSlot() const
{
	for (const FDNISaveSlotInfo& Info : GetSlots())
	{
		if (!Info.bUsed)
		{
			return Info.Slot;
		}
	}
	return INDEX_NONE;
}

bool UDNISaveSubsystem::DeleteSlot(int32 Slot)
{
	if (!IsValidSlot(Slot) || Slot == ActiveSlot)
	{
		return false;
	}
	bool bGone = true;
	for (const TCHAR* Suffix : { TEXT(".new"), TEXT(".old"), TEXT("") })
	{
		const FString Path = SlotFile(Slot) + Suffix;
		bGone &= !IFileManager::Get().FileExists(*Path) || IFileManager::Get().Delete(*Path, false, true, true);
	}
	return bGone;
}

// ---------------------------------------------------------------- starting and leaving

bool UDNISaveSubsystem::NewGame(int32 Slot)
{
	if (!IsValidSlot(Slot))
	{
		return false;
	}
	OpenLevelFor(Slot, false);
	return true;
}

bool UDNISaveSubsystem::LoadGame(int32 Slot)
{
	FDNISaveSlotInfo Info;
	TArray<uint8> State;
	if (ReadSlot(Slot, Info, &State) != ERead::Ok)
	{
		UE_LOG(LogDNI, Error, TEXT("Save: slot %d cannot be loaded"), Slot);
		return false;
	}
	OpenLevelFor(Slot, true);
	return true;
}

void UDNISaveSubsystem::ReturnToMenu()
{
	OpenLevelFor(INDEX_NONE, false);
}

void UDNISaveSubsystem::OpenLevelFor(int32 Slot, bool bLoad)
{
	// Saved now, while ActiveSlot still says which farm this is. Loading the same slot again means "go back to the save".
	if (IsPlaying() && Slot != ActiveSlot)
	{
		SaveNow();
	}
	UWorld* World = GetGameInstance()->GetWorld();
	// The menu sits over a level nobody has played in yet, so that one will do.
	const bool bAlreadyClean = ActiveSlot == INDEX_NONE && World && World->HasBegunPlay() && World->GetOutermost()->GetName().EndsWith(FPackageName::GetShortName(LevelName));
	bDiscardOnTearDown = !bAlreadyClean;
	ActiveSlot = Slot;
	bLoadPending = bLoad;
	bStateReady = false;
	PlaySeconds = 0.0;
	SinceSave = 0.0;
	AutosaveIn = -1.0;
	OldWorld = bAlreadyClean ? nullptr : World;
	if (!bAlreadyClean)
	{
		UGameplayStatics::OpenLevel(GetGameInstance(), FName(*LevelName), true, Slot != INDEX_NONE ? TEXT("Play") : TEXT(""));
	}
}

void UDNISaveSubsystem::FinishStarting(UWorld& World, APawn& Pawn)
{
	if (bLoadPending)
	{
		FDNISaveSlotInfo Info;
		TArray<uint8> State;
		if (ReadSlot(ActiveSlot, Info, &State) != ERead::Ok || !DNISaveFormat::ReadWorld(World, &Pawn, State))
		{
			// Back to the menu with the file untouched, rather than an empty farm that would be saved over it.
			UE_LOG(LogDNI, Error, TEXT("Save: slot %d could not be loaded; returning to the menu"), ActiveSlot);
			OpenLevelFor(INDEX_NONE, false);
			return;
		}
		PlaySeconds = Info.PlaySeconds;
	}
	bLoadPending = false;
	bDiscardOnTearDown = false;
	bStateReady = true;
	LastPawn = &Pawn;
	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient(); Viewport && !ClosingHandle.IsValid())
	{
		ClosingHandle = Viewport->OnCloseRequested().AddUObject(this, &UDNISaveSubsystem::OnWindowClosing);
	}
	if (UDNIFarmState* Farm = World.GetSubsystem<UDNIFarmState>())
	{
		Farm->OnMilestone.AddUObject(this, &UDNISaveSubsystem::OnMilestone);
	}
	if (const APlayerController* Player = Cast<APlayerController>(Pawn.GetController()); Player && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.8f, FLinearColor::Black);
	}
	UE_LOG(LogDNI, Display, TEXT("Save: playing slot %d, %.0f s played"), ActiveSlot, PlaySeconds);
	OnGameStarted.Broadcast();
}

bool UDNISaveSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (ActiveSlot == INDEX_NONE || !World || !World->IsGameWorld() || !World->HasBegunPlay())
	{
		return true;
	}
	if (!bStateReady)
	{
		const APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController(World);
		if (World != OldWorld.Get() && Player && Player->GetPawn())
		{
			FinishStarting(*World, *Player->GetPawn());
		}
		return true;
	}
	if (World->IsPaused())
	{
		return true;
	}
	PlaySeconds += DeltaTime;
	SinceSave += DeltaTime;
	if (AutosaveIn >= 0.0)
	{
		AutosaveIn -= DeltaTime;
		if (AutosaveIn < 0.0)
		{
			Write(true);
		}
	}
	else if (SinceSave >= AutosaveEvery)
	{
		Write(true);
	}
	return true;
}

void UDNISaveSubsystem::OnWindowClosing(FViewport* Viewport)
{
	if (IsPlaying() && Write(true))
	{
		bDiscardOnTearDown = true;      // this is the last word; nothing may be written once the player is gone
	}
}

void UDNISaveSubsystem::OnTearDown(UWorld* World)
{
	// When the level changes everyone is still here. When the window closes only the body is: see OnWindowClosing.
	if (World == GetGameInstance()->GetWorld() && IsPlaying() && !bDiscardOnTearDown)
	{
		Write(true);
	}
	bDiscardOnTearDown = false;
}

// ---------------------------------------------------------------- saving

void UDNISaveSubsystem::OnMilestone(FName Milestone)
{
	RequestAutosave(*Milestone.ToString());
}

void UDNISaveSubsystem::RequestAutosave(const TCHAR* Why)
{
	if (IsPlaying() && AutosaveIn < 0.0)
	{
		UE_LOG(LogDNI, Verbose, TEXT("Save: autosave soon (%s)"), Why);
		AutosaveIn = AutosaveDelay;
	}
}

bool UDNISaveSubsystem::SaveNow()
{
	return Write(false);
}

bool UDNISaveSubsystem::Rest()
{
	return Write(false);
}

bool UDNISaveSubsystem::Write(bool bAutosave)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!IsPlaying() || !World)
	{
		return false;
	}
	const double Started = FPlatformTime::Seconds();
	SinceSave = 0.0;
	AutosaveIn = -1.0;

	FFileContent Content;
	Content.SavedAt = FDateTime::Now();
	Content.PlaySeconds = PlaySeconds;
	if (const UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>())
	{
		Content.Money = Farm->GetMoney();
	}
	const APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController(World);
	APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!DNISaveFormat::WriteWorld(*World, Pawn ? Pawn : LastPawn.Get(), Content.State))
	{
		UE_LOG(LogDNI, Error, TEXT("Save: the player or the bag is gone; keeping the last save of slot %d"), ActiveSlot);
		OnGameSaved.Broadcast(false, bAutosave);
		return false;
	}

	// At every moment at least one complete file is on disk: new one written and checked, good one set aside, new one in.
	IFileManager& Files = IFileManager::Get();
	const FString File = SlotFile(ActiveSlot);
	const FString New = File + TEXT(".new");
	const FString Old = File + TEXT(".old");
	Files.MakeDirectory(*Folder, true);
	// A Beta 1 farm is kept as it was, once, before the first save of a new farm takes its place.
	{
		FFileContent Prior;
		const FString Backup = Folder / FString::Printf(TEXT("Farm%d.beta1.dni"), ActiveSlot + 1);
		if (!Files.FileExists(*Backup) && Decode(File, Prior) && DNISaveFormat::IsOldFarm(DNISaveFormat::PeekVersion(Prior.State)))
		{
			Files.Copy(*Backup, *File);
		}
	}
	FFileContent Check;
	bool bWorked = WriteThrough(New, Encode(Content)) && Decode(New, Check);
	if (bWorked)
	{
		FFileContent Previous;
		// Only a whole save may become the spare copy.
		if (Decode(File, Previous) && DNISaveFormat::PeekVersion(Previous.State) == DNISaveFormat::CurrentVersion && DNISaveFormat::IsComplete(Previous.State))
		{
			bWorked = Files.Move(*Old, *File, true, true);
		}
		bWorked = bWorked && Files.Move(*File, *New, true, true);
	}
	if (bWorked)
	{
		UE_LOG(LogDNI, Display, TEXT("Save: slot %d, %d bytes, %.1f ms"), ActiveSlot, Content.State.Num(), (FPlatformTime::Seconds() - Started) * 1000.0);
	}
	else
	{
		UE_LOG(LogDNI, Error, TEXT("Save: could not write %s"), *File);
	}
	OnGameSaved.Broadcast(bWorked, bAutosave);
	return bWorked;
}
