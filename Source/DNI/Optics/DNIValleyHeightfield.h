// A coarse copy of the valley's terrain heights that never streams out. The solver checks light rays against it as well as against the
// loaded collision, so a ridge or spur that World Partition has unloaded still blocks the beam, and the ridge collector's own sun check
// still works when the player stands 1.5 km away in town. Format and tools: docs/OPTICS.md ("Valley heightfield").
#pragma once

#include "CoreMinimal.h"

class UWorld;

struct DNI_API FDNIValleyHeightfield
{
	/** World X, Y of sample (0, 0), cm. */
	FVector2D Origin = FVector2D::ZeroVector;
	/** Distance between samples, cm. */
	double Spacing = 1000.0;
	int32 SizeX = 0;
	int32 SizeY = 0;
	/** World Z, cm. NaN = unknown (never blocks). Row-major: Index = Y * SizeX + X. */
	TArray<float> Heights;
	/** Highest sample in each Block x Block tile, for a fast "the ray is above everything here" check. */
	TArray<float> BlockMax;
	static constexpr int32 Block = 16;
	int32 BlocksX = 0;
	int32 BlocksY = 0;
	/** Where the data came from, for the log and the self-test. */
	FString Source;

	bool IsValid() const { return SizeX > 1 && SizeY > 1 && Heights.Num() == SizeX * SizeY; }
	void Reset() { *this = FDNIValleyHeightfield(); }

	/** Empty grid covering the box, every sample unknown. */
	void Allocate(const FBox2D& Area, double InSpacing);

	/** Bilinear height at a world X, Y; false outside or where a corner is unknown. */
	bool HeightAt(double X, double Y, double& OutZ) const;

	/**
	 * First distance along the ray (unit Direction) in [MinT, MaxT] where it runs more than Margin below the terrain. False when clear.
	 * Steps at half the sample spacing; whole tiles the ray passes above are skipped.
	 */
	bool FirstBlock(const FVector& Origin, const FVector& Direction, double MinT, double MaxT, double Margin, double& OutT) const;

	/** Rebuild BlockMax after Heights changed. */
	void RebuildBlocks();

	/**
	 * Binary file: "DNIH" magic, int32 version 1, int32 SizeX, int32 SizeY, double OriginX, double OriginY, double Spacing (cm), then
	 * SizeX * SizeY float32 world Z in cm, row-major (NaN = unknown). tools/valley_heightfield.py writes it.
	 */
	bool LoadFile(const FString& Path);
	bool SaveFile(const FString& Path) const;

	/**
	 * Fill unknown samples inside the grid from whatever collision is loaded now (straight-down traces on channel LightBeam that only
	 * count static geometry). Call again after more terrain streams in; known samples are kept. Returns how many samples were filled.
	 * At most MaxTraces traces per call, so it can be spread over frames.
	 */
	int32 SampleLoaded(UWorld* World, int32 MaxTraces, int32& InOutCursor, double TopZ = 1000000.0, double BottomZ = -1000000.0);
};
