#include "Crops/DNICropDefs.h"

#include "Player/DNIArt.h"

// ------------------------------------------------------------------------------------------------ the rows
// Growth numbers here are what PROGRESSION's economy sim reads (docs/design/CROPS.md has the table).
namespace
{
	TArray<FDNICropDef> BuildDefs()
	{
		TArray<FDNICropDef> Out;
		const auto Add = [&Out]() -> FDNICropDef& { return Out.AddDefaulted_GetRef(); };

		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Tomato"); D.Name = TEXT("Tomato"); D.SeedItem = TEXT("TomatoSeed"); D.ProduceItem = TEXT("Tomato"); D.Mesh = TEXT("Tomato");
			// Beta 3 (FLOW): the user waited "five minutes, hands off the keyboard" for the first tomato. Ripe in ~25 s of good light now
			// (was 60 s at 0.07, and the hand mirror gave the middle bed 0.05, so about 75 s and more while aiming). Full speed at 0.05, which
			// the hand mirror reaches on all three tutorial beds.
			// VALLEY (FARM, 20 Dec): OPTICS' valley numbers: a bed under the direct ridge patch gets ~0.8, under the hand-mirrored patch 0.3-0.5,
			// under a mount ~0.64, half a split beam ~0.32. Linear from 0.03 to full speed at 0.45, so the hand mirror ripens the first crop in
			// ~25-40 s and a split beam visibly costs growth (CRITIC 23:03). Was full speed at 0.05 (the cave's beam units), sqrt.
			D.SecondsToRipen = 25.f; D.SecondsToRegrow = 20.f; D.bRegrows = true; D.FruitCount = 3;
			D.MinLight = 0.03f; D.FullLight = 0.45f; D.Exponent = 1.0f;
			D.HarvestDry = 0.30f; D.SecondsToDry = 360.f;
			D.Height = 86.f; D.HalfWidth = 22.f; D.FruitScale = 1.f;
			D.Unripe = FLinearColor(0.16f, 0.36f, 0.04f, 1.f);
			D.FruitPoints = { FVector(-17.f, -9.f, 46.f), FVector(-15.f, 13.f, 34.f), FVector(15.f, -14.f, 40.f) };	// hang inside the outer leaves, mid-height
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Carrot"); D.Name = TEXT("Carrot"); D.SeedItem = TEXT("CarrotSeed"); D.ProduceItem = TEXT("Carrot"); D.Mesh = TEXT("Carrot");
			D.SecondsToRipen = 35.f; D.bRegrows = false; D.FruitCount = 1; D.SeedBackPercent = 25;
			D.MinLight = 0.015f; D.FullLight = 0.06f; D.Exponent = 0.5f;
			D.HarvestDry = 0.25f; D.SecondsToDry = 300.f;
			D.Height = 30.f; D.HalfWidth = 15.f;
			D.Unripe = FLinearColor(0.55f, 0.42f, 0.12f, 1.f);
			D.FruitPoints = { FVector(0.f, 0.f, 8.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Strawberry"); D.Name = TEXT("Strawberry"); D.SeedItem = TEXT("StrawberrySeed"); D.ProduceItem = TEXT("Strawberry"); D.Mesh = TEXT("Strawberry");
			D.SecondsToRipen = 50.f; D.SecondsToRegrow = 20.f; D.bRegrows = true; D.FruitCount = 5;
			D.MinLight = 0.006f; D.FullLight = 0.03f; D.Exponent = 0.6f;
			D.HarvestDry = 0.20f; D.SecondsToDry = 420.f;
			D.Height = 30.f; D.HalfWidth = 24.f;
			D.Unripe = FLinearColor(0.50f, 0.62f, 0.22f, 1.f);
			D.FruitPoints = { FVector(17.f, 0.f, 10.f), FVector(5.f, 16.f, 9.f), FVector(-14.f, 10.f, 10.f), FVector(-14.f, -10.f, 9.f), FVector(5.f, -16.f, 9.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Chili"); D.Name = TEXT("Chili"); D.SeedItem = TEXT("ChiliSeed"); D.ProduceItem = TEXT("Chili"); D.Mesh = TEXT("Chili");
			D.SecondsToRipen = 70.f; D.SecondsToRegrow = 35.f; D.bRegrows = true; D.FruitCount = 3;
			D.MinLight = 0.045f; D.FullLight = 0.10f; D.Exponent = 1.0f;
			D.HarvestDry = 0.35f; D.SecondsToDry = 330.f;
			D.Height = 66.f; D.HalfWidth = 20.f;
			D.Unripe = FLinearColor(0.12f, 0.40f, 0.05f, 1.f);
			D.FruitPoints = { FVector(11.f, -6.f, 50.f), FVector(-10.f, 9.f, 40.f), FVector(5.f, 13.f, 57.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Pumpkin"); D.Name = TEXT("Pumpkin"); D.SeedItem = TEXT("PumpkinSeed"); D.ProduceItem = TEXT("Pumpkin"); D.Mesh = TEXT("Pumpkin");
			D.SecondsToRipen = 180.f; D.bRegrows = false; D.FruitCount = 1; D.SeedBackPercent = 0;
			D.MinLight = 0.02f; D.FullLight = 0.08f; D.Exponent = 0.5f;
			D.HarvestDry = 0.45f; D.SecondsToDry = 480.f;
			D.Height = 55.f; D.HalfWidth = 42.f;
			D.Unripe = FLinearColor(0.20f, 0.42f, 0.07f, 1.f);
			D.FruitPoints = { FVector(12.f, -6.f, 27.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Glowcap"); D.Name = TEXT("Glowcap"); D.SeedItem = TEXT("GlowcapSeed"); D.ProduceItem = TEXT("Glowcap"); D.Mesh = TEXT("Glowcap");
			D.SecondsToRipen = 80.f; D.SecondsToRegrow = 40.f; D.bRegrows = true; D.FruitCount = 2;
			D.LightNeed = EDNILightNeed::Dark;
			D.MinLight = 0.f; D.FullLight = 0.03f; D.DarkLight = 0.008f; D.WiltStart = 0.03f; D.WiltFull = 0.08f;
			D.HarvestDry = 0.20f; D.SecondsToDry = 400.f;
			D.Height = 38.f; D.HalfWidth = 22.f; D.Glow = 3.f;
			D.Unripe = FLinearColor(0.10f, 0.20f, 0.22f, 1.f);
			D.FruitPoints = { FVector(-9.f, -4.f, 1.f), FVector(10.f, 6.f, 1.f) };
		}
		{
			// Beta 2 extras. Mesh names: SM_<Mesh>_S0..S3, SM_<Mesh>_Fruit, SM_<Mesh>_Belt (FACTORYART).
			FDNICropDef& D = Add();
			D.Id = TEXT("Mushroom"); D.Name = TEXT("Mushroom"); D.SeedItem = TEXT("MushroomSeed"); D.ProduceItem = TEXT("Mushroom"); D.Mesh = TEXT("Mushroom");
			D.SecondsToRipen = 45.f; D.SecondsToRegrow = 25.f; D.bRegrows = true; D.FruitCount = 2;
			D.MinLight = 0.003f; D.FullLight = 0.015f; D.Exponent = 0.6f;
			D.HarvestDry = 0.15f; D.SecondsToDry = 450.f;
			D.Height = 26.f; D.HalfWidth = 18.f;
			D.Unripe = FLinearColor(0.45f, 0.40f, 0.30f, 1.f);
			D.FruitPoints = { FVector(-8.f, -4.f, 2.f), FVector(9.f, 6.f, 2.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Glowberry"); D.Name = TEXT("Glowberry"); D.SeedItem = TEXT("GlowberrySeed"); D.ProduceItem = TEXT("Glowberry"); D.Mesh = TEXT("Glowberry");
			D.SecondsToRipen = 65.f; D.SecondsToRegrow = 30.f; D.bRegrows = true; D.FruitCount = 3;
			D.MinLight = 0.015f; D.FullLight = 0.05f; D.Exponent = 0.5f;
			D.HarvestDry = 0.25f; D.SecondsToDry = 360.f;
			D.Height = 36.f; D.HalfWidth = 20.f; D.Glow = 2.f;
			D.Unripe = FLinearColor(0.20f, 0.30f, 0.20f, 1.f);
			D.FruitPoints = { FVector(8.f, -6.f, 24.f), FVector(-9.f, 5.f, 20.f), FVector(2.f, 11.f, 28.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Potato"); D.Name = TEXT("Potato"); D.SeedItem = TEXT("PotatoSeed"); D.ProduceItem = TEXT("Potato"); D.Mesh = TEXT("Potato");
			D.SecondsToRipen = 90.f; D.bRegrows = false; D.FruitCount = 1; D.SeedBackPercent = 30;
			D.MinLight = 0.02f; D.FullLight = 0.07f; D.Exponent = 0.7f;
			D.HarvestDry = 0.30f; D.SecondsToDry = 400.f;
			D.Height = 34.f; D.HalfWidth = 20.f;
			D.Unripe = FLinearColor(0.20f, 0.40f, 0.10f, 1.f);
			D.FruitPoints = { FVector(0.f, 0.f, 6.f) };
		}
		{
			FDNICropDef& D = Add();
			D.Id = TEXT("Sunflower"); D.Name = TEXT("Sunflower"); D.SeedItem = TEXT("SunflowerSeed"); D.ProduceItem = TEXT("Sunflower"); D.Mesh = TEXT("Sunflower");
			D.SecondsToRipen = 120.f; D.SecondsToRegrow = 60.f; D.bRegrows = true; D.FruitCount = 1;
			D.MinLight = 0.06f; D.FullLight = 0.12f; D.Exponent = 1.0f;
			D.HarvestDry = 0.40f; D.SecondsToDry = 360.f;
			D.Height = 120.f; D.HalfWidth = 30.f;
			D.Unripe = FLinearColor(0.20f, 0.40f, 0.08f, 1.f);
			D.FruitPoints = { FVector(12.f, 0.f, 104.f) };
		}
		return Out;
	}

	const TArray<FDNICropDef>& Defs()
	{
		static const TArray<FDNICropDef> Table = BuildDefs();
		return Table;
	}
}

float FDNICropDef::RateForLight(float Intensity) const
{
	if (LightNeed == EDNILightNeed::Dark)
	{
		// Full speed in the dark, fading to nothing as light climbs from DarkLight to WiltStart.
		return 1.f - FMath::SmoothStep(DarkLight, FMath::Max(WiltStart, DarkLight + 0.001f), Intensity);
	}
	if (Intensity <= MinLight)
	{
		return 0.f;
	}
	const float Span = FMath::Max(FullLight - MinLight, UE_KINDA_SMALL_NUMBER);
	// Never zero just above the minimum: a faint light still ticks along.
	return FMath::Max(0.04f, FMath::Pow(FMath::Clamp((Intensity - MinLight) / Span, 0.f, 1.f), Exponent));
}

float FDNICropDef::PercentForLight(float Intensity) const
{
	if (LightNeed == EDNILightNeed::Dark)
	{
		return 100.f * FMath::Clamp(Intensity / FMath::Max(WiltStart, UE_KINDA_SMALL_NUMBER), 0.f, 1.f);
	}
	return 100.f * FMath::Clamp(Intensity / FMath::Max(FullLight, UE_KINDA_SMALL_NUMBER), 0.f, 1.f);
}

float FDNICropDef::WiltForLight(float Intensity) const
{
	return LightNeed == EDNILightNeed::Dark ? FMath::SmoothStep(WiltStart, FMath::Max(WiltFull, WiltStart + 0.001f), Intensity) : 0.f;
}

namespace DNICrops
{
	TConstArrayView<FDNICropDef> All() { return Defs(); }

	const FDNICropDef* Find(FName CropId)
	{
		return Defs().FindByPredicate([CropId](const FDNICropDef& D) { return D.Id == CropId; });
	}

	const FDNICropDef* FromSeed(FName SeedItem)
	{
		return Defs().FindByPredicate([SeedItem](const FDNICropDef& D) { return D.SeedItem == SeedItem; });
	}

	const FDNICropDef* FromProduce(FName ProduceItem)
	{
		return Defs().FindByPredicate([ProduceItem](const FDNICropDef& D) { return D.ProduceItem == ProduceItem; });
	}

	UStaticMesh* CachedMesh(const TCHAR* Name)
	{
		static TMap<FName, TWeakObjectPtr<UStaticMesh>> Cache;
		const FName Key(Name);
		if (const TWeakObjectPtr<UStaticMesh>* Hit = Cache.Find(Key))
		{
			if (UStaticMesh* Found = Hit->Get())
			{
				return Found;
			}
		}
		UStaticMesh* Loaded = DNIArt::Mesh(Name);
		if (Loaded)
		{
			Cache.Add(Key, Loaded);
		}
		return Loaded;
	}

	UMaterialInterface* CachedMaterial(const TCHAR* Name, const TCHAR* Folder)
	{
		static TMap<FName, TWeakObjectPtr<UMaterialInterface>> Cache;
		const FName Key(*FString::Printf(TEXT("%s%s"), Folder, Name));
		if (const TWeakObjectPtr<UMaterialInterface>* Hit = Cache.Find(Key))
		{
			if (UMaterialInterface* Found = Hit->Get())
			{
				return Found;
			}
		}
		UMaterialInterface* Loaded = DNIArt::Material(Name, Folder);
		if (Loaded)
		{
			Cache.Add(Key, Loaded);
		}
		return Loaded;
	}

	USoundBase* CachedSound(const TCHAR* Name)
	{
		static TMap<FName, TWeakObjectPtr<USoundBase>> Cache;
		const FName Key(Name);
		if (const TWeakObjectPtr<USoundBase>* Hit = Cache.Find(Key))
		{
			if (USoundBase* Found = Hit->Get())
			{
				return Found;
			}
		}
		USoundBase* Loaded = DNIArt::Sound(Name);
		if (Loaded)
		{
			Cache.Add(Key, Loaded);
		}
		return Loaded;
	}

	UStaticMesh* GetFruitMesh(const FDNICropDef& Def)
	{
		return CachedMesh(*FString::Printf(TEXT("SM_%s_Fruit"), Def.Mesh));
	}

	UStaticMesh* GetFruitMesh(FName ProduceItem)
	{
		const FDNICropDef* Def = FromProduce(ProduceItem);
		return Def ? GetFruitMesh(*Def) : nullptr;
	}

	UStaticMesh* GetBeltMesh(FName ProduceItem)
	{
		const FDNICropDef* Def = FromProduce(ProduceItem);
		return Def ? CachedMesh(*FString::Printf(TEXT("SM_%s_Belt"), Def->Mesh)) : nullptr;
	}
}
