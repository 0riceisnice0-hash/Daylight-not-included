// TERRAIN (20 Dec 2026): helpers the Valley level build (tools/valley_build.py) calls from Python. Editor-only work; no-ops in a game.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DNITerrainTools.generated.h"

class ALandscape;

UCLASS()
class DNI_API UDNITerrainTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Runs the landscape's pending edit-layer merge now (a script never lets it tick), so heights are final before the level is saved. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Terrain")
	static bool FlushLandscape(ALandscape* Landscape);

	/** Ground height (cm) under X,Y: a downward trace on WorldStatic from 3 km up. Returns false if nothing was hit. */
	UFUNCTION(BlueprintCallable, Category = "DNI|Terrain", meta = (WorldContext = "WorldContext"))
	static bool GroundZ(const UObject* WorldContext, double X, double Y, double& OutZ);
};
