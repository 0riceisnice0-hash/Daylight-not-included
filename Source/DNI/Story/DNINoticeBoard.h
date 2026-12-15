#pragma once

#include "Core/DNIGame.h"
#include "GameFramework/Actor.h"
#include "DNINoticeBoard.generated.h"

class UStaticMeshComponent;

/** The board by the lift: the sale listing, the current village order and whatever else has been sent down. Origin on the floor, papers face +X. */
UCLASS()
class DNI_API ADNINoticeBoard : public AActor, public IDNIInteractable
{
	GENERATED_BODY()

public:
	ADNINoticeBoard();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

private:
	void Refresh();

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Board;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Listing;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> OrderSheet;
	/** The 2nd and 3rd open orders. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> MoreSheets;
	/** Unread notes, pinned crookedly. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Slips;
	float Flutter = 0.f;
};
