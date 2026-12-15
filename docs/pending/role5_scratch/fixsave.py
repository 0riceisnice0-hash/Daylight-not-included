import sys
def sub(p, pairs):
    raw=open(p,'rb').read(); crlf=b'\r\n' in raw; s=raw.decode('utf-8').replace('\r\n','\n')
    for a,b in pairs:
        assert s.count(a)==1,(p,a,s.count(a)); s=s.replace(a,b)
    open(p,'wb').write((s.replace('\n','\r\n') if crlf else s).encode('utf-8'))
sub('DNISaveFormat.h',[("	void WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out);\n",
"""	/** False, and nothing usable in Out, when the player or the bag is missing: half a farm must never replace a whole one. */
	bool WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out);
	/** Does it hold the farm, the bag and the player's place? Closing the window wrote files without the last two until Beta 1. */
	bool IsComplete(const TArray<uint8>& In);
""")])
sub('DNISaveFormat.cpp',[
("void DNISaveFormat::WriteWorld(UWorld& World, APawn* Pawn, TArray<uint8>& Out)\n{\n",
"""bool DNISaveFormat::IsComplete(const TArray<uint8>& In)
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
"""),
("		Add(PlayerId, FString(), FTransform(Pawn->GetControlRotation(), Pawn->GetActorLocation()), {});",
 "		Add(PlayerId, FString(), FTransform(Pawn->GetController() ? Pawn->GetControlRotation() : Pawn->GetActorRotation(), Pawn->GetActorLocation()), {});"),
("	Out.Reset();\n	FStateWriter Ar(Out);\n	int32 Version = StateVersion;\n	Ar << Version << Records;\n",
 "	FStateWriter Ar(Out);\n	int32 Version = StateVersion;\n	Ar << Version << Records;\n	return true;\n"),
])
sub('DNISaveSubsystem.h',[
("class APawn;\n","class APawn;\nclass FViewport;\n"),
("	void OnTearDown(UWorld* World);\n","	void OnTearDown(UWorld* World);\n	/** The window is being closed. The player still exists now, and no longer does when the level is torn down. */\n	void OnWindowClosing(FViewport* Viewport);\n"),
("	FDelegateHandle TearDownHandle;\n","	FDelegateHandle TearDownHandle;\n	FDelegateHandle ClosingHandle;\n	/** The body outlives its controller when the window closes. */\n	TWeakObjectPtr<APawn> LastPawn;\n"),
("	/** Best readable copy of a slot: the save,","	/** Best readable copy of a slot, whole ones before any without a bag or player: the save,"),
])
sub('DNISaveSubsystem.cpp',[
('#include "Engine/GameInstance.h"\n','#include "Engine/GameInstance.h"\n#include "Engine/GameViewportClient.h"\n'),
("	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);\n",
 "	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);\n	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())\n	{\n		Viewport->OnCloseRequested().Remove(ClosingHandle);\n	}\n"),
("""	bool bAny = false;
	for (const TCHAR* Suffix : { TEXT(""), TEXT(".new"), TEXT(".old") })
	{
""","""	bool bAny = false;
	for (const bool bWholeOnly : { true, false })
	for (const TCHAR* Suffix : { TEXT(""), TEXT(".new"), TEXT(".old") })
	{
"""),
("""		if (Decode(Path, Content))
		{
			if (*Suffix && OutState)
""","""		if (Decode(Path, Content))
		{
			if (!DNISaveFormat::IsComplete(Content.State))
			{
				if (bWholeOnly)
				{
					continue;
				}
				UE_LOG(LogDNI, Error, TEXT("Save: %s has no bag or player in it, and there is no whole copy"), *Path);
			}
			if (*Suffix && OutState)
"""),
("	bLoadPending = false;\n	bDiscardOnTearDown = false;\n	bStateReady = true;\n",
"""	bLoadPending = false;
	bDiscardOnTearDown = false;
	bStateReady = true;
	LastPawn = &Pawn;
	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient(); Viewport && !ClosingHandle.IsValid())
	{
		ClosingHandle = Viewport->OnCloseRequested().AddUObject(this, &UDNISaveSubsystem::OnWindowClosing);
	}
"""),
("void UDNISaveSubsystem::OnTearDown(UWorld* World)\n{\n	// Actors are still alive here, both when the level changes and when the game closes.\n",
"""void UDNISaveSubsystem::OnWindowClosing(FViewport* Viewport)
{
	if (IsPlaying() && Write(true))
	{
		bDiscardOnTearDown = true;      // this is the last word; nothing may be written once the player is gone
	}
}

void UDNISaveSubsystem::OnTearDown(UWorld* World)
{
	// When the level changes everyone is still here. When the window closes only the body is: see OnWindowClosing.
"""),
("""	DNISaveFormat::WriteWorld(*World, Player ? Player->GetPawn() : nullptr, Content.State);
""","""	if (!DNISaveFormat::WriteWorld(*World, Player && Player->GetPawn() ? Player->GetPawn() : LastPawn.Get(), Content.State))
	{
		UE_LOG(LogDNI, Error, TEXT("Save: the player or the bag is gone; keeping the last save of slot %d"), ActiveSlot);
		OnGameSaved.Broadcast(false, bAutosave);
		return false;
	}
"""),
("		if (Decode(File, Previous))\n","		// Only a whole save may become the spare copy.\n		if (Decode(File, Previous) && DNISaveFormat::IsComplete(Previous.State))\n"),
])
print('ok')
