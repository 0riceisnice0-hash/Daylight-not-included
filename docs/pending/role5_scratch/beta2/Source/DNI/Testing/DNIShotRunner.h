// -DNIShots=<file>: works through a list of camera positions and console commands, saves a picture of each, quits.
// File format: see tools/shots.txt. Pictures go to Saved/Shots.
#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"

class ACameraActor;
class UGameInstance;

class FDNIShotRunner
{
public:
	FDNIShotRunner(UGameInstance& InGame, const FString& File);
	~FDNIShotRunner();

private:
	bool Tick(float DeltaTime);

	TWeakObjectPtr<UGameInstance> Game;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<AActor> OldTarget;
	TArray<FString> Lines;
	int32 Next = 0;
	double WaitUntil = 0.0;
	double StartWait = 12.0;
	FString PendingShot;
	bool bPendingUI = false;
	FTSTicker::FDelegateHandle TickHandle;
};

#endif
