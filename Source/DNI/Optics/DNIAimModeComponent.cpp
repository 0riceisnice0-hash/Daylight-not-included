#include "Optics/DNIAimModeComponent.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Components/LineBatchComponent.h"
#include "Engine/HitResult.h"
#include "Core/DNIGame.h"
#include "Core/DNIItemIds.h"
#include "Crops/DNICropBed.h"
#include "Crops/DNICropPlant.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Optics/DNIAimable.h"
#include "EngineUtils.h"
#include "Machines/DNISolarGenerator.h"
#include "Optics/DNIOpticsLayout.h"
#include "Optics/DNIOpticsSubsystem.h"

#define LOCTEXT_NAMESPACE "DNIAimMode"

UDNIAimModeComponent::UDNIAimModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

APlayerController* UDNIAimModeComponent::GetController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}

FVector UDNIAimModeComponent::CameraLocationFor(const FRotator& InView) const
{
	const IDNIAimable* Aimable = Cast<IDNIAimable>(Optic.Get());
	if (!Aimable)
	{
		return FVector::ZeroVector;
	}
	if (bRemote)
	{
		return RemoteEye;
	}
	// Orbits the head: always behind it along the view, and above it so the optic sits low in the picture.
	return Aimable->GetHeadLocation(Head) - InView.Vector() * CameraBack + FVector(0.0, 0.0, CameraLift);
}

bool UDNIAimModeComponent::Begin(AActor* InOptic, int32 InHead)
{
	IDNIAimable* Aimable = Cast<IDNIAimable>(InOptic);
	APlayerController* PC = GetController();
	if (!Aimable || !Aimable->CanAim() || !PC)
	{
		return false;
	}
	if (IsActive())
	{
		End(true);
	}
	Optic = InOptic;
	Head = InHead >= 0 ? InHead : Aimable->GetAimHead();
	StartDirection = Aimable->GetBeamDirection(Head);
	View = StartDirection.Rotation();
	View.Roll = 0.0;
	Fov = static_cast<float>(FovRange.Y);
	bPrecision = false;
	bDirty = false;
	bRemote = Aimable->AimsAtPoint();
	bRemoteMoved = false;
	if (bRemote)
	{
		// You stay where you are and point at where the light should land; the optic slews there.
		FRotator Look;
		PC->GetPlayerViewPoint(RemoteEye, Look);
		StartAimPoint = Aimable->GetAimPoint(Head);
		// Start with the crosshair on where the patch is going now (not on the control box you pressed E on), if it is in front of you.
		const FVector ToGoal = (StartAimPoint - RemoteEye).GetSafeNormal();
		const FRotator Want = ToGoal.IsZero() ? Look : ToGoal.Rotation();
		View = FRotator(FMath::Clamp(Want.Pitch, -85.0, 80.0), Want.Yaw, 0.0);
	}

	if (!Camera)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Camera = GetWorld()->SpawnActor<ACameraActor>(Params);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	Camera->SetActorLocationAndRotation(CameraLocationFor(View), View);
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
	PC->SetViewTargetWithBlend(Camera, bRemote ? 0.f : FlyTime, VTBlend_EaseInOut, 2.f);

	if (UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
	{
		Optics->SetAiming(InOptic, true);
	}
	SetComponentTickEnabled(true);
	LastView = View;
	UDNIAudioSubsystem::Sfx2D(this, TEXT("Mirror.Grab"));
	UpdateHud();
	return true;
}

void UDNIAimModeComponent::End(bool bConfirm)
{
	AActor* Was = Optic.Get();
	const bool bWasAiming = Was || Optic.IsStale() || bHudShown;
	Optic.Reset();
	if (Was)
	{
		if (!bConfirm)
		{
			if (IDNIAimable* Aimable = Cast<IDNIAimable>(Was))
			{
				if (bRemote)
				{
					Aimable->AimAtPoint(Head, StartAimPoint);
				}
				else
				{
					Aimable->AimBeam(Head, StartDirection);
				}
			}
		}
		else if (UDNIFarmState* Farm = GetWorld()->GetSubsystem<UDNIFarmState>())
		{
			Farm->Reach(DNIMilestones::FirstAim);
		}
		if (UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
		{
			Optics->SetAiming(Was, false);
		}
		UDNIAudioSubsystem::Sfx2D(this, TEXT("Mirror.Set"));
	}
	if (bWasAiming)
	{
		// Also when the optic vanished mid-aim (picked up, demolished, cleared): the camera comes home and the panel goes.
		APlayerController* PC = GetController();
		if (PC && (Was || PC->GetViewTarget() != GetOwner()))
		{
			if (bRemote)
			{
				// Keep looking where you pointed.
				PC->SetControlRotation(View);
			}
			PC->SetViewTargetWithBlend(GetOwner(), bRemote ? 0.f : FlyTime, VTBlend_EaseInOut, 2.f);
		}
		if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
		{
			Audio->SetLoop2D(TEXT("Mirror.Creak"), false);
		}
	}
	ClearHud();
	SetComponentTickEnabled(false);
}

void UDNIAimModeComponent::ClearHud()
{
	// Every way out of aim mode lands here, so the panel can never stick.
	Hud = FDNIAimHud();
	bHudShown = false;
	if (APlayerController* PC = GetController())
	{
		if (ADNIHUD* HUD = Cast<ADNIHUD>(PC->GetHUD()))
		{
			HUD->SetAimHud(Hud);
		}
	}
}

void UDNIAimModeComponent::AddLook(FVector2D MouseDelta, bool bInPrecision)
{
	if (!IsActive())
	{
		return;
	}
	bPrecision = bInPrecision;
	bRemoteMoved |= !MouseDelta.IsNearlyZero();
	// Zoomed in, the same hand movement turns less, so the crosshair keeps pace with the picture.
	const double Scale = (bPrecision ? PrecisionScale : 1.0) * (Fov / FovRange.Y);
	View.Yaw = FRotator::NormalizeAxis(View.Yaw + MouseDelta.X * Scale);
	View.Pitch = FMath::Clamp(View.Pitch + MouseDelta.Y * Scale, -85.0, 80.0);
	bDirty |= !MouseDelta.IsNearlyZero();
}

void UDNIAimModeComponent::Nudge(FVector2D Arrows)
{
	if (!IsActive())
	{
		return;
	}
	View.Yaw = FRotator::NormalizeAxis(View.Yaw + Arrows.X * NudgeDegrees);
	View.Pitch = FMath::Clamp(View.Pitch + Arrows.Y * NudgeDegrees, -85.0, 80.0);
	bDirty = true;
	bRemoteMoved = true;
}

void UDNIAimModeComponent::Snap()
{
	if (!IsActive() || !bTargetHit)
	{
		return;
	}
	// Centre of the cell, at the height of what the crosshair is on (bed top, floor, deck). On a crop bed: the middle of its row of up to
	// three, so one snap lights the row (Beta 3, FLOW).
	FVector Goal = DNIOpticsLayout::CellCentre(DNIOpticsLayout::CellOf(TargetPoint), TargetPoint.Z);
	if (const ADNICropBed* Bed = ADNICropBed::FindAt(GetWorld(), TargetPoint))
	{
		Goal = ADNICropBed::GetRowLightTarget(Bed);
	}
	else
	{
		// On or near a solar generator (FLOW, Beta 3): the middle of its panel, so the power link is one key, not a hunt.
		double Best = 220.0;
		for (TActorIterator<ADNISolarGenerator> It(GetWorld()); It; ++It)
		{
			const double D = FVector::Dist(It->GetPanelAt(), TargetPoint);
			if (D < Best)
			{
				Best = D;
				Goal = It->GetPanelAt();
			}
		}
	}
	// The camera orbits with the view, so settle the view in a few steps.
	for (int32 Step = 0; Step < 4; ++Step)
	{
		const FRotator Need = (Goal - CameraLocationFor(View)).Rotation();
		View.Yaw = Need.Yaw;
		View.Pitch = FMath::Clamp(Need.Pitch, -85.0, 80.0);
	}
	bDirty = true;
	bRemoteMoved = true;
}

void UDNIAimModeComponent::Zoom(float Scroll)
{
	if (IsActive())
	{
		Fov = FMath::Clamp(Fov * FMath::Pow(0.88f, Scroll), static_cast<float>(FovRange.X), static_cast<float>(FovRange.Y));
	}
}

void UDNIAimModeComponent::Steer()
{
	IDNIAimable* Aimable = Cast<IDNIAimable>(Optic.Get());
	if (!Aimable)
	{
		return;
	}
	const FVector Eye = CameraLocationFor(View);
	const FVector Forward = View.Vector();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIAimMode), true);
	Params.AddIgnoredActor(Optic.Get());
	Params.AddIgnoredActor(GetOwner());
	FHitResult Hit;
	const double Reach = bRemote ? RemoteAimDistance : MaxAimDistance;
	bTargetHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Forward * Reach, ECC_Visibility, Params);
	TargetPoint = bTargetHit ? FVector(Hit.ImpactPoint) : Eye + Forward * Reach;

	if (bRemote)
	{
		// Pointing at the sky does nothing; pointing at ground, a roof or a mirror sends the patch there.
		if (bRemoteMoved && bTargetHit && !TargetPoint.Equals(Aimable->GetAimPoint(Head), 1.0))
		{
			Aimable->AimAtPoint(Head, TargetPoint);
		}
		return;
	}

	// Send the beam from where it really leaves (the centre of the light on the glass) to the crosshair point.
	FVector From = Aimable->GetHeadLocation(Head);
	if (const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
	{
		const FDNIBeamReport Report = Optics->ReportBeam(Optic.Get(), Head);
		if (Report.bValid)
		{
			From = Report.Origin;
		}
	}
	const FVector Want = (TargetPoint - From).GetSafeNormal();
	if (!Want.IsZero() && (Want | Aimable->GetBeamDirection(Head)) < 1.0 - 1.e-9)
	{
		Aimable->AimBeam(Head, Want);
	}
}

void UDNIAimModeComponent::UpdateHud()
{
	Hud = FDNIAimHud();
	Hud.bActive = IsActive();
	if (!Hud.bActive)
	{
		return;
	}
	const IDNIAimable* Aimable = Cast<IDNIAimable>(Optic.Get());
	Hud.bPrecision = bPrecision;
	Hud.Title = Aimable ? Aimable->GetAimTitle() : FText::GetEmpty();
	Hud.bHasTarget = bTargetHit;
	Hud.TargetCell = DNIOpticsLayout::CellOf(TargetPoint);
	if (bRemote && Aimable)
	{
		Hud.TargetCell = DNIOpticsLayout::CellOf(Aimable->GetAimPoint(Head));
	}
	if (const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this))
	{
		const FDNIBeamReport Report = Optics->ReportBeam(Optic.Get(), Head);
		if (Report.bValid)
		{
			Hud.ArrivesPct = Report.Arriving;
			Hud.DistanceM = static_cast<float>(FVector::Dist(Report.Origin, Report.Landing) / 100.0);
			for (const TPair<TWeakObjectPtr<UObject>, float>& Fed : Report.Fed)
			{
				const UObject* Owner = Fed.Key.Get();
				const AActor* Actor = Cast<AActor>(Owner) ? Cast<AActor>(Owner) : Owner ? Owner->GetTypedOuter<AActor>() : nullptr;
				// Crops get the HUD's light rings (how lit each one is), so only machines and optics are ringed here.
				if (!Actor || Fed.Value < 0.002f || Actor->IsA<ADNICropPlant>() || Actor->IsA<ADNICropBed>())
				{
					continue;
				}
				FDNIAimFed& Entry = Hud.Fed.AddDefaulted_GetRef();
				Entry.World = Actor->GetActorLocation();
				Entry.Label = FText::Format(LOCTEXT("Fed", "+{0}"), FText::AsPercent(Fed.Value));
			}
		}
		// The farmer's mark and where the patch lands relative to it, in this view's own left/right and near/far (no compass, no
		// "your left or mine"). Reading only: nothing here moves the mirror.
		if (Optics->HasTargetMark())
		{
			Hud.bHasMark = true;
			Hud.MarkWorld = Optics->GetTargetMark();
			double Distance = 0.0;
			FVector2D Offset;
			if (Optics->MeasureToMark(Optic.Get(), View, Distance, Offset))
			{
				Hud.bOnTarget = Distance <= Optics->OnTargetRadius;
				if (Hud.bOnTarget)
				{
					Hud.Readout = LOCTEXT("OnTarget", "ON TARGET: the patch is on the mark");
				}
				else
				{
					const auto Metres = [](double Cm)
					{
						FNumberFormattingOptions One;
						One.SetUseGrouping(false).SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
						return FText::AsNumber(FMath::Abs(Cm) / 100.0, &One);
					};
					// The bigger of the two first, and each only when it matters (> 20 cm).
					TArray<FText> Parts;
					const FText Side = FText::Format(Offset.X > 0.0 ? LOCTEXT("Right", "{0} m right") : LOCTEXT("Left", "{0} m left"), Metres(Offset.X));
					const FText Depth = FText::Format(Offset.Y > 0.0 ? LOCTEXT("Beyond", "{0} m further") : LOCTEXT("Short", "{0} m nearer"), Metres(Offset.Y));
					const bool bSide = FMath::Abs(Offset.X) > 20.0, bDepth = FMath::Abs(Offset.Y) > 20.0;
					if (FMath::Abs(Offset.X) >= FMath::Abs(Offset.Y))
					{
						if (bSide) { Parts.Add(Side); }
						if (bDepth) { Parts.Add(Depth); }
					}
					else
					{
						if (bDepth) { Parts.Add(Depth); }
						if (bSide) { Parts.Add(Side); }
					}
					Hud.Readout = FText::Format(LOCTEXT("ToMark", "Patch is {0} m from the mark: move it {1}"), Metres(Distance), FText::Join(LOCTEXT("And", ", "), Parts));
				}
			}
			else
			{
				Hud.Readout = LOCTEXT("NoLanding", "No light landing yet: the mark is shown, the patch isn't anywhere");
			}
		}
	}
}

void UDNIAimModeComponent::DrawPatch() const
{
	const UDNIOpticsSubsystem* Optics = UDNIOpticsSubsystem::Get(this);
	ULineBatchComponent* Lines = GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::Foreground);
	if (!Optics || !Lines)
	{
		return;
	}
	if (Optics->HasTargetMark())
	{
		// The mark on the ground: a ring sized for the distance, so it reads from the ridge (the HUD also labels it).
		const FVector Mark = Optics->GetTargetMark() + FVector(0.0, 0.0, 4.0);
		const FVector Eye = bRemote ? RemoteEye : GetOwner()->GetActorLocation();
		const double R = FMath::Max(static_cast<double>(Optics->OnTargetRadius), FVector::Dist(Mark, Eye) * 0.004);
		const FLinearColor Red(0.75f, 0.18f, 0.12f);
		for (int32 i = 0; i < 24; ++i)
		{
			const double A0 = 2.0 * UE_DOUBLE_PI * i / 24, A1 = 2.0 * UE_DOUBLE_PI * (i + 1) / 24;
			Lines->DrawLine(Mark + R * FVector(FMath::Cos(A0), FMath::Sin(A0), 0.0), Mark + R * FVector(FMath::Cos(A1), FMath::Sin(A1), 0.0), Red, SDPG_World, static_cast<float>(R * 0.08), 0.f);
		}
	}
	if (bRemote)
	{
		// Where the motor is taking the patch: a small cross on the ground, so a slewing beam reads as "on its way".
		if (const IDNIAimable* Aimable = Cast<IDNIAimable>(Optic.Get()))
		{
			const FVector Goal = Aimable->GetAimPoint(Head) + FVector(0.0, 0.0, 3.0);
			const double Size = FMath::Clamp(FVector::Dist(Goal, RemoteEye) * 0.012, 15.0, 300.0);
			const FLinearColor Mark(0.95f, 0.9f, 0.7f);
			Lines->DrawLine(Goal - FVector(Size, 0.0, 0.0), Goal + FVector(Size, 0.0, 0.0), Mark, SDPG_World, Size * 0.06f, 0.f);
			Lines->DrawLine(Goal - FVector(0.0, Size, 0.0), Goal + FVector(0.0, Size, 0.0), Mark, SDPG_World, Size * 0.06f, 0.f);
		}
	}
	const FDNIBeamReport Report = Optics->ReportBeam(Optic.Get(), Head);
	if (!Report.bValid || Report.Ends.Num() < 3)
	{
		return;
	}
	// The patch's outline: the convex hull of the ray ends, seen down the beam.
	FVector U, V;
	Report.Direction.FindBestAxisVectors(U, V);
	TArray<FVector> Hull;
	TArray<FVector> Points = Report.Ends;
	Points.Sort([&](const FVector& A, const FVector& B)
	{
		const double AU = A | U, BU = B | U;
		return AU != BU ? AU < BU : (A | V) < (B | V);
	});
	const auto Cross = [&](const FVector& O, const FVector& A, const FVector& B)
	{
		return ((A - O) | U) * ((B - O) | V) - ((A - O) | V) * ((B - O) | U);
	};
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const int32 Start = Hull.Num();
		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			const FVector& P = Points[Pass == 0 ? Index : Points.Num() - 1 - Index];
			while (Hull.Num() >= Start + 2 && Cross(Hull[Hull.Num() - 2], Hull.Last(), P) <= 0.0)
			{
				Hull.Pop(EAllowShrinking::No);
			}
			Hull.Add(P);
		}
		Hull.Pop(EAllowShrinking::No);
	}
	const FLinearColor Edge(1.f, 0.92f, 0.55f);
	// Thick enough to read from where the player stands (remote aiming 30-100 m away).
	const float Thickness = bRemote ? FMath::Clamp(static_cast<float>(FVector::Dist(Report.Landing, RemoteEye) * 0.002), 1.5f, 12.f) : 1.5f;
	for (int32 Index = 0; Index < Hull.Num(); ++Index)
	{
		Lines->DrawLine(Hull[Index] + FVector(0.0, 0.0, 1.0), Hull[(Index + 1) % Hull.Num()] + FVector(0.0, 0.0, 1.0), Edge, SDPG_World, Thickness, 0.f);
	}
}

void UDNIAimModeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsActive())
	{
		// Interrupted without End (the optic was destroyed): tidy up and push an inactive panel this frame.
		End(true);
		return;
	}
	Steer();
	bDirty = false;
	// The bearing creaks while it turns, louder the faster.
	const float Speed = DeltaTime > 0.f ? static_cast<float>(FMath::Abs(FRotator::NormalizeAxis(View.Yaw - LastView.Yaw)) + FMath::Abs(View.Pitch - LastView.Pitch)) / DeltaTime : 0.f;
	LastView = View;
	if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
	{
		Audio->SetLoop2D(TEXT("Mirror.Creak"), Speed > 1.f, FMath::Clamp(Speed / 90.f, 0.f, 1.f));
	}
	if (Camera)
	{
		Camera->SetActorLocationAndRotation(CameraLocationFor(View), View);
		Camera->GetCameraComponent()->SetFieldOfView(Fov);
	}
	UpdateHud();
	DrawPatch();
	if (APlayerController* PC = GetController())
	{
		if (ADNIHUD* HUD = Cast<ADNIHUD>(PC->GetHUD()))
		{
			HUD->SetAimHud(Hud);
			bHudShown = Hud.bActive;
		}
	}
}

void UDNIAimModeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsActive() || bHudShown)
	{
		End(false);
	}
	if (Camera)
	{
		Camera->Destroy();
		Camera = nullptr;
	}
	Super::EndPlay(Reason);
}

#undef LOCTEXT_NAMESPACE
