// What each crop is: one data row per crop. Growth numbers, light needs, meshes and fruit positions. Everything else reads this.
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UMaterialInterface;
class USoundBase;

/** How a crop uses light. */
enum class EDNILightNeed : uint8
{
	/** Grows with light between MinLight and FullLight (rate = ((I - Min) / (Full - Min)) ^ Exponent), none below Min. */
	Light,
	/** Grows best in the dark; wilts above WiltStart. */
	Dark
};

struct FDNICropDef
{
	FName Id;
	/** Plain name: "Tomato". */
	const TCHAR* Name = TEXT("");
	FName SeedItem;
	FName ProduceItem;
	/** Mesh names are SM_<Mesh>_S0..S3, SM_<Mesh>_Fruit, SM_<Mesh>_Belt. */
	const TCHAR* Mesh = TEXT("");

	/** Seconds from seed to first ripe fruit at full light and wet soil (one plant, no fertiliser). */
	float SecondsToRipen = 60.f;
	/** Seconds for a picked fruit to ripen again; ignored when the crop is single-harvest. */
	float SecondsToRegrow = 30.f;
	bool bRegrows = true;
	/** Fruits per plant (and per full harvest). */
	int32 FruitCount = 3;
	/** Chance in percent of getting the seed back on picking a single-harvest crop. */
	int32 SeedBackPercent = 0;

	EDNILightNeed LightNeed = EDNILightNeed::Light;
	/** Light units are the solver's: 1.0 is the whole sun beam. Below MinLight nothing grows. At FullLight growth is at full speed. */
	float MinLight = 0.012f;
	float FullLight = 0.07f;
	float Exponent = 0.5f;
	/** Dark crops: full speed at or under DarkLight, none from WiltStart, wilting from WiltStart to WiltFull. */
	float DarkLight = 0.01f;
	float WiltStart = 0.03f;
	float WiltFull = 0.09f;

	/** Share of soil moisture a harvest takes away (picking dries the soil). */
	float HarvestDry = 0.35f;
	/** Seconds from soaked to dry for this crop's thirst. */
	float SecondsToDry = 360.f;

	/** Full-grown plant size, cm. The stage meshes are modelled at these sizes. */
	float Height = 90.f;
	float HalfWidth = 22.f;
	/** Fruit mesh scale when ripe. */
	float FruitScale = 1.f;
	/** Skin colour while unripe (the mesh carries the ripe colour). */
	FLinearColor Unripe = FLinearColor(0.16f, 0.36f, 0.04f, 1.f);
	/** Emissive glow, 0 none. */
	float Glow = 0.f;
	/** Fruit stem tips on the full-grown plant, plant-local cm. Fruit meshes hang down (-Z) from their origin. */
	TArray<FVector> FruitPoints;

	/** Growth rate 0..1 for this much light. */
	float RateForLight(float Intensity) const;
	/** Light as a percent of "enough" for display: 100 = full speed (dark crops: 100 = ideal darkness). */
	float PercentForLight(float Intensity) const;
	/** 0 fine .. 1 fully wilted target for this much light. */
	float WiltForLight(float Intensity) const;
};

namespace DNICrops
{
	DNI_API TConstArrayView<FDNICropDef> All();
	DNI_API const FDNICropDef* Find(FName CropId);
	DNI_API const FDNICropDef* FromSeed(FName SeedItem);
	DNI_API const FDNICropDef* FromProduce(FName ProduceItem);

	/** Asset lookups cached by name (hits only). DNIArt::Mesh and friends run LoadObject with string formatting on every call. */
	DNI_API UStaticMesh* CachedMesh(const TCHAR* Name);
	DNI_API UMaterialInterface* CachedMaterial(const TCHAR* Name, const TCHAR* Folder = TEXT(""));
	DNI_API USoundBase* CachedSound(const TCHAR* Name);

	DNI_API UStaticMesh* GetFruitMesh(const FDNICropDef& Def);
	/** The mesh a belt carries for this produce item (origin at its underside centre), or null for unknown items. */
	DNI_API UStaticMesh* GetBeltMesh(FName ProduceItem);
	/** Fruit mesh for held and flying fruit, by produce item. */
	DNI_API UStaticMesh* GetFruitMesh(FName ProduceItem);

	inline const FName Fertiliser(TEXT("Fertiliser"));
	/** Growth multiplier while a bed is fertilised, and how many harvests it lasts. */
	constexpr float FertiliserBoost = 1.25f;
	constexpr int32 FertiliserHarvests = 5;
}
