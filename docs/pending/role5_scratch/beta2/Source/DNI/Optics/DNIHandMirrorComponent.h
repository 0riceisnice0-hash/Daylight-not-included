// The mirror in the player's hands: a real optic. It catches what light physically crosses it and throws it where it faces.
#pragma once

#include "Components/BoxComponent.h"
#include "Core/DNITypes.h"
#include "DNIHandMirrorComponent.generated.h"

UCLASS(ClassGroup = DNI)
class UDNIHandMirrorComponent : public UBoxComponent, public IDNIOpticalSurface
{
	GENERATED_BODY()

public:
	UDNIHandMirrorComponent();

	/** In or out of the world. Lowered, light passes by it. */
	void SetRaised(bool bRaised);
	bool IsRaised() const { return bIsRaised; }

	/** Puts the glass at Location, turned so light arriving now leaves towards Target. Roll follows Up. */
	void Hold(const FVector& Location, const FVector& Target, const FVector& Up);

	/** Light landing on the glass in the last solve; 1 = the whole shaft. */
	float GetReceivedPower() const { return ReceivedPower; }
	bool IsLit() const { return ReceivedPower > 0.02f; }

	virtual void InteractWithLight(const FDNILightRay& In, const FHitResult& Hit, TArray<FDNILightRay>& Out) override;

	/** Half axes of the oval glass, cm. Match to SM_Tool_HandMirror. */
	UPROPERTY(EditAnywhere, Category = "DNI") FVector2D GlassHalfSize = FVector2D(28.0, 36.0);
	UPROPERTY(EditAnywhere, Category = "DNI", meta = (ClampMin = 0, ClampMax = 1)) float Reflectivity = 0.75f;

private:
	/** Light the glass was last turned for. Eased, so crossing from one beam into another does not snap the wrist. */
	FVector Incoming = FVector::ZeroVector;
	float ReceivedPower = 0.f;
	bool bIsRaised = false;
};
