// CRAFT (Beta 3 style gate): a short working belt for pictures and a clip.
// dni.Craft.Gate [cellX cellY]: two flat belts, a ramp up, three raised belts (with their supports), running +X from the cell,
// and a tomato put on the first belt every 2.5 s, 7 times (the top belt has no exit: more would back up). dni.Craft.Gate clear removes it.
#include "CoreMinimal.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNIGrid.h"


namespace DNICraftGate
{
	static const FName Tag(TEXT("DNICraftGate"));
	static FTimerHandle Feeder;
	static TWeakObjectPtr<ADNIBeltPiece> First;
	static int32 Fed = 0;

	static AActor* Place(UWorld* World, UClass* Class, const FIntVector& Anchor)
	{
		const FDNIFootprint Footprint = UDNIBuildSubsystem::FootprintOf(Class);
		const FVector Origin = UDNIGridSubsystem::OriginFor(Footprint, Anchor, 0);
		FText Why;
		const UDNIGridSubsystem* Grid = World->GetSubsystem<UDNIGridSubsystem>();
		if (!Grid || !Grid->Fits(Footprint, Origin, 0, nullptr, Why))
		{
			UE_LOG(LogDNI, Warning, TEXT("dni.Craft.Gate: %s does not fit at (%d, %d, %d): %s"), *Class->GetName(), Anchor.X, Anchor.Y, Anchor.Z, *Why.ToString());
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Made = World->SpawnActor<AActor>(Class, FTransform(FRotator::ZeroRotator, Origin), Params);
		if (Made)
		{
			Made->Tags.Add(Tag);
		}
		return Made;
	}

	static void Clear(UWorld* World)
	{
		World->GetTimerManager().ClearTimer(Feeder);
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->Tags.Contains(Tag))
			{
				It->Destroy();
			}
		}
	}

	static void Build(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		Clear(World);
		if (Args.Num() > 0 && Args[0] == TEXT("clear"))
		{
			return;
		}
		const int32 X = Args.Num() >= 2 ? FCString::Atoi(*Args[0]) : 13;
		const int32 Y = Args.Num() >= 2 ? FCString::Atoi(*Args[1]) : 19;
		First = Cast<ADNIBeltPiece>(Place(World, ADNIConveyor::StaticClass(), FIntVector(X, Y, 0)));
		Place(World, ADNIConveyor::StaticClass(), FIntVector(X + 1, Y, 0));
		Place(World, ADNIBeltRamp::StaticClass(), FIntVector(X + 2, Y, 0));
		for (int32 i = 0; i < 3; ++i)
		{
			Place(World, ADNIConveyor::StaticClass(), FIntVector(X + 4 + i, Y, 1));
		}
		if (UDNIFactorySubsystem* Factory = World->GetSubsystem<UDNIFactorySubsystem>())
		{
			Factory->MarkDirty();
		}
		Fed = 0;
		World->GetTimerManager().SetTimer(Feeder, FTimerDelegate::CreateLambda([]()
		{
			if (First.IsValid() && Fed < 7)
			{
				First->Enter(DNIItems::Tomato, 0, First->LengthFor(0) - 5.0, static_cast<uint16>(FMath::Rand()), 0.f);
				++Fed;
			}
		}), 2.5f, true, 0.5f);
		UE_LOG(LogDNI, Display, TEXT("dni.Craft.Gate: belt line from cell (%d, %d): flat, flat, ramp up, three raised; feeding tomatoes%s"), X, Y,
			First.IsValid() ? TEXT("") : TEXT(" (FIRST BELT MISSING)"));
	}

	static FAutoConsoleCommandWithWorldAndArgs GateCommand(TEXT("dni.Craft.Gate"), TEXT("dni.Craft.Gate [cellX cellY] | clear: style-gate belt line with tomatoes"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Build));
}
