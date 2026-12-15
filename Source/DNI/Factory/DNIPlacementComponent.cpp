#include "Factory/DNIPlacementComponent.h"

#include "Components/LightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Core/DNILayout3.h"
#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Factory/DNIBuildable.h"
#include "Factory/DNIConveyor.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Optics/DNIOpticsSubsystem.h"
#include "Player/DNIHUD.h"
#include "Story/DNITutorial.h"

#define LOCTEXT_NAMESPACE "DNIPlacement"

namespace
{
	const FLinearColor GhostGood(0.16f, 0.85f, 0.62f);
	const FLinearColor GhostBad(1.f, 0.13f, 0.06f);
	const FLinearColor GhostPoor(1.f, 0.52f, 0.05f);
	constexpr int32 MaxGhosts = 400;
	constexpr double GridRadius = 900.0;

	UMaterialParameterCollection* LightCollection()
	{
		static TWeakObjectPtr<UMaterialParameterCollection> Cached;
		static bool bTried = false;
		if (!bTried)
		{
			bTried = true;
			Cached = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/Light/MPC_DNI_Light.MPC_DNI_Light"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		return Cached.Get();
	}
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
	ClearGhosts();
	ShowOverlay(false, FVector::ZeroVector);
	Super::EndPlay(Reason);
}

bool UDNIPlacementComponent::UsesHeight() const
{
	const FDNIBuildRule* Rule = UDNIBuildSubsystem::FindRule(Item);
	return Rule && Rule->bBeltPath;
}

void UDNIPlacementComponent::SetItem(FName NewItem)
{
	if (NewItem == Item)
	{
		return;
	}
	const bool bWasPlacing = IsPlacing();
	ClearGhosts();
	Item = NewItem;
	Placement = FDNIPlacement();
	Plan = FDNIBuildPlan();
	bDragging = false;
	HeightOffset = 0;
	if (IsPlacing() && !bWasPlacing)
	{
		// Starts out facing away from the player, which is where belts and beams usually go.
		if (const APawn* Pawn = GetPawn())
		{
			Rot = DNIGrid::RotOf(Pawn->GetControlRotation().Yaw);
		}
	}
	if (!IsPlacing())
	{
		ShowOverlay(false, FVector::ZeroVector);
		if (ADNIHUD* HUD = ADNIHUD::Get(this))
		{
			HUD->SetGhostReadout(FDNIGhostReadout());
		}
		if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
		{
			Optics->PreviewGhost(nullptr);
		}
	}
}

bool UDNIPlacementComponent::Choose(FName InItem)
{
	const UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
	if (!Build || !UDNIBuildSubsystem::FindRule(InItem) || Build->GetOffer(InItem, GetPawn()).State == EDNIOffer::Locked)
	{
		return false;
	}
	StopBlueprint();
	bDragging = false;
	Chosen = InItem;
	return true;
}

void UDNIPlacementComponent::StopBuilding()
{
	bDragging = false;
	Chosen = NAME_None;
}

void UDNIPlacementComponent::SetAimOverride(bool bOn, const FIntVector& Cell)
{
	bAimOverride = bOn;
	AimOverride = Cell;
}

// ---------------------------------------------------------------- where the hand points

bool UDNIPlacementComponent::FindTarget(FIntVector& OutCell) const
{
	if (bAimOverride)
	{
		OutCell = AimOverride;
		return true;
	}
	APawn* Pawn = GetPawn();
	const APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Controller)
	{
		return false;
	}
	FVector Eye;
	FRotator View;
	Controller->GetPlayerViewPoint(Eye, View);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DNIPlace), false, Pawn);
	for (const FGhost& Ghost : Ghosts)
	{
		if (Ghost.Actor)
		{
			Params.AddIgnoredActor(Ghost.Actor);
		}
	}
	FHitResult Hit;
	const double Arm = bDragging ? Reach * 2.0 : Reach;
	const FVector End = Eye + View.Vector() * Arm;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Params))
	{
		// Looking over the top of everything: the floor below the far end of the arm, or the level floor straight ahead.
		if (!GetWorld()->LineTraceSingleByChannel(Hit, End, End - FVector(0.0, 0.0, 1200.0), ECC_Visibility, Params))
		{
			return false;
		}
	}
	const FVector Point = Hit.ImpactPoint;
	const FVector Normal = Hit.ImpactNormal;
	const ADNIBuildable* Built = Cast<ADNIBuildable>(Hit.GetActor());
	if (bDragging)
	{
		// While dragging only the column matters: the path keeps its own level.
		OutCell = DNIGrid::ToGrid(Point + Normal * 2.0);
		OutCell.Z = DragStart.Z;
		return true;
	}
	if (Built && UsesHeight())
	{
		// Pointing at a belt carries on from its far end, at its level.
		if (const ADNIBeltPiece* Piece = Cast<ADNIBeltPiece>(Built))
		{
			TArray<FDNIBeltPort> Outs;
			Piece->GetOutputs(Outs);
			if (Outs.Num() > 0)
			{
				OutCell = DNIGrid::Offset(Outs[0].Cell, Outs[0].Dir);
				return true;
			}
		}
	}
	if (Built && Normal.Z > 0.7 && Built->GetFootprint().bDeck)
	{
		OutCell = DNIGrid::ToGrid(Point + FVector(0.0, 0.0, 2.0));
		OutCell.Z = Built->GetTopLevel();
		return true;
	}
	if (Built)
	{
		// The side of something: the cell next to it, on its level.
		OutCell = DNIGrid::ToGrid(Point + Normal * 50.0);
		OutCell.Z = FMath::Max(0, Built->GetLevel());
		return true;
	}
	OutCell = DNIGrid::ToGrid(Point + Normal * 2.0);
	OutCell.Z = FMath::Max(0, OutCell.Z);
	return true;
}

FIntVector UDNIPlacementComponent::AnchorFor(UClass* Class, const FIntVector& Cell) const
{
	const FDNIFootprint Footprint = UDNIBuildSubsystem::FootprintOf(Class);
	if (Footprint.Size.X <= 1 && Footprint.Size.Y <= 1)
	{
		return Cell;
	}
	const FIntPoint Forward = DNIGrid::Step(Rot);
	const FIntPoint Right = DNIGrid::Step(Rot + 1);
	const int32 Back = (Footprint.Size.X - 1) / 2;
	const int32 Left = (Footprint.Size.Y - 1) / 2;
	return FIntVector(Cell.X - Forward.X * Back - Right.X * Left, Cell.Y - Forward.Y * Back - Right.Y * Left, Cell.Z);
}

void UDNIPlacementComponent::UpdatePlan()
{
	const APawn* Pawn = GetPawn();
	const UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
	const FDNIBuildRule* Rule = UDNIBuildSubsystem::FindRule(Item);
	bHasCursor = Build && Rule && FindTarget(Cursor);
	if (!bHasCursor)
	{
		Plan = FDNIBuildPlan();
		Placement = FDNIPlacement();
		return;
	}
	UClass* Class = UDNIBuildSubsystem::ClassFor(Item);

	if (bDragging)
	{
		const FIntPoint Delta(Cursor.X - DragStart.X, Cursor.Y - DragStart.Y);
		if (Delta == FIntPoint::ZeroValue)
		{
			FirstAxis = -1;
		}
		else if (FirstAxis < 0)
		{
			FirstAxis = FMath::Abs(Delta.X) >= FMath::Abs(Delta.Y) ? 0 : 1;
		}
		if (Rule->bBeltPath)
		{
			Plan = Build->PlanBelt(DragStart, FIntPoint(Cursor.X, Cursor.Y), DragStart.Z + HeightOffset, FMath::Max(FirstAxis, 0), Rot, Pawn);
		}
		else
		{
			Plan = Build->PlanLine(Item, DragStart, Cursor, Rot, Pawn);
		}
	}
	else
	{
		FIntVector Cell = Cursor;
		// The tutorial's green box: a bed ghost near it snaps into the nearest free guide cell.
		const UDNITutorial* Tutorial = UDNITutorial::Get(this);
		TArray<FIntPoint> Guide;
		if (Item == FName(TEXT("CropBed")) && Tutorial && Tutorial->GetGuideCells(Guide) && Cell.Z == 0)
		{
			const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
			double Best = 1.6 * 1.6;
			for (const FIntPoint& Spot : Guide)
			{
				const double Distance = FVector2D::DistSquared(FVector2D(Spot), FVector2D(Cell.X, Cell.Y));
				if (Distance < Best && Grid && !Grid->GetAt(FIntVector(Spot.X, Spot.Y, 0)))
				{
					Best = Distance;
					Cell = FIntVector(Spot.X, Spot.Y, 0);
				}
			}
		}
		if (Rule->bBeltPath)
		{
			Cell.Z = FMath::Clamp(Cell.Z + HeightOffset, 0, DNIGrid::MaxLevel - 1);
			Plan = Build->PlanBelt(Cell, FIntPoint(Cell.X, Cell.Y), Cell.Z, 0, Rot, Pawn);
		}
		else
		{
			Plan = FDNIBuildPlan();
			Plan.Pieces.Add(Build->Evaluate(Item, Class, AnchorFor(Class, Cell), Rot, Pawn));
			Build->Price(Plan, Pawn);
		}
		if (Tutorial && Item == FName(TEXT("CropBed")) && Plan.Pieces.Num() == 1 && Plan.Pieces[0].bValid && !Tutorial->IsRecommendedCell(FIntPoint(Cell.X, Cell.Y)))
		{
			Plan.Note = Tutorial->GetNotRecommendedText();
		}
	}
	Placement = Plan.Pieces.Num() > 0 ? Plan.Pieces[0] : FDNIPlacement();
}

// ---------------------------------------------------------------- the ghosts

AActor* UDNIPlacementComponent::MakeGhost(UClass* Class)
{
	// The real thing, tagged before it begins play so it never claims cells or makes a sound. Its own preview code (machines'
	// cable beads, optics' beam) may run; it just never collides and wears the ghost material.
	const FTransform Far(FVector(0.0, 0.0, -50000.0));
	AActor* Ghost = GetWorld()->SpawnActorDeferred<AActor>(Class, Far, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Ghost)
	{
		return nullptr;
	}
	Ghost->Tags.Add(TEXT("DNIGhost"));
	Ghost->SetFlags(RF_Transient);
	Ghost->FinishSpawning(Far);
	Ghost->SetActorEnableCollision(false);
	return Ghost;
}

void UDNIPlacementComponent::ClearGhosts()
{
	for (FGhost& Ghost : Ghosts)
	{
		if (IsValid(Ghost.Actor))
		{
			Ghost.Actor->Destroy();
		}
	}
	Ghosts.Reset();
	KeepAlive.Reset();
}

void UDNIPlacementComponent::ShowGhosts(float DeltaTime)
{
	UMaterialInterface* Look = DNIFactoryArt::Material(TEXT("M_Fac_Ghost"));
	if (!Look)
	{
		Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	for (FGhost& Ghost : Ghosts)
	{
		Ghost.bInUse = false;
	}
	Pulse = FMath::Max(0.f, Pulse - DeltaTime * 4.f);
	const float Wave = 0.5f + 0.5f * FMath::Sin(static_cast<float>(GetWorld()->GetTimeSeconds()) * 4.f);
	AActor* FirstOptic = nullptr;
	const int32 Count = FMath::Min(Plan.Pieces.Num(), MaxGhosts);
	for (int32 i = 0; i < Count; ++i)
	{
		const FDNIPlacement& Piece = Plan.Pieces[i];
		if (!Piece.bVisible || !Piece.Class)
		{
			continue;
		}
		// Reuse a free ghost of the same class, or make one.
		FGhost* Use = Ghosts.FindByPredicate([&Piece](const FGhost& G) { return !G.bInUse && IsValid(G.Actor) && G.Actor->GetClass() == Piece.Class; });
		if (!Use)
		{
			AActor* Made = MakeGhost(Piece.Class);
			if (!Made)
			{
				continue;
			}
			FGhost& New = Ghosts.AddDefaulted_GetRef();
			New.Actor = Made;
			New.Paint = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;
			KeepAlive.Add(Made);
			KeepAlive.Add(New.Paint);
			TInlineComponentArray<UPrimitiveComponent*> Parts(Made);
			for (UPrimitiveComponent* Part : Parts)
			{
				Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Part->SetCastShadow(false);
				Part->bHiddenInSceneCapture = true;      // mirrors show the cave through one
				for (int32 Slot = 0; New.Paint && Slot < Part->GetNumMaterials(); ++Slot)
				{
					Part->SetMaterial(Slot, New.Paint);
				}
			}
			TInlineComponentArray<ULightComponent*> Lights(Made);
			for (ULightComponent* Light : Lights)
			{
				Light->SetVisibility(false);
			}
			New.ShownAt = Piece.Transform.GetLocation();
			Use = &Ghosts.Last();
		}
		Use->bInUse = true;
		// Eased, so it clicks into cells instead of teleporting.
		const FVector At = Piece.Transform.GetLocation();
		if (FVector::Dist(Use->ShownAt, At) > 600.0)
		{
			Use->ShownAt = At;
		}
		Use->ShownAt = FMath::Lerp(Use->ShownAt, At, 1.0 - FMath::Exp(-DeltaTime * 30.0));
		// A refused press shakes its head.
		const FVector Shake = Piece.Transform.GetRotation().RotateVector(FVector(0.0, FMath::Sin(Pulse * 25.f) * Pulse * 6.f, 0.0));
		Use->Actor->SetActorTransform(FTransform(Piece.Transform.GetRotation(), Use->ShownAt + Shake + FVector(0.0, 0.0, 0.6), FVector(1.004)));
		Use->Actor->SetActorHiddenInGame(false);
		if (Use->Paint)
		{
			const FLinearColor Colour = !Piece.bValid ? GhostBad * (1.f + Pulse) : !Piece.bAffordable ? GhostPoor : GhostGood * (0.75f + 0.25f * Wave);
			Use->Paint->SetVectorParameterValue(TEXT("Colour"), Colour);
			Use->Paint->SetVectorParameterValue(TEXT("Color"), Colour);
			// Blocked is striped as well as red, so it does not depend on telling red from green.
			Use->Paint->SetScalarParameterValue(TEXT("Blocked"), Piece.bValid ? 0.f : 1.f);
		}
		const FDNIBuildRule* PieceRule = UDNIBuildSubsystem::FindRule(Piece.Item);
		if (!FirstOptic && PieceRule && PieceRule->Category == FName(TEXT("Light")))
		{
			FirstOptic = Use->Actor;
		}
	}
	for (FGhost& Ghost : Ghosts)
	{
		if (!Ghost.bInUse && IsValid(Ghost.Actor))
		{
			Ghost.Actor->SetActorHiddenInGame(true);
			Ghost.Actor->SetActorLocation(FVector(0.0, 0.0, -50000.0));
		}
	}
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->PreviewGhost(FirstOptic);
	}
}

void UDNIPlacementComponent::ShowOverlay(bool bOn, const FVector& Centre)
{
	UMaterialParameterCollection* Collection = LightCollection();
	UMaterialParameterCollectionInstance* Instance = Collection && GetWorld() ? GetWorld()->GetParameterCollectionInstance(Collection) : nullptr;
	if (!Instance || (!bOn && !bOverlayOn))
	{
		return;
	}
	bOverlayOn = bOn;
	Instance->SetScalarParameterValue(TEXT("GridOn"), bOn ? 1.f : 0.f);
	if (bOn)
	{
		Instance->SetScalarParameterValue(TEXT("GridRadius"), static_cast<float>(GridRadius));
		Instance->SetVectorParameterValue(TEXT("GridCentre"), FLinearColor(Centre.X, Centre.Y, Centre.Z, 0.f));
		Instance->SetVectorParameterValue(TEXT("HomeMin"), FLinearColor(DNIHollow::HomeZone.MinX, DNIHollow::HomeZone.MinY, 0.f, 0.f));
		Instance->SetVectorParameterValue(TEXT("HomeMax"), FLinearColor(DNIHollow::HomeZone.MaxX, DNIHollow::HomeZone.MaxY, 0.f, 0.f));
	}
}

void UDNIPlacementComponent::PushReadout() const
{
	ADNIHUD* HUD = ADNIHUD::Get(this);
	if (!HUD)
	{
		return;
	}
	FDNIGhostReadout Readout;
	Readout.bVisible = IsPlacing() && Placement.bVisible;
	Readout.bValid = Plan.NumValid > 0;
	Readout.bAffordable = Plan.NumValid == 0 || Plan.NumAffordable > 0;
	Readout.Cost = Plan.NumAffordable > 0 ? Plan.Cost : Plan.CostAll;
	Readout.Count = FMath::Max(1, Plan.NumAffordable > 0 ? Plan.NumAffordable : Plan.NumValid);
	Readout.Note = GetNote();
	HUD->SetGhostReadout(Readout);
}

void UDNIPlacementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);

	const APawn* Pawn = GetPawn();
	const UDNIInventoryComponent* Bag = Pawn ? Pawn->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	FName Held;
	const bool bMine = Pawn && (Pawn->IsLocallyControlled() || bAimOverride);
	if (Bag && bAllowed && bMine && !Chosen.IsNone())
	{
		Held = Chosen;
	}
	else if (Bag && bAllowed && bMine && !Bag->GetHeld().IsEmpty() && UDNIBuildSubsystem::FindRule(Bag->GetHeld().Item))
	{
		Held = Bag->GetHeld().Item;
	}
	if (Mode != EMode::Build && !(bAllowed && bMine))
	{
		StopBlueprint();
	}
	SetItem(Mode != EMode::Build ? NAME_None : Held);
	if (!IsPlacing())
	{
		return;
	}
	if (Mode != EMode::Build)
	{
		UpdateBlueprint();
	}
	else
	{
		UpdatePlan();
	}
	ShowGhosts(DeltaTime);
	ShowOverlay(bHasCursor, DNIGrid::Floor(Cursor));
	PushReadout();
}

// ---------------------------------------------------------------- keys

bool UDNIPlacementComponent::PressPlace()
{
	if (Mode == EMode::Copy && bHasCursor)
	{
		bDragging = true;
		DragStart = Cursor;
		DNIFactoryArt::Play(this, TEXT("Build.Tick"), DNIGrid::Floor(Cursor));
		return true;
	}
	if (!IsPlacing() || !Placement.bVisible)
	{
		return false;
	}
	if (Mode == EMode::Paste)
	{
		// All of it or none of it: a half-pasted machine line is worse than none.
		UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
		if (Build && Plan.Pieces.Num() > 0 && Plan.NumAffordable == Plan.Pieces.Num() && !Build->Build(Plan, GetPawn()).IsEmpty())
		{
			return true;
		}
		Pulse = 1.f;
		DNIFactoryArt::Play(this, TEXT("Build.Deny"), Placement.Transform.GetLocation());
		return false;
	}
	const FDNIBuildRule* Rule = UDNIBuildSubsystem::FindRule(Item);
	if (Rule && Rule->bDrag)
	{
		// The line starts at the piece under the cursor and is built on release.
		bDragging = true;
		// Belts: the wheel before pressing lifted the start; from here on it sets the level the path ends at.
		DragStart = Placement.Anchor;
		HeightOffset = 0;
		FirstAxis = -1;
		DNIFactoryArt::Play(this, TEXT("Build.Tick"), Placement.Transform.GetLocation());
		return true;
	}
	UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
	if (Build && Plan.CanBuildAny() && !Build->Build(Plan, GetPawn()).IsEmpty())
	{
		return true;
	}
	Pulse = 1.f;
	DNIFactoryArt::Play(this, TEXT("Build.Deny"), Placement.Transform.GetLocation());
	return false;
}

void UDNIPlacementComponent::ReleasePlace()
{
	if (!bDragging)
	{
		return;
	}
	bDragging = false;
	UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
	if (Mode == EMode::Copy)
	{
		const FDNIBlueprint Copied = Build ? Build->CopyArea(DNIGrid::Flat(DragStart), DNIGrid::Flat(Cursor)) : FDNIBlueprint();
		if (!Copied.IsEmpty())
		{
			Blueprint = Copied;
			DNIFactoryArt::Play(this, TEXT("Build.Rotate"), DNIGrid::Floor(Cursor));
			BeginPaste();
			return;
		}
		Pulse = 1.f;
		DNIFactoryArt::Play(this, TEXT("Build.Deny"), DNIGrid::Floor(Cursor));
		return;
	}
	if (Build && Plan.CanBuildAny() && !Build->Build(Plan, GetPawn()).IsEmpty())
	{
		HeightOffset = 0;
		return;
	}
	Pulse = 1.f;
	DNIFactoryArt::Play(this, TEXT("Build.Deny"), Placement.Transform.GetLocation());
}

bool UDNIPlacementComponent::Cancel()
{
	if (bDragging)
	{
		bDragging = false;
		DNIFactoryArt::Play(this, TEXT("UI.Close"), Placement.Transform.GetLocation());
		return true;
	}
	if (Mode != EMode::Build)
	{
		StopBlueprint();
		DNIFactoryArt::Play(this, TEXT("UI.Close"), Placement.Transform.GetLocation());
		return true;
	}
	if (!Chosen.IsNone())
	{
		StopBuilding();
		return true;
	}
	return false;
}

void UDNIPlacementComponent::Rotate(int32 Steps)
{
	if (IsPlacing())
	{
		Rot = ((Rot + Steps) % 4 + 4) % 4;
		DNIFactoryArt::Play(this, TEXT("Build.Rotate"), Placement.Transform.GetLocation());
	}
}

bool UDNIPlacementComponent::AdjustHeight(int32 Delta)
{
	if (!UsesHeight() || Delta == 0)
	{
		return false;
	}
	const int32 Base = bDragging ? DragStart.Z : (bHasCursor ? Cursor.Z : 0);
	const int32 Wanted = FMath::Clamp(Base + HeightOffset + Delta, 0, DNIGrid::MaxLevel - 1) - Base;
	if (Wanted == HeightOffset)
	{
		return false;
	}
	HeightOffset = Wanted;
	DNIFactoryArt::Play(this, TEXT("Build.Tick"), Placement.Transform.GetLocation(), 1.f, 1.f + 0.08f * HeightOffset);
	return true;
}

// ---------------------------------------------------------------- blueprints

bool UDNIPlacementComponent::BeginCopy()
{
	if (!bAllowed || !GetPawn())
	{
		return false;
	}
	ClearGhosts();
	Mode = EMode::Copy;
	bDragging = false;
	Plan = FDNIBuildPlan();
	Placement = FDNIPlacement();
	return true;
}

bool UDNIPlacementComponent::BeginPaste()
{
	if (!bAllowed || Blueprint.IsEmpty())
	{
		DNIFactoryArt::Play(this, TEXT("Build.Deny"), GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector);
		return false;
	}
	ClearGhosts();
	Mode = EMode::Paste;
	bDragging = false;
	Rot = 0;
	return true;
}

void UDNIPlacementComponent::StopBlueprint()
{
	if (Mode == EMode::Build)
	{
		return;
	}
	Mode = EMode::Build;
	bDragging = false;
	ClearGhosts();
	Plan = FDNIBuildPlan();
	Placement = FDNIPlacement();
	ShowOverlay(false, FVector::ZeroVector);
	if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->SetGhostReadout(FDNIGhostReadout());
	}
}

void UDNIPlacementComponent::UpdateBlueprint()
{
	const UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
	bHasCursor = Build && FindTarget(Cursor);
	Plan = FDNIBuildPlan();
	Placement = FDNIPlacement();
	if (!bHasCursor)
	{
		return;
	}
	if (Mode == EMode::Copy)
	{
		// The selection: the things that would be copied, shown in place as green ghosts.
		const FIntPoint From = bDragging ? DNIGrid::Flat(DragStart) : DNIGrid::Flat(Cursor);
		TArray<AActor*> Picked;
		const FDNIBlueprint Preview = Build->CopyArea(From, DNIGrid::Flat(Cursor), &Picked);
		for (int32 i = 0; i < Picked.Num(); ++i)
		{
			FDNIPlacement& Piece = Plan.Pieces.AddDefaulted_GetRef();
			Piece.Item = Preview.Pieces.IsValidIndex(i) ? Preview.Pieces[i].Item : NAME_None;
			Piece.Class = Picked[i]->GetClass();
			Piece.Transform = Picked[i]->GetActorTransform();
			Piece.bVisible = Piece.bValid = Piece.bAffordable = true;
		}
		Plan.NumValid = Plan.NumAffordable = Plan.Pieces.Num();
		Plan.Note = Plan.Pieces.IsEmpty() ? LOCTEXT("CopyHint", "Drag over belts and machines to copy them")
			: FText::Format(LOCTEXT("CopyCount", "Copy {0} pieces"), Plan.Pieces.Num());
		Placement.bVisible = true;
		Placement.Transform = FTransform(DNIGrid::Floor(Cursor));
		return;
	}
	Plan = Build->PlanBlueprint(Blueprint, Cursor, Rot, GetPawn());
	Placement = Plan.Pieces.Num() > 0 ? Plan.Pieces[0] : FDNIPlacement();
	Placement.bVisible = Plan.Pieces.Num() > 0;
}


bool UDNIPlacementComponent::Undo()
{
	bDragging = false;
	UDNIBuildSubsystem* Build = UDNIBuildSubsystem::Get(this);
	return Build && Build->UndoLast(GetPawn());
}

#undef LOCTEXT_NAMESPACE
