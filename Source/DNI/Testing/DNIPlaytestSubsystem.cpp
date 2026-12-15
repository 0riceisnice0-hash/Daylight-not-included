#include "Testing/DNIPlaytestSubsystem.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Testing/DNIPlaytestRunner.h"
#include "Testing/DNIShotRunner.h"

bool UDNIPlaytestSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return !GIsEditor && Super::ShouldCreateSubsystem(Outer) && (FParse::Param(FCommandLine::Get(), TEXT("DNIPlaytest")) || FCString::Stristr(FCommandLine::Get(), TEXT("-DNIShots=")));
#endif
}

void UDNIPlaytestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	FString Shots;
	if (FParse::Value(FCommandLine::Get(), TEXT("-DNIShots="), Shots))
	{
		ShotRunner = MakeShared<FDNIShotRunner>(*GetGameInstance(), Shots);
		return;
	}
	Runner = MakeShared<FDNIPlaytestRunner>(*GetGameInstance());
#endif
}

void UDNIPlaytestSubsystem::Deinitialize()
{
#if !UE_BUILD_SHIPPING
	if (Runner)
	{
		Runner->OnGameClosing();
	}
#endif
	Runner.Reset();
	ShotRunner.Reset();
	Super::Deinitialize();
}
