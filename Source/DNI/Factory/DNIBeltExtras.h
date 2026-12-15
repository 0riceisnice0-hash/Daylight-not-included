// More belt pieces: a counter sign that shows items a minute, and a tunnel pair that carries items under up to 4 cells.
#pragma once

#include "Factory/DNIConveyor.h"
#include "DNIBeltExtras.generated.h"

class UTextRenderComponent;

/** A belt with a little wooden sign beside it: items a minute over the last minute. Turns like a belt. */
UCLASS()
class DNI_API ADNIBeltCounter : public ADNIConveyor
{
	GENERATED_BODY()

public:
	ADNIBeltCounter();
	virtual void BeginPlay() override;
	virtual void OnEntered(int8 From) override;
	virtual void Travel(double Move, float DeltaTime) override;
	/** Always straight: FACTORYART's counter is a straight belt with its sign. Side feeds still join. */
	virtual void SetFed(uint8 Fed) override;

	/** Items a minute, over the last minute (or since it was built, if that is shorter). */
	int32 GetPerMinute() const;
	int32 GetTotal() const { return Total; }

protected:
	void ShowCount();
	void DressSign();
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SignPost;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SignBoard;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UTextRenderComponent> FrontText;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UTextRenderComponent> BackText;
	static constexpr int32 NumBuckets = 12;
	static constexpr float BucketSeconds = 5.f;
	int32 Counts[NumBuckets] = {};
	int32 Bucket = 0;
	float BucketClock = 0.f;
	float Clock = 0.f;
	int32 Total = 0;
	int32 Shown = -1;
};

class ADNIBeltTunnelOut;

/** Where a belt goes under: takes items from behind and hands them to the exit facing the same way, up to 4 cells ahead. */
UCLASS()
class DNI_API ADNIBeltTunnelIn : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxGap = 4;

	ADNIBeltTunnelIn();
	virtual void BeginPlay() override;
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const override;
	virtual void GetOutputs(TArray<FDNIBeltPort>& Out) const override {}
	virtual double LengthFor(int8 From) const override { return 50.0; }
	virtual double ExitInset() const override { return 50.0; }
	virtual FVector LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const override;
	virtual bool Consumes() const override { return true; }
	virtual bool Consume(FName Item, const FVector& At) override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;

	/** The exit this entrance feeds: same level, same way, 1 to MaxGap + 1 cells ahead, with no other entrance in between. */
	ADNIBeltTunnelOut* FindExit() const;

protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hood;
};

/** Where the belt comes up again: items from its entrance come out of its front onto the next belt. */
UCLASS()
class DNI_API ADNIBeltTunnelOut : public ADNIBeltPiece
{
	GENERATED_BODY()

public:
	ADNIBeltTunnelOut();
	virtual void BeginPlay() override;
	virtual void GetInputs(TArray<FDNIBeltPort>& Out) const override {}
	virtual FName PeekSource() const override;
	virtual void PopSource() override;
	virtual void Travel(double Move, float DeltaTime) override;
	virtual void SaveContents(FArchive& Ar) override;
	virtual void GetContents(TArray<FDNIStack>& Out) const override;
	virtual void ClearContents() override;

	/** From the entrance: room for one more that has Distance to go underground? Takes it if so. */
	bool Accept(FName Item, double Distance);
	int32 NumUnder() const { return Under.Num(); }

protected:
	struct FUnder
	{
		FName Item;
		double Left = 0.0;
	};
	TArray<FUnder> Under;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Rubber;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Hood;
};
