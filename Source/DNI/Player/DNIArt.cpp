#include "Player/DNIArt.h"

#include "Components/StaticMeshComponent.h"
#include "StaticMeshResources.h"
#include "UObject/UnrealType.h"

namespace DNIArt
{
	void SetMesh(UStaticMeshComponent* Component, UStaticMesh* NewMesh)
	{
		if (!Component)
		{
			return;
		}
		// A placed actor is built on the loading thread while its meshes may still wait for PostLoad. SetStaticMesh then
		// asserts (uninitialised render data) and the packaged game quits on start. Before the component is registered
		// nothing is drawn yet, so set the property directly; the render state is made later, when the mesh is ready.
		if (NewMesh && !Component->IsRegistered() && NewMesh->GetRenderData() && !NewMesh->GetRenderData()->IsInitialized())
		{
			static FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(UStaticMeshComponent::StaticClass(), TEXT("StaticMesh"));
			if (Prop)
			{
				Prop->SetObjectPropertyValue_InContainer(Component, NewMesh);
				return;
			}
		}
		Component->SetStaticMesh(NewMesh);
	}
}
