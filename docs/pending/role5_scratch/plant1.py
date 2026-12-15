import os
os.chdir(r'C:\Users\zacpl\Desktop\Daylight Not Included\Source\DNI')
def sub(s, a, b, n=-1):
    assert a in s, a[:80]
    return s.replace(a, b, n) if n > 0 else s.replace(a, b)
p='Crops/DNICropPlant.h';s=open(p).read()
s=sub(s,'''#include "Core/DNITypes.h"
''','''#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
''')
s=sub(s,'''class UBoxComponent;
''','''class UBoxComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
''')
a=s.index('/**\n * One tomato plant.');b=s.index('UCLASS()',a)
s=s[:a]+'''/**
 * One planting spot and, once seeded, the tomato plant on it. Growth only rises while light lands on the receptor box,
 * which is fitted to the visible plant, and the soil is wet. Spawned at soil level by ADNICropBed, which also saves it.
 */
'''+s[b:]
s=sub(s,'public AActor, public IDNILightReceiver','public AActor, public IDNILightReceiver, public IDNIInteractable')
s=sub(s,'''	// Read-only state
''','''	// IDNIInteractable
	virtual FText GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const override;
	virtual void Interact(APawn* Player, UPrimitiveComponent* Part) override;

	/** Uses one seed from the player's bag. */
	bool PlantSeed(APawn* Player);
	/** Amount is a share of a fully soaked spot. */
	void AddWater(float Amount);
	/** For ADNICropBed. */
	void SaveSpot(FArchive& Ar);
	/** Anything planted anywhere, ripe or not: plants fruit again and again, so one is enough to keep a farm alive. */
	static bool AnyPlanted(const UWorld* World);

	// Read-only state
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsPlanted() const { return bPlanted; }
	/** 0 bone dry .. 1 soaked. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") float GetMoisture() const { return Moisture; }
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsWet() const { return Moisture > DryBelow; }
	/** Light and water are both here, and there is something left to grow. */
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") bool IsGrowing() const;
	UFUNCTION(BlueprintPure, Category = "DNI|Crop") int32 GetRipeFruitCount() const;
	/** The ripe fruit closest to where this player looks, or INDEX_NONE. */
	int32 FindFruitFor(const APawn* Player) const;
''',1)
a=s.index('	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToRipen');b=s.index('	/** SM_Tomato_S0..S3.')
s=s[:a]+'''	/** Seed to ripe in full light and wet soil. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToRipen = 40.f;
	/** A picked fruit to the next ripe one in its place. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToRegrow = 30.f;
	/** Soaked to bone dry. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float SecondsToDry = 100.f;
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float DryBelow = 0.12f;
	/** Less than this is a stray ray. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float MinIntensity = 0.012f;
	/** At and above this the plant grows at full speed. The hand mirror gives a centred seedling about 0.17. */
	UPROPERTY(EditAnywhere, Category = "DNI|Crop") float FullIntensity = 0.18f;

'''+s[b:]
s=sub(s,'''		bool bPicked = false;
		/** Seconds since picking; the fruit flies to the picker, then hides. */
		float FlightTime = 0.f;
''','''		/** 0 not there yet .. 1 ripe. Follows Growth the first time, then counts up by itself after each picking. */
		float Phase = 0.f;
		bool bRegrowing = false;
		/** Seconds since picking while it flies to the picker, or negative. */
		float FlightTime = -1.f;
''')
s=sub(s,'''	void UpdateReceptor();
''','''	void UpdateReceptor();
	void UpdateSoil();
	void UpdateMarkers(float DeltaSeconds);
	void RefreshAll();
''')
s=sub(s,'''	UPROPERTY() TObjectPtr<UStaticMesh> GreyboxPlant;''','''	/** What the player looks at: the whole spot, front to back, as tall as the plant. */
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UBoxComponent> LookTarget;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SeedHole;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UDecalComponent> WetPatch;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> DropMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UStaticMeshComponent> SunMarker;
	UPROPERTY(VisibleAnywhere, Category = "DNI") TObjectPtr<UInstancedStaticMeshComponent> Sparkles;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WetMaterial;

	UPROPERTY() TObjectPtr<UStaticMesh> GreyboxPlant;''')
s=sub(s,'''	TArray<FFruit> Fruits;
''','''	TArray<FFruit> Fruits;
	bool bPlanted = false;
	float Moisture = 0.f;
''')
a=s.index('	float Vigour = 0.f;');b=s.index('\n',a)+1
s=s[:a]+'''	float Vigour = 0.f;        // 0 still .. 1 swaying and breathing: light and water
	float Firmness = 0.f;      // 0 drooping from thirst .. 1 upright
	FVector2D Lean = FVector2D::ZeroVector;      // world XY, degrees: towards the light it has been getting
	FVector2D LightFrom = FVector2D::ZeroVector; // world XY: where the light comes from right now
	float NearPlayer = 0.f;    // eases the markers in and out
'''+s[b:]
s=sub(s,'''	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PickSound;
''','''	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PickSound;
	UPROPERTY(EditAnywhere, Category = "DNI|Sound") TObjectPtr<USoundBase> PlantSound;
''')
open(p,'w').write(s)

p='Crops/DNICropPlant.cpp';s=open(p).read()
s=sub(s,'''#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNILayout.h"
''','''#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
''')
s=sub(s,'''#include "Engine/World.h"
#include "GameFramework/Pawn.h"
''','''#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
''')
s=sub(s,'''#include "Optics/DNIOpticsSubsystem.h"
''','''#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIArt.h"
#include "Player/DNIHUD.h"
''')
s=sub(s,'''#include "UObject/ConstructorHelpers.h"
''','''#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "DNICrop"
''')
a=s.index('	constexpr float FruitSwellStart');b=s.index('	constexpr float PickPopTime')
s=s[:a]+'''	/** Growth at which the first fruit shows; from here to ripe is a fruit's whole life. */
	constexpr float FruitStart = 0.78f;
	constexpr float FruitSwellEnd = 0.68f;
	constexpr float FruitRedStart = 0.40f;
	constexpr float FruitStagger = 0.05f;

	constexpr float MaxLean = 13.f;
	constexpr double MarkerRange = 330.0;
	constexpr int32 SparkleCount = 6;

'''+s[b:]
s=sub(s,'''	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(SoilRoot);
''','''	LookTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("LookTarget"));
	LookTarget->SetupAttachment(SoilRoot);
	LookTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	LookTarget->SetCollisionObjectType(ECC_WorldDynamic);
	LookTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
	LookTarget->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	LookTarget->SetGenerateOverlapEvents(false);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(SoilRoot);

	WetPatch = CreateDefaultSubobject<UDecalComponent>(TEXT("WetPatch"));
	WetPatch->SetupAttachment(SoilRoot);
	WetPatch->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
	WetPatch->DecalSize = FVector(14.0, 30.0, 43.0);
	WetPatch->SetVisibility(false);
''')
s=sub(s,'''		Mesh->SetGenerateOverlapEvents(false);
		return Mesh;
	};''','''		Mesh->SetGenerateOverlapEvents(false);
		// Wet soil is a decal; leaves hanging over it stay clean.
		Mesh->SetReceivesDecals(false);
		return Mesh;
	};
	SeedHole = MakeMesh(TEXT("SeedHole"));
	SeedHole->SetupAttachment(SoilRoot);
	SeedHole->SetReceivesDecals(true);
	DropMarker = MakeMesh(TEXT("DropMarker"));
	SunMarker = MakeMesh(TEXT("SunMarker"));
	for (UStaticMeshComponent* Marker : { DropMarker.Get(), SunMarker.Get() })
	{
		Marker->SetupAttachment(SoilRoot);
		Marker->SetCastShadow(false);
		Marker->SetVisibility(false);
	}
	Sparkles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparkles"));
	Sparkles->SetupAttachment(SoilRoot);
	Sparkles->SetMobility(EComponentMobility::Movable);
	Sparkles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sparkles->SetCastShadow(false);
	Sparkles->SetVisibility(false);
''',1)
a=s.index('void ADNICropPlant::OnConstruction');b=s.index('void ADNICropPlant::ApplyArt()')
s=s[:a]+'''void ADNICropPlant::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	RefreshAll();
}

void ADNICropPlant::RefreshAll()
{
	UpdatePlantVisual();
	UpdateFruit(0.f);
	UpdateReceptor();
	UpdateSoil();
}

'''+s[b:]
s=sub(s,'''void ADNICropPlant::ApplyArt()
{
''','''void ADNICropPlant::ApplyArt()
{
	StageMeshes.SetNum(StageCount);
	for (int32 i = 0; i < StageCount; ++i)
	{
		if (!StageMeshes[i])
		{
			StageMeshes[i] = DNIArt::Mesh(*FString::Printf(TEXT("SM_Tomato_S%d"), i));
		}
	}
	if (!FruitMesh)
	{
		FruitMesh = DNIArt::Mesh(TEXT("SM_Tomato_Fruit"));
	}
	const auto Dress = [this](UStaticMeshComponent* Component, const TCHAR* Name, double GreySize)
	{
		UStaticMesh* Mesh = DNIArt::Mesh(Name);
		Component->SetStaticMesh(Mesh ? Mesh : GreyboxFruit.Get());
		Component->SetRelativeScale3D(FVector(Mesh ? 1.0 : GreySize / 100.0));
	};
	Dress(SeedHole, TEXT("SM_SeedHole"), 8.0);
	Dress(DropMarker, TEXT("SM_Marker_Drop"), 6.0);
	Dress(SunMarker, TEXT("SM_Marker_Sun"), 6.0);
	Sparkles->SetStaticMesh(GreyboxFruit);
	if (UMaterialInterface* Glint = DNIArt::Material(TEXT("M_DNI_Glint"), TEXT("Tools/")))
	{
		Sparkles->SetMaterial(0, Glint);
	}

''')
d=os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\zacpl\AppData\Local\Temp\claude\s\575876036419\scratchpad'
part=open(os.path.join(d,'plant_mid.txt')).read().split('=====\n')
a=s.index('void ADNICropPlant::BeginPlay()');b=s.index('void ADNICropPlant::EndPlay')
s=s[:a]+part[0]+s[b:]
a=s.index('void ADNICropPlant::ReceiveLight');b=s.index('float ADNICropPlant::HeightAtGrowth')
s=s[:a]+part[1]+s[b:]
s=sub(s,'		const bool bVisible = Open > 0.02f;','		const bool bVisible = bPlanted && Open > 0.02f;')
a=s.index('		if (!Fruit.bPicked)\n');b=s.index('		// Ends just under the view')
s=s[:a]+part[2]+s[b:]
a=s.index('void ADNICropPlant::UpdateReceptor()');b=s.index('FBox ADNICropPlant::GetReceptorBounds')
s=s[:a]+part[3]+s[b:]
a=s.index('bool ADNICropPlant::CanPickFruit');b=s.index('void ADNICropPlant::PlayAt')
s=s[:a]+part[4]+s[b:]
s+='\n#undef LOCTEXT_NAMESPACE\n'
open(p,'w').write(s)
print('ok')
