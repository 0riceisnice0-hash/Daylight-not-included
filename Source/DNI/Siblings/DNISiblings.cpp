#include "Siblings/DNISiblings.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Core/DNITypes.h"
#include "Factory/DNIPlacementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Optics/DNIRidgeCollector.h"
#include "Player/DNICharacter.h"
#include "Player/DNIHUD.h"
#include "Save/DNISaveSubsystem.h"
#include "Story/DNIAppearance.h"
#include "Story/DNIValley.h"

#define LOCTEXT_NAMESPACE "DNISiblings"

namespace
{
	const FName TorSaveId(TEXT("PlayerTools.Tor"));

	FDNIAppearance LookOf(EDNISibling Who)
	{
		// Build, Skin, Face, Hair, HairColour, Whiskers, Hat, Shirt, Overalls, Boots (indices into DNIAppearance.cpp's lists).
		FDNIAppearance Look;
		const int32 Ingrid[] = { 2, 0, 2, 4, 4, 0, 0, 4, 1, 0 };   // lean, porcelain, long face, straw plaits, beetroot shirt, denim, mud boots
		const int32 Tor[] = { 0, 1, 1, 1, 4, 2, 2, 1, 4, 2 };      // sturdy, square face, straw crop and beard, wool hat, red shirt, slate
		const int32* Choice = Who == EDNISibling::Ingrid ? Ingrid : Tor;
		for (int32 i = 0; i < static_cast<int32>(EDNILook::Count); ++i)
		{
			Look.Set(static_cast<EDNILook>(i), Choice[i]);
		}
		return Look;
	}

	FRotator FacingTowards(const FVector& Eye, const FVector& Point, double MinPitch, double MaxPitch, double PitchOffset)
	{
		const FRotator Look = (Point - Eye).Rotation();
		return FRotator(FMath::Clamp(Look.Pitch + PitchOffset, MinPitch, MaxPitch), Look.Yaw, 0.0);
	}

	FVector Bezier(const FVector& A, const FVector& B, const FVector& C, const FVector& D, double T)
	{
		const double U = 1.0 - T;
		return A * (U * U * U) + B * (3.0 * U * U * T) + C * (3.0 * U * T * T) + D * (T * T * T);
	}

	constexpr double EyeAboveFeet = 160.0;
	constexpr float LineGap = 2.1f;
}

UDNISiblings* UDNISiblings::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNISiblings>() : nullptr;
}

bool UDNISiblings::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	// Not DNIValley::IsValley(World): it asks another subsystem, and they are still being made.
	return World && World->IsGameWorld() && (DNIValley::IsValleyRun() || World->GetMapName().Contains(TEXT("Valley")))
		&& Super::ShouldCreateSubsystem(Outer);
}

TStatId UDNISiblings::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNISiblings, STATGROUP_Tickables);
}

void UDNISiblings::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Tor exists before the save system reads the farm, so his own record ("PlayerTools.Tor") finds him.
	SpawnTor();
	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(&InWorld))
	{
		StartedHandle = Save->OnGameStarted.AddUObject(this, &UDNISiblings::OnGameStarted);
	}
}

void UDNISiblings::Deinitialize()
{
	if (UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(GetWorld()); Save && StartedHandle.IsValid())
	{
		Save->OnGameStarted.Remove(StartedHandle);
	}
	Super::Deinitialize();
}

ADNICharacter* UDNISiblings::GetCharacter(EDNISibling Who) const
{
	return Of(Who).Body.Get();
}

FText UDNISiblings::GetName(EDNISibling Who)
{
	return Who == EDNISibling::Ingrid ? LOCTEXT("Ingrid", "Ingrid") : LOCTEXT("Tor", "Tor");
}

APlayerController* UDNISiblings::GetPlayer() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetFirstPlayerController() : nullptr;
}

bool UDNISiblings::GroundAt(const FVector& Near, FVector& OutFeet) const
{
	FHitResult Hit;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(TEXT("DNISiblingsGround"), false);
	for (const ADNICharacter* Body : { Of(EDNISibling::Ingrid).Body.Get(), Of(EDNISibling::Tor).Body.Get() })
	{
		if (Body)
		{
			Params.AddIgnoredActor(Body);
		}
	}
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Near + FVector(0.0, 0.0, 3000.0), Near - FVector(0.0, 0.0, 10000.0), Objects, Params))
	{
		OutFeet = Hit.ImpactPoint;
		return true;
	}
	return false;
}

void UDNISiblings::HideFirstPersonOf(ADNICharacter* Character) const
{
	// Arms and tools ride on the camera: only their owner's eye sees them, so the other sibling is a body, not a body with floating hands.
	if (UCameraComponent* Camera = Character ? Character->GetCamera() : nullptr)
	{
		TArray<USceneComponent*> Children;
		Camera->GetChildrenComponents(true, Children);
		for (USceneComponent* Child : Children)
		{
			if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Child); Prim && !Prim->bOnlyOwnerSee)
			{
				Prim->SetOnlyOwnerSee(true);
			}
		}
	}
}

void UDNISiblings::SpawnTor()
{
	UWorld* World = GetWorld();
	if (!World || Of(EDNISibling::Tor).Body.IsValid())
	{
		return;
	}
	const ADNIValleyMarker* Ridge = ADNIValleyMarker::Find(World, DNIValley::Ridge);
	const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World, Ridge ? Ridge->GetActorLocation() : FVector::ZeroVector);
	if (!Ridge && !Collector)
	{
		UE_LOG(LogDNI, Error, TEXT("Siblings: no Ridge marker and no ridge collector on %s: no Tor"), *World->GetMapName());
		return;
	}
	// On the terrace by the collector (the Ridge marker), looking down at the yard's beds.
	// Beside the collector's post (it stands at the terrace lip, so the view down is open), else on the Ridge marker.
	const FVector Near = Collector ? Collector->GetActorLocation() + Collector->GetActorRightVector() * 450.0 - Collector->GetActorForwardVector() * 100.0
		: Ridge->GetActorLocation();
	FVector Feet = Near;
	const bool bGround = GroundAt(Near, Feet);
	const ADNIValleyMarker* Beds = ADNIValleyMarker::Find(World, DNIValley::Beds);
	const ADNIValleyMarker* Yard = ADNIValleyMarker::Find(World, DNIValley::Yard);
	const FVector Below = Beds ? Beds->GetActorLocation() : Yard ? Yard->GetActorLocation() : Feet + FVector(0.0, 50000.0, -40000.0);
	// Not straight at the beds (31 deg down shows his boots and the lip): the valley floor low in frame, the far side above it.
	const FRotator Facing = FacingTowards(Feet + FVector(0.0, 0.0, EyeAboveFeet), Below, -22.0, 0.0, 14.0);

	const FTransform Place(FRotator(0.0, Facing.Yaw, 0.0), Feet + FVector(0.0, 0.0, 84.0 + 8.0));
	ADNICharacter* Tor = World->SpawnActorDeferred<ADNICharacter>(ADNICharacter::StaticClass(), Place, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Tor)
	{
		return;
	}
	Tor->AutoPossessPlayer = EAutoReceiveInput::Disabled;
	Tor->AutoPossessAI = EAutoPossessAI::Disabled;
	Tor->bGiveStartingKit = false;
	Tor->SetSaveId(TorSaveId);
	Tor->SetLook(LookOf(EDNISibling::Tor));
	Tor->SetHome(Feet, Facing);
	Tor->FinishSpawning(Place);
	Tor->SkipStartPlacement();
	Tor->GetCharacterMovement()->bRunPhysicsWithNoController = true;
	if (!bGround)
	{
		// Nothing under him yet: hold him still rather than let him fall through the mountain.
		Tor->GetCharacterMovement()->SetMovementMode(MOVE_None);
		UE_LOG(LogDNI, Warning, TEXT("Siblings: no ground under the Ridge marker at %s; Tor is held there"), *Near.ToCompactString());
	}
	Of(EDNISibling::Tor).Body = Tor;
	Of(EDNISibling::Tor).View = Facing;
	UE_LOG(LogDNI, Display, TEXT("Siblings: Tor at %s (yaw %.0f pitch %.0f)"), *Feet.ToCompactString(), Facing.Yaw, Facing.Pitch);
}

void UDNISiblings::FindIngrid()
{
	if (Of(EDNISibling::Ingrid).Body.IsValid())
	{
		return;
	}
	APlayerController* Player = GetPlayer();
	ADNICharacter* Pawn = Player ? Cast<ADNICharacter>(Player->GetPawn()) : nullptr;
	if (!Pawn || Pawn == Of(EDNISibling::Tor).Body.Get())
	{
		return;
	}
	Of(EDNISibling::Ingrid).Body = Pawn;
	Pawn->SetLook(LookOf(EDNISibling::Ingrid));
	Pawn->GetCharacterMovement()->bRunPhysicsWithNoController = true;
	HideFirstPersonOf(Pawn);
	HideFirstPersonOf(Of(EDNISibling::Tor).Body.Get());

	// Her start: a few metres behind the beds, facing the ridge collector, so the first frame is the beds below and the ridge above.
	UWorld* World = GetWorld();
	const ADNIValleyMarker* Beds = ADNIValleyMarker::Find(World, DNIValley::Beds);
	const ADNIValleyMarker* Yard = ADNIValleyMarker::Find(World, DNIValley::Yard);
	const AActor* Anchor = Beds ? static_cast<const AActor*>(Beds) : Yard;
	if (!Anchor)
	{
		return;
	}
	const ADNIRidgeCollector* Collector = ADNIRidgeCollector::FindNearest(World, Anchor->GetActorLocation());
	const FVector Up = Collector ? Collector->GetPivotLocation() : Anchor->GetActorLocation() + FVector(0.0, -70000.0, 44000.0);
	const FVector Away = (Anchor->GetActorLocation() - Up).GetSafeNormal2D();
	FVector Feet = Anchor->GetActorLocation() + Away * 800.0;
	GroundAt(Feet, Feet);
	const FRotator Facing = FacingTowards(Feet + FVector(0.0, 0.0, EyeAboveFeet), Up, 0.0, 25.0, -14.0);
	Pawn->SetHome(Feet, Facing);
	if (!bLoaded && !bIngridPlaced)
	{
		bIngridPlaced = true;
		Pawn->ReturnToTerrace(false);
	}
	Of(EDNISibling::Ingrid).View = Facing;
	UE_LOG(LogDNI, Display, TEXT("Siblings: Ingrid's place %s (yaw %.0f pitch %.0f)"), *Feet.ToCompactString(), Facing.Yaw, Facing.Pitch);
}

void UDNISiblings::Tick(float DeltaTime)
{
	FindIngrid();

	// The one not being played stands still: once on the ground, movement is switched off until they are played again.
	for (int32 i = 0; i < 2; ++i)
	{
		ADNICharacter* Body = Siblings[i].Body.Get();
		if (Body && !Body->GetController())
		{
			UCharacterMovementComponent* Move = Body->GetCharacterMovement();
			if (Move->MovementMode == MOVE_None)
			{
				continue;
			}
			if (Move->IsMovingOnGround())
			{
				Move->StopMovementImmediately();
				Move->DisableMovement();
			}
		}
	}

	if (Flight.IsSet())
	{
		TickFlight(DeltaTime);
	}

	if (!Queue.IsEmpty())
	{
		NextLine -= DeltaTime;
		if (NextLine <= 0.f)
		{
			const FLine Line = Queue[0];
			Queue.RemoveAt(0);
			if (ADNIHUD* HUD = ADNIHUD::Get(GetPlayer()))
			{
				HUD->Notify(Line.bHint ? Line.Text : FText::Format(LOCTEXT("RadioLine", "{0}: \u201C{1}\u201D"), GetName(Line.Who), Line.Text));
			}
			NextLine = LineGap;
		}
	}
}

// ---------------------------------------------------------------- switching

bool UDNISiblings::Switch(APlayerController* Player)
{
	if (Flight.IsSet())
	{
		EndFlight();
		return true;
	}
	FindIngrid();
	const EDNISibling From = Active;
	const EDNISibling To = Other(From);
	ADNICharacter* Leaving = GetCharacter(From);
	ADNICharacter* Coming = GetCharacter(To);
	if (!Player || !Coming || Player->GetPawn() != Leaving)
	{
		return false;
	}
	// Whoever is left stops where they are: nothing in use, nothing being placed, no momentum.
	Of(From).View = Player->GetControlRotation();
	Leaving->ReleaseUse();
	Leaving->SetSteady(false);
	if (UDNIPlacementComponent* Placement = Leaving->GetPlacement())
	{
		Placement->StopBlueprint();
		Placement->StopBuilding();
	}
	Leaving->GetCharacterMovement()->StopMovementImmediately();
	Possess(Player, To, !bShownDistance);
	bShownDistance = true;
	return true;
}

void UDNISiblings::Possess(APlayerController* Player, EDNISibling Who, bool bLong)
{
	ADNICharacter* Body = GetCharacter(Who);
	ADNICharacter* Was = Cast<ADNICharacter>(Player->GetPawn());
	if (!Body)
	{
		return;
	}
	FFlight Move;
	if (bLong && Was && Was != Body)
	{
		Move.From = Was->GetCamera()->GetComponentLocation();
		Move.FromView = Player->GetControlRotation().Quaternion();
		Move.Fov = Was->GetCamera()->FieldOfView;
	}
	if (Was != Body)
	{
		Player->Possess(Body);
	}
	if (Body->GetCharacterMovement()->MovementMode == MOVE_None)
	{
		Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	Player->SetControlRotation(Of(Who).View);
	Active = Who;
	HideFirstPersonOf(Body);
	if (Was && Was != Body)
	{
		HideFirstPersonOf(Was);
	}

	if (bLong && Was && Was != Body)
	{
		// The first switch shows how far apart they are: up out of one place and down into the other, about four seconds, G skips.
		if (!FlightCamera)
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			FlightCamera = GetWorld()->SpawnActor<ACameraActor>(Move.From, Move.FromView.Rotator(), Params);
		}
		if (FlightCamera)
		{
			FlightCamera->GetCameraComponent()->SetFieldOfView(Move.Fov);
			FlightCamera->GetCameraComponent()->bConstrainAspectRatio = false;
			FlightCamera->SetActorLocationAndRotation(Move.From, Move.FromView);
			Player->SetViewTarget(FlightCamera);
			Player->SetIgnoreMoveInput(true);
			Player->SetIgnoreLookInput(true);
			Flight = Move;
			return;
		}
	}
	if (Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, QuickSwitchSeconds, FLinearColor::Black);
	}
	if (ADNIHUD* HUD = ADNIHUD::Get(Player))
	{
		HUD->Notify(Who == EDNISibling::Ingrid ? LOCTEXT("NowIngrid", "Ingrid, in the yard") : LOCTEXT("NowTor", "Tor, at the mirror station"));
	}
}

void UDNISiblings::TickFlight(float DeltaTime)
{
	FFlight& Move = Flight.GetValue();
	ADNICharacter* Body = GetCharacter(Active);
	if (!Body || !FlightCamera)
	{
		EndFlight();
		return;
	}
	Move.Time += DeltaTime;
	const double T = FMath::Clamp(Move.Time / LongSwitchSeconds, 0.f, 1.f);
	const double S = FMath::SmoothStep(0.0, 1.0, T);
	const FVector To = Body->GetCamera()->GetComponentLocation();
	const double Apart = FVector::Dist(Move.From, To);
	const double Lift = FMath::Max(3000.0, Apart * 0.35);
	// Up out of the first place first (so a valley floor's slopes do not get in the way), then over and down into the other.
	const FVector C1 = Move.From + FVector(0.0, 0.0, Lift + FMath::Max(0.0, To.Z - Move.From.Z) * 0.8);
	const FVector C2 = To + FVector(0.0, 0.0, Lift * 0.6) + (Move.From - To).GetSafeNormal2D() * Lift * 0.4;
	const FVector Where = Bezier(Move.From, C1, C2, To, S);

	// Look: turn to find the other sibling early, keep them in view, settle into their own view at the end.
	const FQuat AtThem = (Body->GetActorLocation() - Where).Rotation().Quaternion();
	const FQuat End = Of(Active).View.Quaternion();
	FQuat View = FQuat::Slerp(Move.FromView, AtThem, FMath::SmoothStep(0.0, 0.3, S));
	View = FQuat::Slerp(View, End, FMath::SmoothStep(0.72, 1.0, S));
	FlightCamera->SetActorLocationAndRotation(Where, View);
	if (T >= 1.0)
	{
		EndFlight();
	}
}

void UDNISiblings::EndFlight()
{
	Flight.Reset();
	APlayerController* Player = GetPlayer();
	if (!Player)
	{
		return;
	}
	Player->SetIgnoreMoveInput(false);
	Player->SetIgnoreLookInput(false);
	if (APawn* Pawn = Player->GetPawn())
	{
		Player->SetViewTarget(Pawn);
		Player->SetControlRotation(Of(Active).View);
	}
	if (ADNIHUD* HUD = ADNIHUD::Get(Player))
	{
		HUD->Notify(Active == EDNISibling::Ingrid ? LOCTEXT("NowIngrid2", "Ingrid, in the yard. G switches back.")
			: LOCTEXT("NowTor2", "Tor, at the mirror station. G switches back."));
	}
}

// ---------------------------------------------------------------- radio

void UDNISiblings::Say(const TArray<FLine>& Lines)
{
	// A new call replaces whatever was still to be said.
	Queue = Lines;
	NextLine = 0.f;
}

void UDNISiblings::Radio(APlayerController* Player)
{
	if (!Player || Flight.IsSet())
	{
		return;
	}
	using L = FLine;
	const EDNISibling I = EDNISibling::Ingrid;
	const EDNISibling T = EDNISibling::Tor;
	if (Active == I)
	{
		// The farmer asks for light where she is looking (a bed, the ground), or at the beds if she is looking at the sky.
		FVector Target = FVector::ZeroVector;
		bool bFound = false;
		if (ADNICharacter* Body = GetCharacter(I))
		{
			const FVector Eye = Body->GetCamera()->GetComponentLocation();
			FHitResult Hit;
			FCollisionQueryParams Params(TEXT("DNIRadioMark"), false, Body);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Player->GetControlRotation().Vector() * 20000.0, ECC_Visibility, Params))
			{
				Target = Hit.ImpactPoint;
				bFound = true;
			}
		}
		if (!bFound)
		{
			if (const ADNIValleyMarker* Beds = ADNIValleyMarker::Find(GetWorld(), DNIValley::Beds))
			{
				Target = Beds->GetActorLocation();
				bFound = true;
			}
		}
		if (bFound)
		{
			bHasRequest = true;
			RequestTarget = Target;
			OnLightRequested.Broadcast(Target);
		}
		static const TArray<TArray<L>> Calls = {
			{ { I, LOCTEXT("I1a", "Tor? Can you move the sun left?") }, { T, LOCTEXT("I1b", "Your left or mine?") },
			  { I, LOCTEXT("I1c", "The left with the tomatoes in it. I've marked it.") } },
			{ { I, LOCTEXT("I2a", "Light, please. Same bed.") }, { T, LOCTEXT("I2b", "One sun, coming down. Mind your eyes.") } },
			{ { I, LOCTEXT("I3a", "It's sliding off the bed.") }, { T, LOCTEXT("I3b", "That's the sun's fault. I'll have a word with it.") } },
			{ { I, LOCTEXT("I4a", "Are you awake up there?") },
			  { T, LOCTEXT("I4b", "I'm standing in the only sunshine in the valley. Of course I'm awake.") } },
			{ { I, LOCTEXT("I5a", "Bit to the right.") }, { T, LOCTEXT("I5b", "My right is your left. We've been through this.") } },
		};
		TArray<L> Lines = Calls[RadioCount[0]++ % Calls.Num()];
		if (bFound)
		{
			// Asking does not move anything: Tor has to do it, and in solo Tor is the player. Say so.
			Lines.Add({ T, LOCTEXT("SwitchHint", "Light asked for and marked. Press G to be Tor at the mirror station and aim it."), true });
		}
		Say(Lines);
	}
	else
	{
		static const TArray<TArray<L>> Calls = {
			{ { T, LOCTEXT("T1a", "Ingrid, where do you want it?") }, { I, LOCTEXT("T1b", "On the tomatoes. Not on the cat.") } },
			{ { T, LOCTEXT("T2a", "Light's on its way. Don't stand in it with your mouth open.") }, { I, LOCTEXT("T2b", "No promises.") } },
			{ { T, LOCTEXT("T3a", "How's it looking down there?") }, { I, LOCTEXT("T3b", "Bright. Green. Slightly smug.") } },
			{ { T, LOCTEXT("T4a", "There's a view up here, you know.") }, { I, LOCTEXT("T4b", "There's a tomato down here. Priorities.") } },
		};
		Say(Calls[RadioCount[1]++ % Calls.Num()]);
	}
}

// ---------------------------------------------------------------- saving

void UDNISiblings::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	FindIngrid();
	uint8 ActiveByte = static_cast<uint8>(Active);
	Ar << ActiveByte << bShownDistance << bHasRequest << RequestTarget << RadioCount[0] << RadioCount[1];
	const APlayerController* Player = GetPlayer();
	for (int32 i = 0; i < 2; ++i)
	{
		ADNICharacter* Body = Siblings[i].Body.Get();
		bool bValid = Body != nullptr;
		FVector Place = Body ? Body->GetActorLocation() : FVector::ZeroVector;
		FRotator View = Siblings[i].View;
		if (Body && Player && Player->GetPawn() == Body)
		{
			View = Player->GetControlRotation();
		}
		Ar << bValid << Place << View;
		if (bValid)
		{
			// The bag (and the held slot) of each: the save system's own "player inventory" is only the one being played.
			UDNIInventoryComponent* Bag = Body ? Body->GetInventory() : NewObject<UDNIInventoryComponent>(GetTransientPackage());
			Bag->SaveState(Ar);
		}
		if (Ar.IsLoading())
		{
			bLoadedValid[i] = bValid;
			LoadedPlace[i] = Place;
			LoadedView[i] = View;
		}
	}
	if (Ar.IsLoading())
	{
		Active = ActiveByte == 1 ? EDNISibling::Tor : EDNISibling::Ingrid;
		bLoaded = true;
		bIngridPlaced = true;
	}
}

void UDNISiblings::OnGameStarted()
{
	FindIngrid();
	if (bLoaded)
	{
		ApplyLoaded();
	}
}

void UDNISiblings::ApplyLoaded()
{
	APlayerController* Player = GetPlayer();
	for (int32 i = 0; i < 2; ++i)
	{
		ADNICharacter* Body = Siblings[i].Body.Get();
		if (!Body || !bLoadedValid[i])
		{
			continue;
		}
		Body->GetCharacterMovement()->StopMovementImmediately();
		Body->SetActorLocationAndRotation(LoadedPlace[i], FRotator(0.0, LoadedView[i].Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		Siblings[i].View = FRotator(LoadedView[i].Pitch, LoadedView[i].Yaw, 0.0);
	}
	if (Player)
	{
		const bool bLong = false;
		Possess(Player, Active, bLong);
	}
	bLoaded = false;
	UE_LOG(LogDNI, Display, TEXT("Siblings: continued as %s; Ingrid at %s, Tor at %s"), *GetName(Active).ToString(),
		*LoadedPlace[0].ToCompactString(), *LoadedPlace[1].ToCompactString());
}

// ---------------------------------------------------------------- test commands (scripted proofs; say so in any report)

namespace
{
	FString DescribeSiblings(UWorld* World)
	{
		UDNISiblings* Siblings = UDNISiblings::Get(World);
		if (!Siblings)
		{
			return TEXT("no siblings in this world (not a valley map)");
		}
		const APlayerController* Player = World->GetFirstPlayerController();
		FString Out = FString::Printf(TEXT("map %s, playing %s, switching %d"), *World->GetMapName(),
			*UDNISiblings::GetName(Siblings->GetActive()).ToString(), Siblings->IsSwitching() ? 1 : 0);
		for (const EDNISibling Who : { EDNISibling::Ingrid, EDNISibling::Tor })
		{
			const ADNICharacter* Body = Siblings->GetCharacter(Who);
			if (!Body)
			{
				Out += FString::Printf(TEXT("\n  %s: missing"), *UDNISiblings::GetName(Who).ToString());
				continue;
			}
			const bool bPlayed = Player && Player->GetPawn() == Body;
			const FRotator View = bPlayed ? Player->GetControlRotation() : Body->GetActorRotation();
			FString Bag;
			for (int32 i = 0; i < UDNIInventoryComponent::TotalSlots; ++i)
			{
				const FDNIStack& Stack = Body->GetInventory()->GetSlot(i);
				if (!Stack.IsEmpty())
				{
					Bag += FString::Printf(TEXT("%s x%d, "), *Stack.Item.ToString(), Stack.Count);
				}
			}
			Out += FString::Printf(TEXT("\n  %s: %s at %s yaw %.1f pitch %.1f, move mode %d, held '%s' (slot %d), bag [%s]"),
				*UDNISiblings::GetName(Who).ToString(), bPlayed ? TEXT("PLAYED") : TEXT("idle"), *Body->GetActorLocation().ToCompactString(),
				View.Yaw, View.Pitch, static_cast<int32>(Body->GetCharacterMovement()->MovementMode),
				*Body->GetInventory()->GetHeld().Item.ToString(), Body->GetInventory()->GetSelected(), *Bag);
		}
		FVector Request;
		if (Siblings->GetRequest(Request))
		{
			Out += FString::Printf(TEXT("\n  light request at %s"), *Request.ToCompactString());
		}
		for (TActorIterator<ADNIRidgeCollector> It(World); It; ++It)
		{
			Out += FString::Printf(TEXT("\n  collector %s goal %s"), *It->GetName(), *It->GetCurrentTarget().ToCompactString());
		}
		if (const UDNIFarmState* Farm = World->GetSubsystem<UDNIFarmState>())
		{
			Out += FString::Printf(TEXT("\n  wallet %d"), Farm->GetMoney());
		}
		if (const UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(World))
		{
			Out += FString::Printf(TEXT("\n  save slot %d in %s"), Save->GetActiveSlot(), *Save->GetFolder());
		}
		return Out;
	}

	void Report(UWorld* World, const FString& Label)
	{
		const FString Text = FString::Printf(TEXT("[Siblings] %s %s: %s\n"), *FDateTime::Now().ToString(TEXT("%H:%M:%S")), *Label, *DescribeSiblings(World));
		UE_LOG(LogDNI, Display, TEXT("%s"), *Text);
		FFileHelper::SaveStringToFile(Text, *(FPaths::ProjectSavedDir() / TEXT("siblings_report.txt")),
			FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
	}

	FAutoConsoleCommandWithWorldAndArgs GCmdReport(TEXT("dni.Siblings.Report"),
		TEXT("dni.Siblings.Report [label]: both siblings' places, views, bags, the collector goal and wallet, to the log and Saved/siblings_report.txt."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			Report(World, Args.Num() > 0 ? Args[0] : FString(TEXT("report")));
		}));
	FAutoConsoleCommandWithWorld GCmdSwitch(TEXT("dni.Siblings.Switch"), TEXT("Same as G: switch to the other sibling."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDNISiblings* Siblings = UDNISiblings::Get(World))
			{
				Siblings->Switch(World->GetFirstPlayerController());
			}
		}));
	FAutoConsoleCommandWithWorld GCmdRadio(TEXT("dni.Siblings.Radio"), TEXT("Same as T: radio the other sibling."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDNISiblings* Siblings = UDNISiblings::Get(World))
			{
				Siblings->Radio(World->GetFirstPlayerController());
			}
		}));
	FAutoConsoleCommandWithWorldAndArgs GCmdNew(TEXT("dni.Siblings.NewGame"),
		TEXT("dni.Siblings.NewGame <slot>: starts a new farm in that slot (tests run with -DNITestSaves: Saved/SaveGames/Valley/Test)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(World);
			const int32 Slot = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 4;
			UE_LOG(LogDNI, Display, TEXT("[Siblings] new game in slot %d: %s"), Slot, Save && Save->NewGame(Slot) ? TEXT("starting") : TEXT("failed"));
		}));
	FAutoConsoleCommandWithWorld GCmdContinue(TEXT("dni.Siblings.SaveAndContinue"),
		TEXT("Saves the farm now, then loads that slot again, as Continue would after a restart (save/continue proof)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			UDNISaveSubsystem* Save = UDNISaveSubsystem::Get(World);
			if (!Save || Save->GetActiveSlot() == INDEX_NONE)
			{
				UE_LOG(LogDNI, Error, TEXT("[Siblings] no farm is being played: nothing to save and continue"));
				return;
			}
			Report(World, TEXT("before-save"));
			const bool bSaved = Save->SaveNow();
			const int32 Slot = Save->GetActiveSlot();
			UE_LOG(LogDNI, Display, TEXT("[Siblings] saved slot %d: %d; continuing it"), Slot, bSaved ? 1 : 0);
			Save->LoadGame(Slot);
		}));
}

#undef LOCTEXT_NAMESPACE
