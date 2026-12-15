// The nearest mirror on screen shows a true picture of the cave. One extra view of the scene at most, whatever the farm's size.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DNIReflections.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

namespace DNIReflections
{
	/** True while a mirror shows, or is about to show, the cave. Somebody standing in front of it has to be drawable then. */
	DNI_API bool WantsPlayerBody(const UWorld* World);
}

/** One picture and the glass it belongs to. Two of them, so one mirror can fade out while the next fades in. */
USTRUCT()
struct FDNIMirrorView
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Picture;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Material;
	UPROPERTY() TWeakObjectPtr<UStaticMeshComponent> Panel;

	int32 Slot = 0;
	int32 Age = 0;
	float Blend = 0.f;
};

UCLASS()
class UDNIReflectionSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	bool WantsPlayerBody() const { return BodyTime > 0.f; }

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	/** A flat mirror in the world. */
	struct FGlass
	{
		TWeakObjectPtr<UStaticMeshComponent> Panel;
		int32 Slot = 0;
		FVector2D HalfSize = FVector2D::ZeroVector;
		double Offset = 0.0;

		FVector Centre() const;
	};

	void FindGlass();
	/** How much this glass matters to someone looking from Eye. Zero or less = cannot be seen. */
	float Score(const FGlass& Glass, const FVector& Eye, const FVector& Look, float TanHalfFov) const;
	void Attach(FDNIMirrorView& View, const FGlass& Glass);
	void Release(FDNIMirrorView& View);
	void Draw(FDNIMirrorView& View, const FGlass& Glass, const FVector& Eye);

	UPROPERTY(Transient) TObjectPtr<AActor> Holder;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> GlassBase;
	UPROPERTY(Transient) TArray<FDNIMirrorView> Views;
	TArray<FGlass> Glasses;
	float SearchTime = 0.f;
	float BodyTime = 0.f;
	int32 Frame = 0;
};
