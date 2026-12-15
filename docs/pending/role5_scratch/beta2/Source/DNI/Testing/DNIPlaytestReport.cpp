#include "Testing/DNIPlaytestReport.h"

#if !UE_BUILD_SHIPPING

#include "Core/DNITypes.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	TArray<TSharedPtr<FJsonValue>> ToJson(const TArray<FString>& Strings)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& S : Strings)
		{
			Out.Add(MakeShared<FJsonValueString>(S));
		}
		return Out;
	}
}

FDNIPlaytestReport::FDNIPlaytestReport(const FString& InOutputDir)
	: OutputDir(InOutputDir)
	, StartedUtc(FDateTime::UtcNow().ToIso8601())
	, WallStart(FPlatformTime::Seconds())
	, RunValues(MakeShared<FJsonObject>())
{
}

void FDNIPlaytestReport::Declare(int32 Number, const FString& Name)
{
	check(!Current);   // Current points into Steps.
	FDNIPlaytestStep& Step = Steps.AddDefaulted_GetRef();
	Step.Number = Number;
	Step.Name = Name;
	Step.Checks = MakeShared<FJsonObject>();
	Step.Values = MakeShared<FJsonObject>();
}

void FDNIPlaytestReport::Begin(int32 Number, double GameTime)
{
	Current = Steps.FindByPredicate([Number](const FDNIPlaytestStep& S) { return S.Number == Number; });
	check(Current);
	Current->Status = TEXT("running");
	Current->GameStart = GameTime;
	Current->WallStart = FPlatformTime::Seconds();
	UE_LOG(LogDNI, Display, TEXT("[Playtest] step %d: %s"), Current->Number, *Current->Name);
	Save(false);
}

void FDNIPlaytestReport::End(double GameTime)
{
	if (!Current)
	{
		return;
	}
	if (Current->Checks->Values.Num() == 0 && Current->Failures.Num() == 0)
	{
		Current->Failures.Add(TEXT("step ended without checking anything"));
	}
	Current->GameSeconds = GameTime - Current->GameStart;
	Current->WallSeconds = FPlatformTime::Seconds() - Current->WallStart;
	Current->Status = Current->Failures.Num() == 0 ? TEXT("passed") : TEXT("failed");
	UE_LOG(LogDNI, Display, TEXT("[Playtest] step %d %s in %.1f s"), Current->Number, *Current->Status, Current->GameSeconds);
	Current = nullptr;
	Save(false);
}

bool FDNIPlaytestReport::Check(const FString& Name, bool bOk, const FString& Detail)
{
	if (!Current)
	{
		if (!bOk)
		{
			RunFail(Name + TEXT(": ") + Detail);
		}
		return bOk;
	}
	TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
	Entry->SetBoolField(TEXT("ok"), bOk);
	Entry->SetStringField(TEXT("detail"), Detail);
	Current->Checks->SetObjectField(Name, Entry);
	if (!bOk)
	{
		Fail(Name + TEXT(": ") + Detail);
	}
	return bOk;
}

void FDNIPlaytestReport::Fail(const FString& Reason)
{
	if (!Current)
	{
		RunFail(Reason);
		return;
	}
	UE_LOG(LogDNI, Error, TEXT("[Playtest] step %d: %s"), Current->Number, *Reason);
	Current->Failures.Add(Reason);
}

void FDNIPlaytestReport::Note(const FString& Text)
{
	if (!Current)
	{
		RunNote(Text);
		return;
	}
	UE_LOG(LogDNI, Display, TEXT("[Playtest] step %d note: %s"), Current->Number, *Text);
	Current->Notes.Add(Text);
}

void FDNIPlaytestReport::Value(const FString& Name, double Number)
{
	if (Current)
	{
		Current->Values->SetNumberField(Name, Number);
	}
}

void FDNIPlaytestReport::Value(const FString& Name, const FString& Text)
{
	if (Current)
	{
		Current->Values->SetStringField(Name, Text);
	}
}

void FDNIPlaytestReport::Value(const FString& Name, const FVector& Vector)
{
	const float Parts[] = { float(Vector.X), float(Vector.Y), float(Vector.Z) };
	Value(Name, MakeArrayView(Parts));
}

void FDNIPlaytestReport::Value(const FString& Name, TConstArrayView<float> Numbers)
{
	if (Current)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const float N : Numbers)
		{
			Out.Add(MakeShared<FJsonValueNumber>(N));
		}
		Current->Values->SetArrayField(Name, Out);
	}
}

void FDNIPlaytestReport::Screenshot(const FString& File)
{
	if (Current)
	{
		Current->Screenshots.Add(File);
	}
}

void FDNIPlaytestReport::RunValue(const FString& Name, const FString& Text)
{
	RunValues->SetStringField(Name, Text);
}

void FDNIPlaytestReport::RunNote(const FString& Text)
{
	UE_LOG(LogDNI, Display, TEXT("[Playtest] note: %s"), *Text);
	RunNotes.Add(Text);
}

void FDNIPlaytestReport::RunFail(const FString& Reason)
{
	UE_LOG(LogDNI, Error, TEXT("[Playtest] %s"), *Reason);
	RunFailures.Add(Reason);
}

bool FDNIPlaytestReport::AllPassed() const
{
	if (RunFailures.Num() > 0 || Steps.Num() == 0)
	{
		return false;
	}
	for (const FDNIPlaytestStep& Step : Steps)
	{
		if (Step.Status != TEXT("passed"))
		{
			return false;
		}
	}
	return true;
}

bool FDNIPlaytestReport::Save(bool bComplete) const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("complete"), bComplete);
	Root->SetBoolField(TEXT("passed"), bComplete && AllPassed());
	Root->SetStringField(TEXT("started_utc"), StartedUtc);
	Root->SetNumberField(TEXT("wall_seconds"), FPlatformTime::Seconds() - WallStart);
	Root->SetObjectField(TEXT("run"), RunValues);
	Root->SetArrayField(TEXT("run_failures"), ToJson(RunFailures));
	Root->SetArrayField(TEXT("run_notes"), ToJson(RunNotes));

	TArray<TSharedPtr<FJsonValue>> StepValues;
	for (const FDNIPlaytestStep& Step : Steps)
	{
		TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		Out->SetNumberField(TEXT("step"), Step.Number);
		Out->SetStringField(TEXT("name"), Step.Name);
		Out->SetStringField(TEXT("status"), Step.Status);
		Out->SetNumberField(TEXT("game_seconds"), Step.GameSeconds);
		Out->SetNumberField(TEXT("wall_seconds"), Step.WallSeconds);
		Out->SetArrayField(TEXT("failures"), ToJson(Step.Failures));
		Out->SetObjectField(TEXT("checks"), Step.Checks);
		Out->SetObjectField(TEXT("values"), Step.Values);
		Out->SetArrayField(TEXT("notes"), ToJson(Step.Notes));
		Out->SetArrayField(TEXT("screenshots"), ToJson(Step.Screenshots));
		StepValues.Add(MakeShared<FJsonValueObject>(Out));
	}
	Root->SetArrayField(TEXT("steps"), StepValues);

	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	return FJsonSerializer::Serialize(Root, Writer)
		&& FFileHelper::SaveStringToFile(Text, *FPaths::Combine(OutputDir, TEXT("report.json")),
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

#endif
