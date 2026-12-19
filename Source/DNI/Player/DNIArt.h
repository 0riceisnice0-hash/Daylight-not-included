// Finds imported art by name at run time. Null when it has not been imported yet, so callers can stand in an engine shape.
#pragma once

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

class UStaticMeshComponent;

namespace DNIArt
{
	/** Use instead of SetStaticMesh: safe in constructors of actors placed in a map (loading thread, mesh not ready yet). */
	DNI_API void SetMesh(UStaticMeshComponent* Component, UStaticMesh* NewMesh);

	inline UStaticMesh* Mesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Meshes/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Folder is below /Game/Materials, with a trailing slash, or empty. */
	inline UMaterialInterface* Material(const TCHAR* Name, const TCHAR* Folder = TEXT(""))
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	inline USoundBase* Sound(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	inline UStaticMesh* Shape(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}
}
