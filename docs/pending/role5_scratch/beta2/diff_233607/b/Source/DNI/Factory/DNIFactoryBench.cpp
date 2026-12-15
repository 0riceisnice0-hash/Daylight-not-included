// Console command dni.Factory.Bench [belts]: how much game-thread time a big factory costs. Builds lines far below the cave,
// runs them fast-forward and removes them. Run it in a scratch farm: money and milestones are put back, but the story may have reacted. Result: log and Saved/factory_bench.txt.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNICrate.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIFoundation.h"
#include "Factory/DNISolarPanel.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace
{
	void Bench(const TArray<FString>& Args, UWorld* World)
	{
		UDNIFactorySubsystem* Factory = World ? World->GetSubsystem<UDNIFactorySubsystem>() : nullptr;
		UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
		if (!Factory || !Farm)
		{
			return;
		}
		TArray<uint8> Before;
		{
			FMemoryWriter Memory(Before);
			FObjectAndNameAsStringProxyArchive Ar(Memory, false);
			Farm->SaveState(Ar);
		}
		constexpr int32 PerLine = 24;
		const int32 Lines = FMath::Clamp((Args.IsEmpty() ? 1000 : FCString::Atoi(*Args[0])) / PerLine, 1, 400);
		const FVector Corner(100000.0, 100000.0, -5000.0);
		TArray<AActor*> Made;
		TArray<ADNISolarPanel*> Panels;
		const auto Spawn = [&](UClass* Class, double X, double Y, double Yaw)
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;      // never saved
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* Actor = World->SpawnActor<AActor>(Class, FTransform(FRotator(0.0, Yaw, 0.0), Corner + FVector(X, Y, 0.0)), Params);
			Made.Add(Actor);
			return Actor;
		};
		double Clock = FPlatformTime::Seconds();
		int32 Items = 0;
		for (int32 Line = 0; Line < Lines; ++Line)
		{
			const double Y = Line * 200.0;
			for (int32 i = 0; i <= PerLine / 2; ++i)
			{
				Spawn(ADNIFoundation::StaticClass(), i * 200.0 + 100.0, Y + 100.0, 0.0);
			}
			for (int32 i = 0; i < PerLine; ++i)
			{
				ADNIConveyor* Belt = Cast<ADNIConveyor>(Spawn(ADNIConveyor::StaticClass(), i * 100.0 + 50.0, Y + 50.0, 0.0));
				for (int32 k = 0; k < 2; ++k, ++Items)
				{
					Belt->Enter(DNIItems::Tomato, 0, 30.0 + k * 50.0, static_cast<uint16>(Items * 7919), 0.f);
				}
			}
			Spawn(ADNICrate::StaticClass(), PerLine * 100.0 + 50.0, Y + 50.0, 0.0);
			for (int32 i = 0; i < PerLine / 12; ++i)
			{
				Panels.Add(Cast<ADNISolarPanel>(Spawn(ADNISolarPanel::StaticClass(), i * 1200.0 + 650.0, Y + 150.0, 0.0)));
			}
		}
		const double Build = (FPlatformTime::Seconds() - Clock) * 1000.0;

		FDNIReceivedLight Shine;
		Shine.Power = FLinearColor(0.5f, 0.5f, 0.5f);
		const auto Light = [&]()
		{
			for (ADNISolarPanel* Panel : Panels)
			{
				Panel->ReceiveLight(Shine);
				Panel->Tick(1.f / 60.f);
			}
		};
		// Up to speed first; the first step also works out every connection, as after each placement.
		Factory->MarkDirty();
		Clock = FPlatformTime::Seconds();
		Factory->Step(1.f / 60.f);
		const double Connect = (FPlatformTime::Seconds() - Clock) * 1000.0;
		for (int32 i = 0; i < 120; ++i)
		{
			Light();
			Factory->Step(1.f / 60.f);
		}
		// Factory only, then everything a frame does, drawing lists included.
		double Worst = 0.0;
		double Sum = 0.0;
		double All = 0.0;
		constexpr int32 Frames = 240;
		for (int32 i = 0; i < Frames; ++i)
		{
			Clock = FPlatformTime::Seconds();
			Factory->Step(1.f / 60.f);
			const double Took = (FPlatformTime::Seconds() - Clock) * 1000.0;
			Sum += Took;
			Worst = FMath::Max(Worst, Took);
		}
		for (int32 i = 0; i < Frames; ++i)
		{
			Light();
			Clock = FPlatformTime::Seconds();
			Factory->Tick(1.f / 60.f);
			All += (FPlatformTime::Seconds() - Clock) * 1000.0;
		}
		const int32 Riding = Factory->CountOnBelts(DNIItems::Tomato);
		for (AActor* Actor : Made)
		{
			if (ADNIBuildable* Thing = Cast<ADNIBuildable>(Actor))
			{
				Thing->ClearContents();
			}
			Actor->Destroy();
		}
		{
			FMemoryReader Memory(Before);
			FObjectAndNameAsStringProxyArchive Ar(Memory, false);
			Farm->SaveState(Ar);
		}
		const FString Text = FString::Printf(
			TEXT("belts %d, items %d at the start and %d at the end, panels %d: building %.0f ms in all, connections %.2f ms per change, movement %.3f ms a frame (worst %.2f), whole factory tick %.3f ms a frame"),
			Lines * PerLine, Items, Riding, Panels.Num(), Build, Connect, Sum / Frames, Worst, All / Frames);
		UE_LOG(LogDNI, Display, TEXT("FactoryBench: %s"), *Text);
		FFileHelper::SaveStringToFile(Text + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("factory_bench.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
			&IFileManager::Get(), FILEWRITE_Append);
	}

	FAutoConsoleCommandWithWorldAndArgs BenchCommand(TEXT("dni.Factory.Bench"), TEXT("dni.Factory.Bench [belts]: times a big factory, then removes it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Bench), ECVF_Cheat);
}

#endif
