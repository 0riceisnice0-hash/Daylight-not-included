// Results of one -DNIPlaytest run. Rewritten to disk after every change of step, so a crash still leaves evidence.
#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

class FJsonObject;

struct FDNIPlaytestStep
{
	int32 Number = 0;
	FString Name;
	FString Status = TEXT("not_run");   // not_run, running, passed, failed
	double GameStart = 0.0;
	double WallStart = 0.0;
	double GameSeconds = 0.0;
	double WallSeconds = 0.0;
	TArray<FString> Failures;
	TArray<FString> Notes;
	TArray<FString> Screenshots;
	TSharedPtr<FJsonObject> Checks;
	TSharedPtr<FJsonObject> Values;
};

class FDNIPlaytestReport
{
public:
	explicit FDNIPlaytestReport(const FString& InOutputDir);

	/** Declares a step up front, so steps that are never reached show as not_run rather than going missing. */
	void Declare(int32 Number, const FString& Name);
	void Begin(int32 Number, double GameTime);
	/** Passes only if no Check or Fail failed, and at least one check was made. */
	void End(double GameTime);

	bool Check(const FString& Name, bool bOk, const FString& Detail);
	void Fail(const FString& Reason);
	void Note(const FString& Text);
	void Value(const FString& Name, double Number);
	void Value(const FString& Name, const FString& Text);
	void Value(const FString& Name, const FVector& Vector);
	void Value(const FString& Name, TConstArrayView<float> Numbers);
	void Screenshot(const FString& File);

	void RunValue(const FString& Name, const FString& Text);
	void RunNote(const FString& Text);
	void RunFail(const FString& Reason);

	bool HasCurrent() const { return Current != nullptr; }
	bool CurrentHasFailed() const { return Current && Current->Failures.Num() > 0; }
	bool AllPassed() const;

	/** bComplete is false in every save but the last. Returns false if the file could not be written. */
	bool Save(bool bComplete) const;

private:
	FString OutputDir;
	FString StartedUtc;
	double WallStart = 0.0;
	TArray<FDNIPlaytestStep> Steps;
	FDNIPlaytestStep* Current = nullptr;
	TSharedPtr<FJsonObject> RunValues;
	TArray<FString> RunNotes;
	TArray<FString> RunFailures;
};

#endif
