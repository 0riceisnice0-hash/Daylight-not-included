#include "Optics/DNIValleyHeightfield.h"

#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Core/DNITypes.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/Archive.h"

namespace
{
	const FName TerrainTag(TEXT("DNITerrain"));

	/** Terrain is a Landscape (any proxy) or anything TERRAIN tagged DNITerrain. Houses, optics and props never count. */
	bool IsTerrain(const FHitResult& Hit)
	{
		const AActor* Actor = Hit.GetActor();
		const UPrimitiveComponent* Component = Hit.GetComponent();
		if (Component && Component->ComponentHasTag(TerrainTag))
		{
			return true;
		}
		if (!Actor)
		{
			return false;
		}
		if (Actor->ActorHasTag(TerrainTag))
		{
			return true;
		}
		for (const UClass* Class = Actor->GetClass(); Class; Class = Class->GetSuperClass())
		{
			if (Class->GetFName() == TEXT("LandscapeProxy"))
			{
				return true;
			}
		}
		return false;
	}
}

void FDNIValleyHeightfield::Allocate(const FBox2D& Area, double InSpacing)
{
	Reset();
	Spacing = FMath::Max(100.0, InSpacing);
	Origin = Area.Min;
	SizeX = FMath::Max(2, FMath::CeilToInt32((Area.Max.X - Area.Min.X) / Spacing) + 1);
	SizeY = FMath::Max(2, FMath::CeilToInt32((Area.Max.Y - Area.Min.Y) / Spacing) + 1);
	Heights.Init(NAN, SizeX * SizeY);
	RebuildBlocks();
}

bool FDNIValleyHeightfield::HeightAt(double X, double Y, double& OutZ) const
{
	if (!IsValid())
	{
		return false;
	}
	const double FX = (X - Origin.X) / Spacing;
	const double FY = (Y - Origin.Y) / Spacing;
	if (FX < 0.0 || FY < 0.0 || FX > SizeX - 1 || FY > SizeY - 1)
	{
		return false;
	}
	const int32 X0 = FMath::Min(FMath::FloorToInt32(FX), SizeX - 2);
	const int32 Y0 = FMath::Min(FMath::FloorToInt32(FY), SizeY - 2);
	const double AX = FX - X0, AY = FY - Y0;
	const float H00 = Heights[Y0 * SizeX + X0], H10 = Heights[Y0 * SizeX + X0 + 1];
	const float H01 = Heights[(Y0 + 1) * SizeX + X0], H11 = Heights[(Y0 + 1) * SizeX + X0 + 1];
	if (FMath::IsNaN(H00) || FMath::IsNaN(H10) || FMath::IsNaN(H01) || FMath::IsNaN(H11))
	{
		return false;
	}
	OutZ = FMath::Lerp(FMath::Lerp(double(H00), double(H10), AX), FMath::Lerp(double(H01), double(H11), AX), AY);
	return true;
}

void FDNIValleyHeightfield::RebuildBlocks()
{
	BlocksX = FMath::DivideAndRoundUp(FMath::Max(SizeX, 1), Block);
	BlocksY = FMath::DivideAndRoundUp(FMath::Max(SizeY, 1), Block);
	BlockMax.Init(-UE_BIG_NUMBER, BlocksX * BlocksY);
	for (int32 Y = 0; Y < SizeY; ++Y)
	{
		for (int32 X = 0; X < SizeX; ++X)
		{
			const float H = Heights[Y * SizeX + X];
			if (!FMath::IsNaN(H))
			{
				float& Max = BlockMax[(Y / Block) * BlocksX + X / Block];
				Max = FMath::Max(Max, H);
			}
		}
	}
}

bool FDNIValleyHeightfield::FirstBlock(const FVector& RayOrigin, const FVector& Direction, double MinT, double MaxT, double Margin, double& OutT) const
{
	if (!IsValid() || MaxT <= MinT)
	{
		return false;
	}
	const double Step = Spacing * 0.5;
	const double BlockSize = Spacing * Block;
	double T = MinT;
	while (T <= MaxT)
	{
		const FVector P = RayOrigin + Direction * T;
		const double FX = (P.X - Origin.X) / Spacing, FY = (P.Y - Origin.Y) / Spacing;
		if (FX >= 0.0 && FY >= 0.0 && FX <= SizeX - 1 && FY <= SizeY - 1)
		{
			const int32 BX = FMath::Min(FMath::FloorToInt32(FX) / Block, BlocksX - 1);
			const int32 BY = FMath::Min(FMath::FloorToInt32(FY) / Block, BlocksY - 1);
			if (P.Z + Margin >= BlockMax[BY * BlocksX + BX])
			{
				// Above everything in this tile: jump to where the ray leaves it in plan (or climbs no lower than the tile's top).
				const double TileMinX = Origin.X + BX * BlockSize, TileMinY = Origin.Y + BY * BlockSize;
				double Exit = UE_BIG_NUMBER;
				if (FMath::Abs(Direction.X) > 1.e-9)
				{
					Exit = FMath::Min(Exit, ((Direction.X > 0.0 ? TileMinX + BlockSize : TileMinX) - RayOrigin.X) / Direction.X);
				}
				if (FMath::Abs(Direction.Y) > 1.e-9)
				{
					Exit = FMath::Min(Exit, ((Direction.Y > 0.0 ? TileMinY + BlockSize : TileMinY) - RayOrigin.Y) / Direction.Y);
				}
				if (Direction.Z < -1.e-9)
				{
					// Descending: it may drop below the tile's top before it leaves the tile.
					Exit = FMath::Min(Exit, T + (P.Z + Margin - BlockMax[BY * BlocksX + BX]) / -Direction.Z);
				}
				T = FMath::Max(T + Step * 0.25, Exit + 1.0);
				continue;
			}
			double Z;
			if (HeightAt(P.X, P.Y, Z) && P.Z < Z - Margin)
			{
				// Back up to the crossing, to within a few cm.
				double Low = FMath::Max(MinT, T - Step), High = T;
				for (int32 Iter = 0; Iter < 12; ++Iter)
				{
					const double Mid = 0.5 * (Low + High);
					const FVector Q = RayOrigin + Direction * Mid;
					double QZ;
					if (HeightAt(Q.X, Q.Y, QZ) && Q.Z < QZ - Margin)
					{
						High = Mid;
					}
					else
					{
						Low = Mid;
					}
				}
				OutT = High;
				return true;
			}
		}
		T += Step;
	}
	return false;
}

bool FDNIValleyHeightfield::LoadFile(const FString& Path)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent) || Bytes.Num() < 40)
	{
		return false;
	}
	const uint8* Data = Bytes.GetData();
	if (FMemory::Memcmp(Data, "DNIH", 4) != 0)
	{
		UE_LOG(LogDNI, Warning, TEXT("Valley heightfield %s: not a DNIH file"), *Path);
		return false;
	}
	int32 Version, SX, SY;
	double OX, OY, Sp;
	FMemory::Memcpy(&Version, Data + 4, 4);
	FMemory::Memcpy(&SX, Data + 8, 4);
	FMemory::Memcpy(&SY, Data + 12, 4);
	FMemory::Memcpy(&OX, Data + 16, 8);
	FMemory::Memcpy(&OY, Data + 24, 8);
	FMemory::Memcpy(&Sp, Data + 32, 8);
	const int64 Need = 40 + int64(SX) * SY * 4;
	if (Version != 1 || SX < 2 || SY < 2 || Sp <= 0.0 || Bytes.Num() < Need)
	{
		UE_LOG(LogDNI, Warning, TEXT("Valley heightfield %s: bad header (v%d %dx%d spacing %.0f, %d bytes)"), *Path, Version, SX, SY, Sp, Bytes.Num());
		return false;
	}
	Reset();
	SizeX = SX;
	SizeY = SY;
	Origin = FVector2D(OX, OY);
	Spacing = Sp;
	Heights.SetNumUninitialized(SX * SY);
	FMemory::Memcpy(Heights.GetData(), Data + 40, int64(SX) * SY * 4);
	RebuildBlocks();
	Source = Path;
	return true;
}

bool FDNIValleyHeightfield::SaveFile(const FString& Path) const
{
	if (!IsValid())
	{
		return false;
	}
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(40 + Heights.Num() * 4);
	uint8* Data = Bytes.GetData();
	const int32 Version = 1;
	FMemory::Memcpy(Data, "DNIH", 4);
	FMemory::Memcpy(Data + 4, &Version, 4);
	FMemory::Memcpy(Data + 8, &SizeX, 4);
	FMemory::Memcpy(Data + 12, &SizeY, 4);
	FMemory::Memcpy(Data + 16, &Origin.X, 8);
	FMemory::Memcpy(Data + 24, &Origin.Y, 8);
	FMemory::Memcpy(Data + 32, &Spacing, 8);
	FMemory::Memcpy(Data + 40, Heights.GetData(), Heights.Num() * 4);
	return FFileHelper::SaveArrayToFile(Bytes, *Path);
}

int32 FDNIValleyHeightfield::SampleLoaded(UWorld* World, int32 MaxTraces, int32& InOutCursor, double TopZ, double BottomZ)
{
	if (!World || !IsValid())
	{
		return 0;
	}
	int32 Filled = 0;
	int32 Traces = 0;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIHeightfield), /*bTraceComplex*/ true);
	const int32 Total = SizeX * SizeY;
	bool bChanged = false;
	while (InOutCursor < Total && Traces < MaxTraces)
	{
		const int32 Index = InOutCursor++;
		if (!FMath::IsNaN(Heights[Index]))
		{
			continue;
		}
		const double X = Origin.X + (Index % SizeX) * Spacing;
		const double Y = Origin.Y + (Index / SizeX) * Spacing;
		FVector From(X, Y, TopZ);
		const FVector To(X, Y, BottomZ);
		FCollisionQueryParams Local = Params;
		for (int32 Try = 0; Try < 6; ++Try)
		{
			FHitResult Hit;
			++Traces;
			if (!World->LineTraceSingleByChannel(Hit, From, To, DNI_LightBeam, Local))
			{
				break;
			}
			if (IsTerrain(Hit))
			{
				Heights[Index] = static_cast<float>(Hit.ImpactPoint.Z);
				++Filled;
				bChanged = true;
				break;
			}
			// A house or a prop: look through it.
			Local.AddIgnoredComponent(Hit.GetComponent());
		}
	}
	if (bChanged)
	{
		RebuildBlocks();
	}
	return Filled;
}
