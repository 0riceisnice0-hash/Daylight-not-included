// Things to stand on and things to make the farm pretty: scaffold, platform, stairs, and the cozy decor pieces.
#pragma once

#include "Factory/DNIBuildable.h"
#include "DNIStructures.generated.h"

class UPointLightComponent;
class UTextRenderComponent;

/** One cell, one level tall, its top a deck. Stacks: a scaffold stands on another's deck. */
UCLASS()
class DNI_API ADNIScaffold : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIScaffold();
	virtual void BeginPlay() override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Posts;
};

/** Two by two cells, one level up, its top a deck. */
UCLASS()
class DNI_API ADNIPlatform : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIPlatform();
	virtual void BeginPlay() override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Deck;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Posts;
};

/** Climbs one level over two cells, going up in its forward direction. */
UCLASS()
class DNI_API ADNIStairs : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIStairs();
	virtual void BeginPlay() override;
protected:
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Whole;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Steps;
};

/** Decor: one art mesh named SM_Decor_<Item>, or a grey stand-in made of simple shapes. */
UCLASS(Abstract)
class DNI_API ADNIDecor : public ADNIBuildable
{
	GENERATED_BODY()
public:
	ADNIDecor();
	virtual void BeginPlay() override;
protected:
	/** Art name and the stand-in, built in BeginPlay when the art is missing. */
	virtual const TCHAR* ArtName() const { return TEXT(""); }
	virtual void BuildStandIn() {}
	UStaticMeshComponent* Shape(int32 Index, const TCHAR* Engine, const FVector& Size, const FVector& Centre, const FLinearColor& Colour, bool bCollides = true);

	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> Art;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TArray<TObjectPtr<UStaticMeshComponent>> Bits;
};

/** Warm light for the eyes only: it does not grow plants. */
UCLASS()
class DNI_API ADNIDecorLantern : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIDecorLantern();
	virtual void Tick(float DeltaTime) override;
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Lantern"); }
	virtual void BuildStandIn() override;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UPointLightComponent> Glow;
	float Flicker = 0.f;
};

/** A sign with a label; E changes the label. */
UCLASS()
class DNI_API ADNISign : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNISign();
	virtual void BeginPlay() override;
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;
	virtual void SaveContents(FArchive& Ar) override;
	FText GetLabel() const;
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Sign"); }
	virtual void BuildStandIn() override;
	void ShowLabel();
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UTextRenderComponent> Text;
	int32 Label = 0;
};

UCLASS()
class DNI_API ADNIFlowerPot : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_FlowerPot"); }
	virtual void BuildStandIn() override;
};

/** Two cells wide. */
UCLASS()
class DNI_API ADNIBench : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIBench();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Bench"); }
	virtual void BuildStandIn() override;
};

/** A run of fence along its forward direction: drag to lay a line. */
UCLASS()
class DNI_API ADNIFence : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_FenceStraight"); }
	virtual void BuildStandIn() override;
};

/** A flat stepping stone: drag to lay a path. */
UCLASS()
class DNI_API ADNIPathTile : public ADNIDecor
{
	GENERATED_BODY()
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_PathTile"); }
	virtual void BuildStandIn() override;
};

/** Two by two, flat. */
UCLASS()
class DNI_API ADNIRug : public ADNIDecor
{
	GENERATED_BODY()
public:
	ADNIRug();
protected:
	virtual const TCHAR* ArtName() const override { return TEXT("SM_Decor_Rug"); }
	virtual void BuildStandIn() override;
};
