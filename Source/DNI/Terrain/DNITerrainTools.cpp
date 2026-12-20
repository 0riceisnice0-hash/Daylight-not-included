#include "Terrain/DNITerrainTools.h"

#include "Engine/World.h"
#include "Landscape.h"

bool UDNITerrainTools::FlushLandscape(ALandscape* Landscape)
{
#if WITH_EDITOR
	if (!Landscape)
	{
		return false;
	}
	Landscape->ForceLayersFullUpdate();
	Landscape->ForceUpdateLayersContent();
	return true;
#else
	return false;
#endif
}

bool UDNITerrainTools::GroundZ(const UObject* WorldContext, double X, double Y, double& OutZ)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(TEXT("DNIGroundZ"), true);
	if (World->LineTraceSingleByObjectType(Hit, FVector(X, Y, 300000.0), FVector(X, Y, -100000.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}
