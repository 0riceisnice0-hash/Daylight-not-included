#include "Home/DNIHome.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout3.h"
#include "Engine/World.h"
#include "Home/DNICaveCat.h"
#include "Home/DNIHomeCritters.h"
#include "Home/DNIHomeSubsystem.h"
#include "Home/DNILiftHouse.h"
#include "Home/DNIMineCorner.h"
#include "Home/DNITunnelDressing.h"
#include "Home/DNIWallDresser.h"
#include "Player/DNIArt.h"

#define LOCTEXT_NAMESPACE "DNIHome"

// Hut-local layout, cm. Origin is the hut's floor centre; the door is at -X, the back wall at x = +260.
namespace
{
	const FVector BedAt(150.f, -200.f, 8.f);
	const FVector StoveAt(200.f, 235.f, 8.f);
	const FVector ShelvesAt(232.f, 0.f, 8.f);
	const FVector RugAt(-20.f, 0.f, 8.f);
	const FVector BenchAt(20.f, 285.f, 8.f);
}

ADNIHome::ADNIHome()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	AddPart(TEXT("Deck"), TEXT("SM_Home_Deck"), FVector(-95.f, 0.f, -1.f));
	AddPart(TEXT("Hut"), TEXT("SM_Home_Hut"), FVector::ZeroVector);
	AddPart(TEXT("Bed"), TEXT("SM_Home_Bed"), BedAt);
	AddPart(TEXT("Stove"), TEXT("SM_Home_Stove"), StoveAt);
	AddPart(TEXT("Shelves"), TEXT("SM_Home_Shelves"), ShelvesAt);
	AddPart(TEXT("Rug"), TEXT("SM_Home_Rug"), RugAt, 0.f, false);
	AddPart(TEXT("Workbench"), TEXT("SM_Home_Workbench"), BenchAt, 90.f);
	AddPart(TEXT("Mailbox"), TEXT("SM_Home_Mailbox"), FVector(-300.f, 395.f, 0.f));
	AddPart(TEXT("LanternPostL"), TEXT("SM_Home_LanternPost"), FVector(-430.f, -250.f, 0.f), 0.f, false);
	AddPart(TEXT("LanternPostR"), TEXT("SM_Home_LanternPost"), FVector(-430.f, 250.f, 0.f), 0.f, false);
	// CRAFT (V5): scanned Poly Haven "hanging_industrial_lamp" (CC0, Art/sourced): enamel shade on a cable, 134 cm from hook to shade rim.
	// One inside from the ridge beam, one under the porch roof over the door: the hut's warm practicals. Old lantern if not imported.
	AddPart(TEXT("LampRidge"), TEXT("SM_PH_hanging_industrial_lamp"), FVector(0.f, 0.f, 362.f), 0.f, false);
	AddPart(TEXT("LampPorch"), TEXT("SM_PH_hanging_industrial_lamp"), FVector(-330.f, 0.f, 356.f), 0.f, false);
	// Cozy touches: a woodpile against the side wall, a washing line, a doormat and a fern by the door.
	AddPart(TEXT("Woodpile"), TEXT("SM_Home_Woodpile"), FVector(-60.f, -345.f, 0.f), -90.f);
	AddPart(TEXT("WashingLine"), TEXT("SM_Home_WashingLine"), FVector(0.f, 405.f, 0.f), 90.f, false);
	AddPart(TEXT("Doormat"), TEXT("SM_Home_Doormat"), FVector(-352.f, 0.f, 0.f), 0.f, false);
	// Crates and barrels, so the yard looks lived in: by the chute, the lift and the spring.
	AddPart(TEXT("CrateA"), TEXT("SM_Home_Crate"), FVector(-610.f, -540.f, 0.f), 12.f);
	AddPart(TEXT("CrateB"), TEXT("SM_Home_Crate"), FVector(-560.f, -480.f, 0.f), -20.f);
	AddPart(TEXT("BarrelA"), TEXT("SM_Home_Barrel"), FVector(-640.f, -450.f, 0.f));
	AddPart(TEXT("BarrelB"), TEXT("SM_Home_Barrel"), FVector(-430.f, 330.f, 0.f));
	AddPart(TEXT("BarrelC"), TEXT("SM_Home_Barrel"), FVector(-300.f, -470.f, 0.f));
	AddPart(TEXT("CrateD"), TEXT("SM_Home_Crate"), FVector(-250.f, -520.f, 0.f), 70.f);
	AddPart(TEXT("FernPot"), TEXT("SM_Home_FernPot"), FVector(-330.f, -92.f, 0.f), 25.f);
	// Lived-in dressing from FACTORYART's decor set (wave 4 and 5). Hut-local; wall pieces face into the room.
	AddPart(TEXT("SeedRack"), TEXT("SM_Decor_SeedRack"), FVector(258.f, 157.f, 8.f), 0.f, false);
	AddPart(TEXT("WallClock"), TEXT("SM_Decor_WallClock"), FVector(258.f, -200.f, 215.f), 0.f, false);
	AddPart(TEXT("ToolBoard"), TEXT("SM_Decor_ToolBoard"), FVector(-190.f, 313.f, 95.f), 90.f, false);
	AddPart(TEXT("Armchair"), TEXT("SM_Decor_Armchair"), FVector(90.f, 120.f, 8.f), 218.f, false);
	AddPart(TEXT("Kettle"), TEXT("SM_Decor_Kettle"), FVector(150.f, 262.f, 8.f), 0.f, false);
	AddPart(TEXT("Radio"), TEXT("SM_Decor_Radio"), FVector(20.f, 285.f, 98.f), 90.f, false);
	AddPart(TEXT("HerbBundle"), TEXT("SM_Decor_HerbBundle"), FVector(80.f, 170.f, 236.f), 0.f, false);
	AddPart(TEXT("WindowBox"), TEXT("SM_Decor_WindowBox"), FVector(-385.f, -110.f, 0.f), 0.f, false);
	// CRAFT (V5): scanned Poly Haven props (CC0), sparingly: a steel toolbox on the workbench, a jerrycan by the porch post.
	// (A second mailbox and a crate balanced on a crate are gone: clutter.)
	AddPart(TEXT("Toolbox"), TEXT("SM_PH_metal_toolbox"), FVector(-45.f, 288.f, 98.f), 100.f, false);
	AddPart(TEXT("Jerrycan"), TEXT("SM_PH_metal_jerrycan"), FVector(-375.f, 300.f, 0.f), 70.f, false);

	BedBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BedBox"));
	BedBox->SetupAttachment(Root);
	BedBox->SetRelativeLocation(BedAt + FVector(0.f, 0.f, 40.f));
	BedBox->InitBoxExtent(FVector(104.f, 54.f, 40.f));
	BedBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BedBox->SetCollisionObjectType(ECC_WorldDynamic);
	BedBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	BedBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Fence = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Fence"));
	Fence->SetupAttachment(Root);
	Fence->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fence->SetMobility(EComponentMobility::Movable);

	// CRAFT (Beta 3): practical light, not floodlights. The old values (300/150/170/130 cd) blew the hut out to one lemon yellow.
	// The lamps sit where the lantern meshes hang (timber hut: ridge beam and tie beams), and the ridge and the two front lamps cast
	// shadows so the framing draws itself on the boards.
	// V5: two shaded bulbs (just under each lamp's shade) instead of three lanterns; posts dimmer so the porch lamp leads.
	Lights.Add(AddLight(TEXT("LightRidge"), FVector(0.f, 0.f, 362.f - 128.f), 48.f, 600.f, FLinearColor(1.f, 0.62f, 0.32f), true));
	Lights.Add(AddLight(TEXT("LightPorch"), FVector(-330.f, 0.f, 356.f - 128.f), 40.f, 620.f, FLinearColor(1.f, 0.62f, 0.32f), true));
	Lights.Add(AddLight(TEXT("LightPostL"), FVector(-430.f, -250.f, 160.f), 16.f, 420.f, FLinearColor(1.f, 0.58f, 0.27f), false));
	Lights.Add(AddLight(TEXT("LightPostR"), FVector(-430.f, 250.f, 160.f), 16.f, 420.f, FLinearColor(1.f, 0.58f, 0.27f), false));
	StoveGlow = AddLight(TEXT("StoveGlow"), StoveAt + FVector(-12.f, -14.f, 34.f), 28.f, 320.f, FLinearColor(1.f, 0.42f, 0.14f), false);
	Lights.Add(StoveGlow);
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		LightBase.Add(Lights[i]->Intensity);
		LightSeed.Add(1.7f * i + 0.3f);
	}
}

UStaticMeshComponent* ADNIHome::AddPart(const TCHAR* Name, const TCHAR* Mesh, FVector Loc, float Yaw, bool bCollide)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetupAttachment(Root);
	MeshParts.Emplace(C, Mesh);
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	C->SetMobility(EComponentMobility::Movable);
	if (!bCollide)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	return C;
}

UPointLightComponent* ADNIHome::AddLight(const TCHAR* Name, FVector Loc, float Intensity, float Radius, FLinearColor Colour, bool bShadow)
{
	UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
	L->SetupAttachment(Root);
	L->SetRelativeLocation(Loc);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Intensity);
	L->SetAttenuationRadius(Radius);
	L->SetLightColor(Colour);
	L->SetSourceRadius(9.f);
	L->SetSoftSourceRadius(20.f);
	L->SetCastShadows(bShadow);
	L->SetMobility(EComponentMobility::Movable);
	return L;
}

FVector ADNIHome::GetWakePoint() const
{
	return Local(BedAt.X - 120.f, BedAt.Y, 6.f);
}

void ADNIHome::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (GetWorld() && !GetWorld()->IsGameWorld())
	{
		LoadMeshes();
	}
}

void ADNIHome::LoadMeshes()
{
	// A placed actor is constructed before its mesh render data may be ready.
	for (const auto& Part : MeshParts)
	{
		if (!Part.Key->GetStaticMesh())
		{
			UStaticMesh* M = DNIArt::Mesh(Part.Value);
			if (!M && FCString::Strncmp(Part.Value, TEXT("SM_PH_hanging"), 13) == 0)
			{
				M = DNIArt::Mesh(TEXT("SM_Home_Lantern"));  // scanned prop not imported yet (Art/home/craft_mats.py)
			}
			DNIArt::SetMesh(Part.Key, M);
		}
	}
	if (!Fence->GetStaticMesh())
	{
		DNIArt::SetMesh(Fence, DNIArt::Mesh(TEXT("SM_Home_FenceSeg")));
	}
}

void ADNIHome::BeginPlay()
{
	Super::BeginPlay();
	LoadMeshes();
	// A map saved before the light set changed carries a stale Lights list (null slots crashed every start, 20 Dec 22:10; CAVE
	// found it). Rebuild it and the base intensities from the lights this actor really has, so the two lists always match.
	{
		TArray<UPointLightComponent*> Have;
		GetComponents<UPointLightComponent>(Have);
		Lights.Reset();
		LightBase.Reset();
		for (UPointLightComponent* L : Have)
		{
			Lights.Add(L);
			LightBase.Add(L->Intensity);
		}
	}
	for (UPointLightComponent* L : Lights)
	{
		L->SetVisibility(bOwnLights);
	}
	if (bBuildFence)
	{
		BuildFence();
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The cat's favourite places, world space.
	if (bSpawnCat)
	{
		TArray<FDNICatSpot> Spots;
		auto Add = [&](FVector L, float Base, float Yaw)
		{
			FDNICatSpot S;
			S.Location = Local(L.X, L.Y, L.Z);
			S.Base = Base;
			S.Yaw = Yaw + GetActorRotation().Yaw;
			Spots.Add(S);
		};
		Add(FVector(150.f, 175.f, 8.f), 10.f, 200.f);     // in front of the stove
		Add(FVector(120.f, -200.f, 55.f), 9.f, 20.f);     // on the quilt
		Add(RugAt + FVector(0.f, 40.f, 2.f), 7.f, 150.f); // the rug
		Add(FVector(-330.f, -110.f, 0.f), 5.f, 80.f);     // lantern pool outside the door
		Add(FVector(-80.f, 220.f, 8.f), 4.f, 250.f);      // under the workbench window

		{
			// A warm patch in the mirror's beam on the floor: the cat naps in the Sunspot now and then.
			FDNICatSpot Beam;
			Beam.Location = DNIHollow::SunspotCentre + FVector(-60.f, 20.f, 0.f);
			Beam.Base = 6.f;
			Beam.Yaw = 200.f;
			Beam.Whim = 6.f;
			Spots.Add(Beam);
		}

		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADNICaveCat* Cat = World->SpawnActor<ADNICaveCat>(Spots[0].Location, FRotator::ZeroRotator, P))
		{
			const FVector Min = Local(-255.f, -315.f), Max = Local(255.f, 315.f);
			Cat->Configure(Spots, FBox(FVector(FMath::Min(Min.X, Max.X), FMath::Min(Min.Y, Max.Y), -100.f), FVector(FMath::Max(Min.X, Max.X), FMath::Max(Min.Y, Max.Y), 500.f)), Local(-320.f, 0.f, 0.f));
		}
	}
	if (bSpawnMoths)
	{
		FActorSpawnParameters P;
		if (ADNIHomeCritters* Moths = World->SpawnActor<ADNIHomeCritters>(GetActorLocation(), FRotator::ZeroRotator, P))
		{
			Moths->SetCentres({ Local(-430.f, -250.f, 175.f), Local(-430.f, 250.f, 175.f), Local(0.f, 0.f, 300.f) });
		}
	}
	if (bSpawnWallDressing)
	{
		FActorSpawnParameters T;
		World->SpawnActor<ADNITunnelDressing>(FVector::ZeroVector, FRotator::ZeroRotator, T);
		FActorSpawnParameters P;
		World->SpawnActor<ADNIWallDresser>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		World->SpawnActor<ADNIMineCorner>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		World->SpawnActor<ADNILiftHouse>(FVector(DNIHollow::LiftPos.X, DNIHollow::LiftPos.Y, DNIHollow::ShaftTopZ), FRotator::ZeroRotator, P);
	}
}

void ADNIHome::BuildFence()
{
	using namespace DNIHollow;
	const FRect2 Z = HomeZone;
	const FTransform Inv = GetActorTransform().Inverse();
	auto Add = [&](float X, float Y, float Yaw)
	{
		Fence->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, 0.f)) * Inv, true);
	};
	// -X edge (towards the farm): gaps for the sell chute belt and for walking in by the door.
	for (float Y = Z.MinY + 50.f; Y < Z.MaxY; Y += 100.f)
	{
		const bool bChute = Y > 1100.f && Y < 1400.f;
		const bool bDoor = Y > 1600.f && Y < 1900.f;
		if (!bChute && !bDoor)
		{
			Add(Z.MinX, Y, 0.f);
		}
	}
	// -Y edge (south): a gap to walk in.
	for (float X = Z.MinX + 50.f; X < Z.MaxX; X += 100.f)
	{
		if (!(X > 2500.f && X < 2800.f))
		{
			Add(X, Z.MinY, 90.f);
		}
	}
}

void ADNIHome::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	if (!bOwnLights)
	{
		return;
	}
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		const float S = LightSeed[i];
		const float Flicker = 1.f + 0.05f * FMath::Sin(Clock * 1.3f + S) + 0.03f * FMath::Sin(Clock * 7.9f + S * 3.f);
		const float Stove = Lights[i] == StoveGlow ? 1.f + 0.18f * FMath::Sin(Clock * 9.f + S) * FMath::Sin(Clock * 2.3f) : 1.f;
		Lights[i]->SetIntensity(LightBase[i] * Flicker * Stove);
	}
}

FText ADNIHome::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Part == BedBox ? LOCTEXT("Rest", "Rest (saves the farm)") : FText::GetEmpty();
}

void ADNIHome::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	if (Part != BedBox)
	{
		return;
	}
	if (UDNIHomeSubsystem* Home = UDNIHomeSubsystem::Get(this))
	{
		const FVector Wake = GetWakePoint();
		Home->Rest(Player, Wake, GetActorRotation().Yaw);
	}
}

#undef LOCTEXT_NAMESPACE
