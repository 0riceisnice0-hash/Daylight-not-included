#include "Valley/DNIValleyHouse.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Valley/DNIValleyLook.h"

namespace
{
	const TCHAR* TypeName(EDNIHouseType Type)
	{
		switch (Type)
		{
		case EDNIHouseType::HouseB: return TEXT("HouseB");
		case EDNIHouseType::Terrace: return TEXT("Terrace");
		case EDNIHouseType::Shed: return TEXT("Shed");
		case EDNIHouseType::MarketHut: return TEXT("MarketHut");
		default: return TEXT("HouseA");
		}
	}

	int32 CurrentStyle()
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("dni.Look.Style"));
		return Var && Var->GetInt() == 1 ? 1 : 0;
	}
}

ADNIValleyHouse::ADNIValleyHouse()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	for (TObjectPtr<UStaticMeshComponent>* Slot : { &Natural, &Calm })
	{
		*Slot = CreateDefaultSubobject<UStaticMeshComponent>(Slot == &Natural ? TEXT("Natural") : TEXT("Calm"));
		(*Slot)->SetupAttachment(RootComponent);
		(*Slot)->SetMobility(EComponentMobility::Static);
		(*Slot)->SetCollisionProfileName(TEXT("BlockAll"));
	}
}

FLinearColor ADNIValleyHouse::PaintColour(EDNIHousePaint Paint, int32 Seed)
{
	// Linear. Weathered traditional paints, never toy-bright; white stays well under snow so snow still reads as the brightest thing.
	FLinearColor C;
	switch (Paint)
	{
	case EDNIHousePaint::Ochre: C = FLinearColor(0.40f, 0.235f, 0.06f); break;
	case EDNIHousePaint::White: C = FLinearColor(0.60f, 0.595f, 0.56f); break;
	case EDNIHousePaint::DarkStain: C = FLinearColor(0.040f, 0.030f, 0.022f); break;
	case EDNIHousePaint::GreyGreen: C = FLinearColor(0.13f, 0.155f, 0.14f); break;
	case EDNIHousePaint::PaleYellow: C = FLinearColor(0.52f, 0.44f, 0.22f); break;
	default: C = FLinearColor(0.20f, 0.030f, 0.022f); break;
	}
	const uint32 H = static_cast<uint32>(Seed) * 2654435761u;
	const float Shade = 0.90f + 0.20f * ((H & 0xFFFF) / 65535.f);
	const float Warm = 0.97f + 0.06f * (((H >> 16) & 0xFFFF) / 65535.f);
	return FLinearColor(C.R * Shade * Warm, C.G * Shade, C.B * Shade / Warm);
}

void ADNIValleyHouse::Refresh()
{
	const auto Load = [this](const TCHAR* Variant)
	{
		const FString Name = FString::Printf(TEXT("SM_VH_%s_%s"), TypeName(Type), Variant);
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Valley/Env/Meshes/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UStaticMesh* N = Load(TEXT("N"));
	UStaticMesh* S = Load(TEXT("S"));
	if (!S)
	{
		S = N;   // no simplified variant yet: show the naturalistic one rather than nothing
	}
	// Meshes are only (re)assigned while not playing; in game only visibility and collision change.
	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		Natural->SetStaticMesh(N);
		Calm->SetStaticMesh(S);
	}
	else if (Natural->GetStaticMesh() != N || Calm->GetStaticMesh() != S)
	{
		// Spawned while playing: a static component cannot take a mesh then, so these become movable.
		Natural->SetMobility(EComponentMobility::Movable);
		Calm->SetMobility(EComponentMobility::Movable);
		Natural->SetStaticMesh(N);
		Calm->SetStaticMesh(S);
	}
	const int32 Style = CurrentStyle();
	ShownStyle = Style;
	Natural->SetVisibility(Style == 0);
	Calm->SetVisibility(Style == 1);
	Natural->SetCollisionEnabled(Style == 0 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Calm->SetCollisionEnabled(Style == 1 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	const FLinearColor C = Paint == EDNIHousePaint::Custom ? CustomPaint : PaintColour(Paint, Seed);
	for (UStaticMeshComponent* Body : { Natural.Get(), Calm.Get() })
	{
		Body->SetCustomPrimitiveDataFloat(0, C.R);
		Body->SetCustomPrimitiveDataFloat(1, C.G);
		Body->SetCustomPrimitiveDataFloat(2, C.B);
	}
}

void ADNIValleyHouse::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Refresh();
}

void ADNIValleyHouse::BeginPlay()
{
	Super::BeginPlay();
	Refresh();
	CVarHandle = IConsoleManager::Get().RegisterConsoleVariableSink_Handle(FConsoleCommandDelegate::CreateWeakLambda(this, [this]()
	{
		if (CurrentStyle() != ShownStyle)
		{
			Refresh();
		}
	}));
}

void ADNIValleyHouse::EndPlay(const EEndPlayReason::Type Reason)
{
	IConsoleManager::Get().UnregisterConsoleVariableSink_Handle(CVarHandle);
	Super::EndPlay(Reason);
}
