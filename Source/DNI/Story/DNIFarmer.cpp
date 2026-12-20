#include "Story/DNIFarmer.h"
#include "Player/DNIArt.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Story/DNIFarmerBody.h"
#include "Story/DNIFarmerMotion.h"
#include "Core/DNITypes.h"
#include "UObject/UObjectIterator.h"

UStaticMesh* DNIPuppet::Mesh(const FString& Name)
{
	if (Name.IsEmpty())
	{
		return nullptr;
	}
	// The farmer has a folder of his own, so none of the earlier sculpts can turn up again.
	const bool bProp = Name.StartsWith(TEXT("Paper")) || Name == TEXT("NoticeBoard") || Name == TEXT("Marble");
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Character/%sSM_F_%s.SM_F_%s"), bProp ? TEXT("") : TEXT("Farmer/"), *Name, *Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool DNIPuppet::HasFarmer()
{
	return bFarmerReady && Mesh(TEXT("Torso")) && Mesh(TEXT("Hand_Relaxed")) && DNIFarmerMotion::Get();
}

UStaticMeshComponent* DNIPuppet::AddPart(AActor& Owner, USceneComponent* Parent, const FString& MeshName)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Owner);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Parent);
	Part->RegisterComponent();
	DNIArt::SetMesh(Part, Mesh(MeshName));
	return Part;
}

void DNIPuppet::SwapMesh(UStaticMeshComponent* Part, const FString& MeshName)
{
	UStaticMesh* New = Mesh(MeshName);
	if (Part && Part->GetStaticMesh() != New)
	{
		// Overrides belong to the old mesh's slots.
		Part->EmptyOverrideMaterials();
		DNIArt::SetMesh(Part, New);
	}
}

void DNIPuppet::Paint(UStaticMeshComponent* Part, const FDNIAppearance& Look)
{
	if (!Part || !Part->GetStaticMesh())
	{
		return;
	}
	const FDNILookOption& Shirt = DNILooks::Chosen(Look, EDNILook::Shirt);
	const FDNILookOption& Overalls = DNILooks::Chosen(Look, EDNILook::Overalls);
	const FDNILookOption& Boots = DNILooks::Chosen(Look, EDNILook::Boots);
	const TPair<const TCHAR*, FLinearColor> Tints[] = {
		{ TEXT("M_Clay_Skin"), DNILooks::Chosen(Look, EDNILook::Skin).Colour },
		{ TEXT("M_Clay_Hair"), DNILooks::Chosen(Look, EDNILook::HairColour).Colour },
		{ TEXT("M_Clay_Shirt"), Shirt.Colour },
		{ TEXT("M_Clay_Patch"), Shirt.Accent },
		{ TEXT("M_Clay_Cloth"), Overalls.Colour },
		{ TEXT("M_Clay_Stitch"), Overalls.Accent },
		{ TEXT("M_Clay_Boot"), Boots.Colour },
		{ TEXT("M_Clay_Lace"), Boots.Accent } };
	const TArray<FName> Slots = Part->GetMaterialSlotNames();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const FString Slot = Slots[Index].ToString();
		for (const auto& Tint : Tints)
		{
			if (Slot.StartsWith(Tint.Key))
			{
				if (UMaterialInstanceDynamic* Material = Part->CreateAndSetMaterialInstanceDynamic(Index))
				{
					// Beta 3 (the user: "the exposure is so high ... it looks so AI"): picked colours were used at full albedo on spotless
					// clay. A little less albedo and a little more of Astra's own grime map reads as worn work clothes, not a render.
					const bool bSkin = Slot.StartsWith(TEXT("M_Clay_Skin"));
					Material->SetVectorParameterValue(TEXT("Tint"), Tint.Value * (bSkin ? 0.9f : 0.82f));
					Material->SetScalarParameterValue(TEXT("Grime"), bSkin ? 0.6f : 0.85f);
				}
			}
		}
	}
}

ADNIFarmer::ADNIFarmer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Body = CreateDefaultSubobject<UDNIFarmerBody>(TEXT("Body"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);
}

void ADNIFarmer::SetAppearance(const FDNIAppearance& Look)
{
	Body->SetAppearance(Look);
}

void ADNIFarmer::Act(FName Clip)
{
	Body->Play(Clip);
	NextFidget = Clock + FMath::FRandRange(8.f, 13.f);
}

void ADNIFarmer::Wave() { Act(TEXT("Wave")); }

void ADNIFarmer::React(EDNILook Changed)
{
	switch (Changed)
	{
	case EDNILook::Hair:
	case EDNILook::HairColour:
	case EDNILook::Hat:
		Act(TEXT("WipeBrow"));
		break;
	case EDNILook::Shirt:
	case EDNILook::Overalls:
	case EDNILook::Boots:
		// A look down at the new clothes.
		LookDownUntil = Clock + 1.6f;
		NextFidget = Clock + FMath::FRandRange(8.f, 13.f);
		break;
	case EDNILook::Build:
		Act(TEXT("Stretch"));
		break;
	default:
		Act(TEXT("Point"));
		break;
	}
}

void ADNIFarmer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Clock += DeltaTime;
	if (Clock >= NextFidget && Body->GetPlaying().IsNone())
	{
		const TCHAR* const Fidgets[] = { TEXT("LookAround"), TEXT("Stretch"), TEXT("WipeBrow"), TEXT("LookAround") };
		Act(Fidgets[FMath::RandHelper(UE_ARRAY_COUNT(Fidgets))]);
	}
	const FName Playing = Body->GetPlaying();
	if (Clock < LookDownUntil)
	{
		Body->SetLookTarget(GetActorLocation() + GetActorForwardVector() * 35.f, 1.f);
	}
	else
	{
		// Looking round, or across the body, the clip has the head; otherwise he keeps an eye on the camera.
		Body->SetLookTarget(LookTarget, Playing == TEXT("LookAround") || Playing == TEXT("Stretch") ? 0.f : 1.f);
	}
}

#if !UE_BUILD_SHIPPING
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
namespace
{
	// Pictures: "DNI.Farmer.Play Stretch" plays a clip on every farmer body in the world (menu farmer and the player's own).
	FAutoConsoleCommandWithWorldAndArgs CmdFarmerPlay(TEXT("DNI.Farmer.Play"), TEXT("DNI.Farmer.Play <Clip> [freeze seconds]: plays a clip once on every farmer body, or holds it at that time (Play None frees)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || Args.Num() < 1)
			{
				return;
			}
			int32 Count = 0;
			for (TObjectIterator<UDNIFarmerBody> It; It; ++It)
			{
				if (It->GetWorld() != World)
				{
					continue;
				}
				const bool bOk = Args.Num() > 1 ? It->Freeze(FName(*Args[0]), FCString::Atof(*Args[1])) : (It->Freeze(NAME_None, 0.f), It->Play(FName(*Args[0])));
				if (bOk)
				{
					++Count;
				}
			}
			UE_LOG(LogDNI, Display, TEXT("[Farmer] %s on %d bodies"), *Args[0], Count);
		}));
}
#endif
