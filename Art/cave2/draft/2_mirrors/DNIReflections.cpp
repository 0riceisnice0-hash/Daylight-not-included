#include "Optics/DNIReflections.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Optics/DNIBeamVisuals.h"
#include "Optics/DNIHandMirrorComponent.h"
#include "Optics/DNIMirror.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

static TAutoConsoleVariable<int32> CVarMirrorSize(TEXT("dni.Mirror.Size"), 768, TEXT("Height in pixels of the nearest mirror's picture. 0 = no true mirror."), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarMirrorEvery(TEXT("dni.Mirror.Every"), 1, TEXT("Draw the mirror picture every this many frames."), ECVF_Scalability);
static TAutoConsoleVariable<float> CVarMirrorRange(TEXT("dni.Mirror.Range"), 1400.f, TEXT("Mirrors further away than this (cm) use ordinary reflections."), ECVF_Scalability);

namespace
{
	const TCHAR* MirrorPath = TEXT("/Game/Materials/Light/M_DNI_Mirror.M_DNI_Mirror");
	const TCHAR* CollectionPath = TEXT("/Game/Materials/Light/MPC_DNI_Light.MPC_DNI_Light");
	const FName GlassSlot(TEXT("M_Glass_Mirror"));
	/** Frames between choosing a mirror and drawing it, so the farmer's body can wake up first. */
	constexpr int32 LeadFrames = 5;
	constexpr float BodyLinger = 0.5f;
	constexpr float FadeSeconds = 0.18f;
}

bool DNIReflections::WantsPlayerBody(const UWorld* World)
{
	const UDNIReflectionSubsystem* Reflections = World ? World->GetSubsystem<UDNIReflectionSubsystem>() : nullptr;
	return Reflections && Reflections->WantsPlayerBody();
}

FVector UDNIReflectionSubsystem::FGlass::Centre() const
{
	return Panel->GetComponentTransform().TransformPosition(FVector(Offset, 0.0, 0.0));
}

bool UDNIReflectionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDNIReflectionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIReflectionSubsystem, STATGROUP_Tickables);
}

void UDNIReflectionSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	GlassBase = LoadObject<UMaterialInterface>(nullptr, MirrorPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!GlassBase)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Holder = InWorld.SpawnActor<AActor>(Params);
	if (!Holder)
	{
		return;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Holder);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();

	Views.SetNum(2);
	for (FDNIMirrorView& View : Views)
	{
		View.Picture = NewObject<UTextureRenderTarget2D>(this);
		View.Picture->RenderTargetFormat = RTF_RGBA16f;
		View.Picture->ClearColor = FLinearColor::Black;
		View.Picture->AddressX = TA_Clamp;
		View.Picture->AddressY = TA_Clamp;
		View.Picture->InitAutoFormat(16, 16);

		USceneCaptureComponent2D* Capture = NewObject<USceneCaptureComponent2D>(Holder);
		View.Capture = Capture;
		Capture->SetupAttachment(Root);
		Capture->bCaptureEveryFrame = false;
		Capture->bCaptureOnMovement = false;
		Capture->bAlwaysPersistRenderingState = true;
		Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
		Capture->TextureTarget = View.Picture;
		Capture->bUseCustomProjectionMatrix = true;
		// The cave's own lamps and the beam light the picture. Everything slow stays in the main view.
		FEngineShowFlags& Show = Capture->ShowFlags;
		Show.SetLumenGlobalIllumination(false);
		Show.SetLumenReflections(false);
		Show.SetScreenSpaceReflections(false);
		Show.SetAmbientOcclusion(false);
		Show.SetDistanceFieldAO(false);
		Show.SetVolumetricFog(false);
		Show.SetMotionBlur(false);
		// Nothing would keep the sky out of the cave in this view.
		Show.SetSkyLighting(false);
		Capture->RegisterComponent();
	}
}

void UDNIReflectionSubsystem::Deinitialize()
{
	Views.Reset();
	Glasses.Reset();
	Super::Deinitialize();
}

void UDNIReflectionSubsystem::FindGlass()
{
	Glasses.Reset();
	const auto AddFrom = [this](const AActor* Owner, const FVector2D& HalfSize, double Offset)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const int32 Slot = Mesh->GetMaterialIndex(GlassSlot);
			if (Slot != INDEX_NONE)
			{
				Glasses.Add(FGlass{ Mesh, Slot, HalfSize, Offset });
				return;
			}
		}
	};
	for (TActorIterator<ADNIMirror> It(GetWorld()); It; ++It)
	{
		AddFrom(*It, It->GlassHalfSize, It->GlassOffset);
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (const APawn* Pawn = Player ? Player->GetPawn() : nullptr)
	{
		const UDNIHandMirrorComponent* Hand = Pawn->FindComponentByClass<UDNIHandMirrorComponent>();
		if (Hand)
		{
			TArray<USceneComponent*> Children;
			Hand->GetChildrenComponents(true, Children);
			for (USceneComponent* Child : Children)
			{
				UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Child);
				const int32 Slot = Mesh ? Mesh->GetMaterialIndex(GlassSlot) : INDEX_NONE;
				if (Slot != INDEX_NONE)
				{
					Glasses.Add(FGlass{ Mesh, Slot, Hand->GlassHalfSize, 0.0 });
				}
			}
		}
	}
}

float UDNIReflectionSubsystem::Score(const FGlass& Glass, const FVector& Eye, const FVector& Look, float TanHalfFov) const
{
	const UStaticMeshComponent* Panel = Glass.Panel.Get();
	if (!Panel || !Panel->IsVisible())
	{
		return 0.f;
	}
	const FVector Centre = Glass.Centre();
	const FVector ToGlass = Centre - Eye;
	const double Distance = ToGlass.Size();
	const double Range = FMath::Max(100.f, CVarMirrorRange.GetValueOnGameThread());
	// Seen edge on or from behind there is nothing to reflect.
	const double InFront = -(ToGlass | Panel->GetForwardVector());
	if (Distance > Range || InFront < 4.0 || InFront < Distance * 0.06)
	{
		return 0.f;
	}
	const double Size = Glass.HalfSize.Size();
	const double Ahead = ToGlass | Look;
	if (Ahead < -Size || (ToGlass - Look * Ahead).Size() > FMath::Max(Ahead, 0.0) * TanHalfFov * 1.25 + Size * 1.5)
	{
		return 0.f;
	}
	// About how large it looks, and fading out towards the limit so the last step is small.
	return static_cast<float>(Size * InFront / FMath::Square(FMath::Max(Distance, 20.0)) * (1.0 - FMath::SmoothStep(Range * 0.85, Range, Distance)));
}

void UDNIReflectionSubsystem::Attach(FDNIMirrorView& View, const FGlass& Glass)
{
	View.Panel = Glass.Panel;
	View.Slot = Glass.Slot;
	View.Age = 0;
	View.Blend = 0.f;
	View.Material = UMaterialInstanceDynamic::Create(GlassBase, this);
	View.Material->SetTextureParameterValue(TEXT("Picture"), View.Picture);
	View.Material->SetScalarParameterValue(TEXT("PictureBlend"), 0.f);
	Glass.Panel->SetMaterial(Glass.Slot, View.Material);
}

void UDNIReflectionSubsystem::Release(FDNIMirrorView& View)
{
	if (UStaticMeshComponent* Panel = View.Panel.Get())
	{
		// Somebody else may have dressed the glass since.
		if (Panel->GetMaterial(View.Slot) == View.Material)
		{
			Panel->SetMaterial(View.Slot, GlassBase);
		}
	}
	View.Panel.Reset();
	View.Material = nullptr;
	View.Blend = 0.f;
}

void UDNIReflectionSubsystem::Draw(FDNIMirrorView& View, const FGlass& Glass, const FVector& Eye)
{
	const int32 Height = FMath::Clamp(CVarMirrorSize.GetValueOnGameThread(), 128, 2048);
	const int32 Width = FMath::Clamp(FMath::RoundToInt32(Height * Glass.HalfSize.X / Glass.HalfSize.Y), 64, 2048);
	if (View.Picture->SizeX != Width || View.Picture->SizeY != Height)
	{
		View.Picture->ResizeTarget(Width, Height);
	}

	// The eye as the mirror sees it, looking out through the glass like a window. The glass is the near plane,
	// so whatever stands behind the mirror can never get into the picture.
	const FTransform& At = Glass.Panel->GetComponentTransform();
	const FVector Facing = At.GetUnitAxis(EAxis::X);
	const FVector Right = At.GetUnitAxis(EAxis::Y);
	const FVector Up = At.GetUnitAxis(EAxis::Z);
	const FVector Centre = Glass.Centre();
	const double Off = FMath::Max((Eye - Centre) | Facing, 4.0);
	const FVector Behind = Eye - Facing * (2.0 * ((Eye - Centre) | Facing));
	const double X = (Centre - Behind) | Right;
	const double Y = (Centre - Behind) | Up;

	FMatrix Window(ForceInitToZero);
	Window.M[0][0] = Off / Glass.HalfSize.X;
	Window.M[1][1] = Off / Glass.HalfSize.Y;
	Window.M[2][0] = -X / Glass.HalfSize.X;
	Window.M[2][1] = -Y / Glass.HalfSize.Y;
	Window.M[2][3] = 1.0;
	Window.M[3][2] = Off;

	View.Capture->CustomProjectionMatrix = Window;
	View.Capture->bCameraCutThisFrame = View.Age == LeadFrames;
	View.Capture->SetWorldLocationAndRotation(Behind, FRotationMatrix::MakeFromXZ(Facing, Up).ToQuat());
	View.Capture->CaptureSceneDeferred();

	View.Material->SetVectorParameterValue(TEXT("GlassCentre"), FLinearColor(Centre));
	View.Material->SetVectorParameterValue(TEXT("GlassRight"), FLinearColor(Right / (2.0 * Glass.HalfSize.X)));
	View.Material->SetVectorParameterValue(TEXT("GlassUp"), FLinearColor(Up / (2.0 * Glass.HalfSize.Y)));
}

void UDNIReflectionSubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DNI_Reflections);
	++Frame;
	BodyTime = FMath::Max(0.f, BodyTime - DeltaTime);

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || Views.Num() < 2)
	{
		return;
	}

	// Found again now and then rather than tracked: mirrors come and go as the player builds.
	SearchTime -= DeltaTime;
	if (SearchTime <= 0.f)
	{
		SearchTime = 0.3f;
		FindGlass();
		if (const UMaterialParameterCollection* Shared = LoadObject<UMaterialParameterCollection>(nullptr, CollectionPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			const IConsoleVariable* Lumen = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.Reflections.Allow"));
			GetWorld()->GetParameterCollectionInstance(Shared)->SetScalarParameterValue(TEXT("PaintedReflection"), Lumen && Lumen->GetInt() == 0 ? 1.f : 0.f);
		}
	}

	FVector Eye;
	FRotator Facing;
	Player->GetPlayerViewPoint(Eye, Facing);
	const float Fov = Player->PlayerCameraManager ? Player->PlayerCameraManager->GetFOVAngle() : 90.f;
	const float Tangent = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Fov, 20.f, 150.f) * 0.5f));

	const FGlass* Best = nullptr;
	float BestScore = 0.f;
	if (CVarMirrorSize.GetValueOnGameThread() > 0)
	{
		for (const FGlass& Glass : Glasses)
		{
			float Value = Score(Glass, Eye, Facing.Vector(), Tangent);
			// The mirror already showing keeps the picture unless another is clearly more important.
			if (Views.ContainsByPredicate([&Glass](const FDNIMirrorView& View) { return View.Panel == Glass.Panel && View.Blend > 0.f; }))
			{
				Value *= 1.4f;
			}
			if (Value > BestScore)
			{
				BestScore = Value;
				Best = &Glass;
			}
		}
	}

	if (Best)
	{
		BodyTime = BodyLinger;
		if (!Views.ContainsByPredicate([Best](const FDNIMirrorView& View) { return View.Panel == Best->Panel; }))
		{
			FDNIMirrorView& Free = Views[0].Blend <= Views[1].Blend ? Views[0] : Views[1];
			Release(Free);
			Attach(Free, *Best);
		}
	}

	for (FDNIMirrorView& View : Views)
	{
		if (!View.Panel.IsValid())
		{
			Release(View);
			continue;
		}
		const bool bChosen = Best && View.Panel == Best->Panel;
		// Nobody drew a picture yet: wait for the farmer's body, and keep the plain reflection until then.
		const bool bReady = View.Age > LeadFrames;
		const int32 Every = FMath::Clamp(CVarMirrorEvery.GetValueOnGameThread(), 1, 6);
		if (bChosen && View.Age >= LeadFrames && (View.Age <= LeadFrames + 1 || Frame % Every == 0))
		{
			Draw(View, *Best, Eye);
		}
		++View.Age;
		View.Blend = FMath::Clamp(View.Blend + (bChosen && bReady ? DeltaTime : -DeltaTime) / FadeSeconds, 0.f, 1.f);
		View.Material->SetScalarParameterValue(TEXT("PictureBlend"), FMath::SmoothStep(0.f, 1.f, View.Blend));
		if (!bChosen && View.Blend <= 0.f)
		{
			Release(View);
		}
	}
}
