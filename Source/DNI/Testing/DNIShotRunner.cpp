#include "Testing/DNIShotRunner.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Core/DNITypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// -DNIShotsOut=<folder> lets several picture runs go at once (tools/shots.sh gives each its own folder). Default Saved/Shots.
static FString DNIShotsDir()
{
	FString Dir;
	if (!FParse::Value(FCommandLine::Get(), TEXT("DNIShotsOut="), Dir) || Dir.IsEmpty())
	{
		Dir = FPaths::ProjectSavedDir() / TEXT("Shots");
	}
	return FPaths::ConvertRelativePathToFull(Dir);
}

FDNIShotRunner::FDNIShotRunner(UGameInstance& InGame, const FString& File)
	: Game(&InGame)
{
	if (!FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		UE_LOG(LogDNI, Error, TEXT("[Shots] cannot read %s"), *File);
	}
	Lines.RemoveAll([](const FString& Line) { return Line.TrimStart().IsEmpty() || Line.TrimStart().StartsWith(TEXT("#")); });
	OutDir = DNIShotsDir();
	IFileManager::Get().MakeDirectory(*OutDir, true);
	if (FParse::Value(FCommandLine::Get(), TEXT("DNIShotServer="), ServerDir) && !ServerDir.IsEmpty())
	{
		ServerDir = FPaths::ConvertRelativePathToFull(ServerDir);
		IFileManager::Get().MakeDirectory(*(ServerDir / TEXT("inbox")), true);
		IFileManager::Get().MakeDirectory(*(ServerDir / TEXT("out")), true);
	}
	WaitUntil = FPlatformTime::Seconds() + 600.0;
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDNIShotRunner::Tick));
}

FDNIShotRunner::~FDNIShotRunner()
{
	FTSTicker::RemoveTicker(TickHandle);
}

bool FDNIShotRunner::Tick(float)
{
	const double Now = FPlatformTime::Seconds();
	UWorld* World = Game.IsValid() ? Game->GetWorld() : nullptr;
	APlayerController* Player = World ? Game->GetFirstLocalPlayerController(World) : nullptr;
	if (!World || !World->HasBegunPlay() || !Player)
	{
		if (Now > WaitUntil)
		{
			FPlatformMisc::RequestExit(true, TEXT("DNIShots"));
		}
		return true;
	}
	// The user may be at this PC: their hands are not part of the picture.
	if (UGameViewportClient* Viewport = World->GetGameViewport())
	{
		Viewport->SetIgnoreInput(true);
	}
	if (StartWait > 0.0)
	{
		WaitUntil = Now + StartWait;   // textures, Lumen and shaders settle
		StartWait = 0.0;
	}
	if (Now < WaitUntil || FScreenshotRequest::IsScreenshotRequested())
	{
		return true;
	}
	if (!PendingShot.IsEmpty())
	{
		const FString File = OutDir / PendingShot + TEXT(".png");
		FScreenshotRequest::RequestScreenshot(File, bPendingUI, false);
		UE_LOG(LogDNI, Display, TEXT("[Shots] %s"), *File);
		PendingShot.Reset();
		WaitUntil = Now + 0.5;
		return true;
	}
	if (!Lines.IsValidIndex(Next))
	{
		if (!ServerDir.IsEmpty())
		{
			if (Request.IsEmpty() && !IFileManager::Get().FileExists(*(ServerDir / TEXT("ready"))))
			{
				FFileHelper::SaveStringToFile(TEXT("ready"), *(ServerDir / TEXT("ready")));   // warmed up: snap.sh may prefer it
			}
			if (!Request.IsEmpty())
			{
				FFileHelper::SaveStringToFile(TEXT("done"), *(OutDir / TEXT("DONE")));
				UE_LOG(LogDNI, Display, TEXT("[Shots] server: %s done"), *Request);
				IFileManager::Get().Delete(*(ServerDir / TEXT("busy")), false, true, true);
				Request.Reset();
			}
			if (Now < NextPoll || !NextRequest(Now))
			{
				return true;
			}
			if (!Lines.IsValidIndex(Next))
			{
				return true;
			}
		}
		else
		{
			UE_LOG(LogDNI, Display, TEXT("[Shots] done"));
			FPlatformMisc::RequestExit(false, TEXT("DNIShots"));
			return false;
		}
	}
	const FString& Line = Lines[Next++];
	TArray<FString> Words;
	Line.ParseIntoArrayWS(Words);
	const auto Number = [&Words](int32 Index) { return Words.IsValidIndex(Index) ? FCString::Atod(*Words[Index]) : 0.0; };

	if (Words[0] == TEXT("quit"))
	{
		if (!Request.IsEmpty())
		{
			FFileHelper::SaveStringToFile(TEXT("done"), *(OutDir / TEXT("DONE")));
		}
		UE_LOG(LogDNI, Display, TEXT("[Shots] quit"));
		FPlatformMisc::RequestExit(false, TEXT("DNIShots"));
		return false;
	}
	else if (Words[0] == TEXT("player"))
	{
		// Back to the player's own eyes (after "view"), without a picture.
		if (Camera.IsValid() && Player->GetViewTarget() == Camera.Get())
		{
			Player->SetViewTarget(Player->GetPawn());
		}
	}
	else if (Words[0] == TEXT("view") && Words.Num() >= 8)
	{
		const FVector Eye(Number(2), Number(3), Number(4));
		const FVector At(Number(5), Number(6), Number(7));
		if (!Camera.IsValid())
		{
			Camera = World->SpawnActor<ACameraActor>();
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera->GetCameraComponent()->SetFieldOfView(85.f);
		}
		Camera->SetActorLocationAndRotation(Eye, (At - Eye).Rotation());
		if (Player->GetViewTarget() != Camera.Get())
		{
			OldTarget = Player->GetViewTarget();
			Player->SetViewTarget(Camera.Get());
		}
		PendingShot = Words[1];
		bPendingUI = false;
		WaitUntil = Now + 4.0;
	}
	else if (Words[0] == TEXT("frame") && Words.Num() >= 2 && Camera.IsValid() && Player->GetViewTarget() == Camera.Get())
	{
		// CRAFT (V5): a clip frame from the camera the last "view" placed, with no settle wait ("view" waits 4 s for every picture,
		// so a 72-frame clip held a picture game for 6 minutes). Use: view <first> ..., then frame <name> / wait 0.2 / frame ...
		PendingShot = Words[1];
		bPendingUI = false;
		WaitUntil = Now;
	}
	else if (Words[0] == TEXT("shot") && Words.Num() >= 2)
	{
		if (Camera.IsValid() && Player->GetViewTarget() == Camera.Get())
		{
			Player->SetViewTarget(Player->GetPawn());
		}
		PendingShot = Words[1];
		bPendingUI = true;
		WaitUntil = Now + 2.0;
	}
	else if (Words[0] == TEXT("stand") && Words.Num() >= 7 && Player->GetPawn())
	{
		// Pictures only. The playtest never moves the player like this.
		const FVector Feet(Number(1), Number(2), Number(3));
		const FVector At(Number(4), Number(5), Number(6));
		const double Half = Player->GetPawn()->GetSimpleCollisionHalfHeight();
		Player->GetPawn()->TeleportTo(Feet + FVector(0.0, 0.0, Half + 5.0), FRotator::ZeroRotator, false, true);
		Player->SetControlRotation((At - Feet - FVector(0.0, 0.0, 158.0)).Rotation());
		WaitUntil = Now + 1.0;
	}
	else if (Words[0] == TEXT("press") || Words[0] == TEXT("release"))
	{
		const bool bDown = Words[0] == TEXT("press");
		Player->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), FKey(*Words[1]), bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		WaitUntil = Now + 0.3;
	}
	else if (Words[0] == TEXT("wait"))
	{
		WaitUntil = Now + Number(1);
	}
	else if (Words[0] == TEXT("exec"))
	{
		const FString Command = Line.TrimStart().RightChop(5);
		Player->ConsoleCommand(Command, true);
		WaitUntil = Now + 0.5;
	}
	else
	{
		UE_LOG(LogDNI, Error, TEXT("[Shots] do not understand: %s"), *Line);
	}
	return true;
}

bool FDNIShotRunner::NextRequest(double Now)
{
	NextPoll = Now + 0.25;
	TArray<FString> Found;
	IFileManager::Get().FindFiles(Found, *(ServerDir / TEXT("inbox") / TEXT("*.txt")), true, false);
	if (Found.Num() == 0)
	{
		return false;
	}
	Found.Sort();
	const FString File = ServerDir / TEXT("inbox") / Found[0];
	TArray<FString> NewLines;
	if (!FFileHelper::LoadFileToStringArray(NewLines, *File))
	{
		return false;   // still being written
	}
	IFileManager::Get().Delete(*File, false, true, true);
	NewLines.RemoveAll([](const FString& Line) { return Line.TrimStart().IsEmpty() || Line.TrimStart().StartsWith(TEXT("#")); });
	Request = FPaths::GetBaseFilename(File);
	OutDir = ServerDir / TEXT("out") / Request;
	IFileManager::Get().DeleteDirectory(*OutDir, false, true);
	IFileManager::Get().MakeDirectory(*OutDir, true);
	Lines = MoveTemp(NewLines);
	Next = 0;
	WaitUntil = Now;
	FFileHelper::SaveStringToFile(Request, *(ServerDir / TEXT("busy")));   // tools/snap.sh sends new work to an idle server
	UE_LOG(LogDNI, Display, TEXT("[Shots] server: %s (%d lines)"), *Request, Lines.Num());
	return true;
}

#endif
