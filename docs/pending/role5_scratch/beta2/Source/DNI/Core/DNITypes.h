// Shared contract. Owned by the integrator: ask before changing. See docs/CONTRACT.md.
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "UObject/Interface.h"
#include "DNITypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogDNI, Log, All);

/** Trace channel "LightBeam" (DefaultEngine.ini). Solid world geometry blocks it; pawns ignore it. */
inline constexpr ECollisionChannel DNI_LightBeam = ECC_GameTraceChannel1;

/** One sample ray of a beam. A beam is a bundle of these, so partial hits and clipping come for free. */
USTRUCT(BlueprintType)
struct FDNILightRay
{
	GENERATED_BODY()

	UPROPERTY() FVector Origin = FVector::ZeroVector;
	UPROPERTY() FVector Direction = FVector::ForwardVector;

	/** Linear RGB share of the beam's power. The sun emits a total of (1,1,1) across its whole bundle. */
	UPROPERTY() FLinearColor Power = FLinearColor::Black;

	/** Beam radius this sample's bundle has at Origin (cm), and how fast it grows (cm per cm). */
	UPROPERTY() float BundleRadius = 0.f;
	UPROPERTY() float Spread = 0.f;

	/** Number of optics already passed through. 0 = straight from the source. */
	UPROPERTY() int32 Bounce = 0;

	/** Optic that emitted this ray; ignored by its own first trace. */
	UPROPERTY() TWeakObjectPtr<AActor> Emitter;
};

/** What arrived at a receiver during one solve. Rebuilt from scratch on every solve. */
USTRUCT(BlueprintType)
struct FDNIReceivedLight
{
	GENERATED_BODY()

	/** Summed power of all rays that landed. 1.0 luminance = the full undimmed sun beam. */
	UPROPERTY(BlueprintReadOnly) FLinearColor Power = FLinearColor::Black;
	UPROPERTY(BlueprintReadOnly) int32 RayCount = 0;

	float Intensity() const { return Power.GetLuminance(); }
};

UINTERFACE(MinimalAPI)
class UDNIOpticalSurface : public UInterface { GENERATED_BODY() };

/** Anything that redirects light: mirror now; diffuser, splitter, prism and lens later. */
class IDNIOpticalSurface
{
	GENERATED_BODY()
public:
	/** Append zero or more outgoing rays. Must conserve energy: sum(Out.Power) <= In.Power. Appending none absorbs it. */
	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) = 0;
};

UINTERFACE(MinimalAPI)
class UDNILightReceiver : public UInterface { GENERATED_BODY() };

/** Anything that uses light: crop now; solar panel and furnace later. */
class IDNILightReceiver
{
	GENERATED_BODY()
public:
	/** Called once per solve for every registered receiver, including with zero light. */
	virtual void ReceiveLight(const FDNIReceivedLight& Light) = 0;
};
