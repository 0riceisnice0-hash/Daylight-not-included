#include "Factory/DNIPlacementComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Core/DNITypes.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DNIArt.h"

namespace
{
	const FLinearColor GhostGood(0.16f, 0.85f, 0.62f);
	const FLinearColor GhostBad(1.f, 0.13f, 0.06f);
}

UDNIPlacementComponent::UDNIPlacementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

APawn* UDNIPlacementComponent::GetPawn() const
{
	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		return Pawn;
	}
	const AController* Controller = Cast<AController>(GetOwner());
	return Controller ? Controller->GetPawn() : nullptr;
}

void UDNIPlacementComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearGhost();
	Super::EndPlay(Reason);
}

void UDNIPlacementComponent::SetItem(FName NewItem)
{
	if (NewItem == Item)
	{
		return;
	}
	const bool bWasPlacing = IsPlacing();
	ClearGhost();
	Item = NewItem;
	Placement = FDNIPlacement();
	ReleasePlace();
	const APawn* Pawn = GetPawn();
	if (IsPlacing() && Pawn)
	{
		if (!bWasPlacing)
		{
			// Starts out facing away from the player, which is where belts and beams usually go.
			Yaw = FMath::GridSnap(static_cast<float>(FRotator::NormalizeAxis(Pawn->GetControlRotation().Yaw)), 90.f);
		}
		BuildGhost();
	}
}

bool UDNIPlacementComponent::Choose(FName InItem)
{
	const UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	if (!Build || !UDNIBuildSubsystem::FindSpec(InItem) || Build->GetOffer(InItem, GetPawn()).State == EDNIOffer::Locked)
	{
		return false;
	}
	ReleasePlace();
	Chosen = InItem;
	return true;
}

void UDNIPlacementComponent::StopBuilding()
{
	ReleasePlace();
	Chosen = NAME_None;
}

void UDNIPlacementComponent::BuildGhost()
{
	const FDNIItemDef* Def = DNIItems::Find(Item);
	UClass* Class = Def && Def->ActorClass ? LoadClass<AActor>(nullptr, Def->ActorClass) : nullptr;
	if (!Class)
	{
		return;
	}
	UMaterialInterface* Look = DNIFactoryArt::Material(TEXT("M_Fac_Ghost"));
	if (!Look)
	{
		Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	GhostMaterial = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Ghost = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Ghost)
	{
		return;
	}
	Ghost->Tags.Add(TEXT("DNIGhost"));
	USceneComponent* Root = NewObject<USceneComponent>(Ghost, TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	Ghost->SetRootComponent(Root);
	Root->RegisterComponent();

	const auto AddCopy = [&](UStaticMesh* Mesh, const FTransform& Relative)
	{
		UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(Ghost);
		Copy->SetupAttachment(Root);
		Copy->SetMobility(EComponentMobility::Movable);
		Copy->SetStaticMesh(Mesh);
		Copy->SetRelativeTransform(Relative);
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false);
		Copy->bHiddenInSceneCapture = true;      // mirrors show the cave through one
		Copy->bAffectDistanceFieldLighting = false;
		Copy->bAffectDynamicIndirectLighting = false;
		for (int32 Slot = 0; GhostMaterial && Slot < Copy->GetNumMaterials(); ++Slot)
		{
			Copy->SetMaterial(Slot, GhostMaterial);
		}
		Copy->RegisterComponent();
	};

	// The real thing, made once out of sight and measured, so the ghost can never look different from what gets built.
	const FTransform Far(FVector(0.0, 0.0, -50000.0));
	if (AActor* Model = GetWorld()->SpawnActorDeferred<AActor>(Class, Far, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Model->Tags.Add(TEXT("DNIGhost"));
		Model->SetFlags(RF_Transient);
		Model->SetActorEnableCollision(false);
		Model->FinishSpawning(Far);
		TInlineComponentArray<UStaticMeshComponent*> Parts(Model);
		for (const UStaticMeshComponent* Part : Parts)
		{
			// Instanced parts (legs, piles) depend on the place and the contents, so they stay out.
			if (Part->GetStaticMesh() && Part->GetVisibleFlag() && Part->GetClass() == UStaticMeshComponent::StaticClass())
			{
				AddCopy(Part->GetStaticMesh(), Part->GetComponentTransform().GetRelativeTransform(Far));
			}
		}
		Model->Destroy();
	}
	if (Item == DNIItems::Conveyor || Item == DNIItems::Hopper)
	{
		const double Ahead = Item == DNIItems::Hopper ? 80.0 : 0.0;
		if (UStaticMesh* Arrow = DNIFactoryArt::Mesh(TEXT("SM_Fac_GhostArrow")))
		{
			AddCopy(Arrow, FTransform(FVector(Ahead, 0.0, 46.0)));
		}
		else
		{
			AddCopy(DNIArt::Shape(TEXT("Cone")), FTransform(FRotator(-90.0, 0.0, 0.0), FVector(Ahead, 0.0, 48.0), FVector(0.3, 0.3, 0.45)));
		}
	}
	Ghost->SetActorHiddenInGame(true);
}

void UDNIPlacementComponent::ClearGhost()
{
	if (Ghost)
	{
		Ghost->Destroy();
		Ghost = nullptr;
	}
	GhostMaterial = nullptr;
}

void UDNIPlacementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);

	const APawn* Pawn = GetPawn();
	const UDNIInventoryComponent* Bag = Pawn ? Pawn->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	FName Held;
	if (Bag && bAllowed && Pawn->IsLocallyControlled() && !Chosen.IsNone())
	{
		Held = Chosen;
	}
	else if (Bag && bAllowed && Pawn->IsLocallyControlled() && !Bag->GetHeld().IsEmpty() && UDNIBuildSubsystem::FindSpec(Bag->GetHeld().Item))
	{
		Held = Bag->GetHeld().Item;
	}
	SetItem(Held);
	if (IsPlacing())
	{
		UpdateGhost(DeltaTime);
	}
}

void UDNIPlacementComponent::DragTowards(const FHitResult& Hit)
{
	// Lay a row cell by cell, so a quick flick leaves no holes. Belts turn to follow the hand.
	UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	const FDNIBuildSpec& Spec = *UDNIBuildSubsystem::FindSpec(Item);
	const bool bBelt = Item == DNIItems::Conveyor;
	const auto Middle = [&Spec](double V) { return FMath::FloorToDouble(V / Spec.Snap) * Spec.Snap + Spec.SnapOffset; };
	for (int32 Guard = 0; Guard < 8; ++Guard)
	{
		AActor* Last = LastDragged.Get();
		if (!Last || !Hit.bBlockingHit)
		{
			return;
		}
		// Measured from the cell pointed at, not from the ghost: the ghost of a deck steps aside for existing decks.
		const FVector From = Last->GetActorLocation();
		const FVector To = FVector(Middle(Hit.ImpactPoint.X), Middle(Hit.ImpactPoint.Y), From.Z) - From;
		if (FMath::Max(FMath::Abs(To.X), FMath::Abs(To.Y)) < Spec.Snap * 0.5)
		{
			return;
		}
		const FVector Step = FMath::Abs(To.X) >= FMath::Abs(To.Y) ? FVector(FMath::Sign(To.X), 0.0, 0.0) : FVector(0.0, FMath::Sign(To.Y), 0.0);
		const FVector Goal = From + Step * Spec.Snap;
		FHitResult Aim = Hit;
		Aim.ImpactPoint = Goal;
		const float StepYaw = bBelt ? static_cast<float>(Step.Rotation().Yaw) : Yaw;
		const FDNIPlacement Next = Build->Evaluate(Item, Aim, StepYaw, GetPawn());
		// Foundations may climb with the ground; belts stay on their level.
		if (!Next.bValid || FVector::Dist2D(Next.Transform.GetLocation(), Goal) > 1.0 || (bBelt && FMath::Abs(Next.Transform.GetLocation().Z - From.Z) > 3.0))
		{
			return;
		}
		AActor* Made = Build->Place(Next, GetPawn());
		if (!Made)
		{
			return;
		}
		if (bBelt)
		{
			Last->SetActorRotation(FRotator(0.0, StepYaw, 0.0));
			Yaw = StepYaw;
			GetWorld()->GetSubsystem<UDNIFactorySubsystem>()->MarkDirty();
		}
		LastDragged = Made;
	}
}

void UDNIPlacementComponent::UpdateGhost(float DeltaTime)
{
	APawn* Pawn = GetPawn();
	const APlayerController* Controller = Cast<APlayerController>(Pawn->GetController());
	const UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	if (!Controller || !Build)
	{
		return;
	}
	FVector Eye;
	FRotator View;
	Controller->GetPlayerViewPoint(Eye, View);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPlace), false, Pawn);
	FHitResult Hit;
	const FVector End = Eye + View.Vector() * Reach;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Params))
	{
		// Looking over the top of everything: use the ground below the far end of the arm.
		GetWorld()->LineTraceSingleByChannel(Hit, End, End - FVector(0.0, 0.0, 700.0), ECC_Visibility, Params);
	}
	if (bDragging)
	{
		DragTowards(Hit);
	}

	const bool bWasVisible = Placement.bVisible;
	const FVector WasAt = Placement.Transform.GetLocation();
	Placement = Build->Evaluate(Item, Hit, Yaw, Pawn);
	if (Placement.bValid)
	{
		if (const FDNIBuildOffer Offer = Build->GetOffer(Item, Pawn); Offer.State != EDNIOffer::Ready)
		{
			Placement.bValid = false;
			Placement.Note = Offer.Why;
		}
	}
	else if (bDragging)
	{
		Placement.Note = FText::GetEmpty();     // "already there" is no news about the piece just laid
	}

	if (!Ghost)
	{
		return;
	}
	Ghost->SetActorHiddenInGame(!Placement.bVisible || (bDragging && !Placement.bValid));
	if (!Placement.bVisible)
	{
		return;
	}
	const FVector At = Placement.Transform.GetLocation();
	const FQuat Turn = Placement.Transform.GetRotation();
	if (!bWasVisible || FVector::Dist(WasAt, At) > 700.0)
	{
		ShownAt = At;
		ShownRotation = Turn;
	}
	const double Ease = 1.0 - FMath::Exp(-DeltaTime * 28.0);
	ShownAt = FMath::Lerp(ShownAt, At, Ease);
	ShownRotation = FQuat::Slerp(ShownRotation, Turn, Ease);
	Pulse = FMath::Max(0.f, Pulse - DeltaTime * 4.f);
	const float Wave = 0.5f + 0.5f * FMath::Sin(static_cast<float>(GetWorld()->GetTimeSeconds()) * 4.f);
	// A refused press shakes its head.
	const FVector Shake = Turn.RotateVector(FVector(0.0, FMath::Sin(Pulse * 25.f) * Pulse * 6.f, 0.0));
	// A hair larger than life, so it never flickers against what is there.
	Ghost->SetActorTransform(FTransform(ShownRotation, ShownAt + Shake + FVector(0.0, 0.0, 0.6), FVector(1.004)));
	if (GhostMaterial)
	{
		const FLinearColor Colour = Placement.bValid ? GhostGood * (0.75f + 0.25f * Wave) : GhostBad * (1.f + Pulse);
		GhostMaterial->SetVectorParameterValue(TEXT("Colour"), Colour);
		GhostMaterial->SetVectorParameterValue(TEXT("Color"), Colour);
		// Blocked is striped as well as red, so it does not depend on telling red from green.
		GhostMaterial->SetScalarParameterValue(TEXT("Blocked"), Placement.bValid ? 0.f : 1.f);
	}
}

bool UDNIPlacementComponent::PressPlace()
{
	if (!IsPlacing() || !Placement.bVisible)
	{
		return false;
	}
	ReleasePlace();
	const FDNIBuildSpec* Spec = UDNIBuildSubsystem::FindSpec(Item);
	UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	if (AActor* Made = Build && IsGhostValid() ? Build->Place(Placement, GetPawn()) : nullptr)
	{
		LastDragged = Made;
		bDragging = Spec && Spec->bDrag;
		return true;
	}
	Pulse = 1.f;
	DNIFactoryArt::Play(this, TEXT("S_Fac_No"), Placement.Transform.GetLocation(), 0.5f);
	return false;
}

void UDNIPlacementComponent::ReleasePlace()
{
	bDragging = false;
	LastDragged.Reset();
}

void UDNIPlacementComponent::Rotate(int32 Steps)
{
	if (const FDNIBuildSpec* Spec = IsPlacing() ? UDNIBuildSubsystem::FindSpec(Item) : nullptr)
	{
		Yaw = static_cast<float>(FRotator::NormalizeAxis(Yaw + Steps * Spec->YawStep));
		DNIFactoryArt::Play(this, TEXT("S_Fac_Turn"), Placement.Transform.GetLocation(), 0.5f);
	}
}

bool UDNIPlacementComponent::Undo()
{
	ReleasePlace();
	UDNIBuildSubsystem* Build = GetWorld()->GetSubsystem<UDNIBuildSubsystem>();
	return Build && Build->UndoLast(GetPawn());
}
