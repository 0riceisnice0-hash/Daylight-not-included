#include "Factory/DNIConveyor.h"
#include "Player/DNIArt.h"

#include "Audio/DNIAudioSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DNIGame.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIFactorySubsystem.h"
#include "GameFramework/Pawn.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNIConveyor"

namespace
{
	constexpr double Half = DNIGrid::Cell * 0.5;
	constexpr double ArcLength = Half * UE_DOUBLE_HALF_PI;
	/** Rise of a ramp over its run, as an angle. */
	const double RampPitch = FMath::Atan2(DNIGrid::Level, 2.0 * DNIGrid::Cell);
	/** Old belt art (SM_Fac_*) has its rubber 4 cm higher than the agreed 30. */
	constexpr double OldArtDrop = 4.0;
}

// ---------------------------------------------------------------- the shared lane

ADNIBeltPiece::ADNIBeltPiece()
{
	// Ticks only for the landing bounce.
	bKeepsTicking = false;
	Footprint.Size = FIntVector(1, 1, 1);
	Footprint.bFloats = true;
}

void ADNIBeltPiece::BeginPlay()
{
	Super::BeginPlay();
	if (!IsGhost())
	{
		if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
		{
			Audio->SetLoopEmitter(TEXT("Belt.Loop"), this, 1.f);
		}
	}
}

void ADNIBeltPiece::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!IsGhost())
	{
		if (UDNIAudioSubsystem* Audio = UDNIAudioSubsystem::Get(this))
		{
			Audio->ClearLoopEmitter(TEXT("Belt.Loop"), this);
		}
	}
	Super::EndPlay(Reason);
}

void ADNIBeltPiece::GetInputs(TArray<FDNIBeltPort>& Out) const
{
	const FIntVector Cell = GetGrid();
	const FIntPoint Forward = GetFacing();
	const FIntPoint Right = DNIGrid::Step(GetRot() + 1);
	Out.Add({ Cell, Forward, 0 });
	Out.Add({ Cell, Right, -1 });          // from the left neighbour, travelling right
	Out.Add({ Cell, FIntPoint(-Right.X, -Right.Y), 1 });
}

void ADNIBeltPiece::GetOutputs(TArray<FDNIBeltPort>& Out) const
{
	Out.Add({ GetGrid(), GetFacing(), 0 });
}

double ADNIBeltPiece::LengthFor(int8 From) const
{
	return From == 0 ? DNIGrid::Cell - ExitInset() : ArcLength;
}

FVector ADNIBeltPiece::LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const
{
	OutPitch = 0.0;
	const double Exit = Half - ExitInset();
	if (From == 0)
	{
		OutYaw = 0.0;
		return FVector(Exit - Left, 0.0, DNIGrid::BeltSurface);
	}
	const double Side = From;
	const double Length = LengthFor(From);
	if (Left > Length)
	{
		// Still on its way in from the side edge.
		OutYaw = -Side * UE_DOUBLE_HALF_PI;
		return FVector(0.0, Side * (Half + Left - Length), DNIGrid::BeltSurface);
	}
	const double Angle = (1.0 - Left / Length) * UE_DOUBLE_HALF_PI;
	OutYaw = -Side * (UE_DOUBLE_HALF_PI - Angle);
	return FVector(Half - Half * FMath::Cos(Angle), Side * (Half - Half * FMath::Sin(Angle)), DNIGrid::BeltSurface);
}

double ADNIBeltPiece::RoomFor(int8 From, double Overshoot) const
{
	// Ways in meet at the exit, so distance left is the one measure they share.
	const double Start = LengthFor(From) + Overshoot;
	double Room = Start;
	for (const FDNIBeltItem& Item : Items)
	{
		if (Item.Left < Start + Spacing)
		{
			Room = FMath::Min(Room, Start - Item.Left);
		}
	}
	return Room;
}

void ADNIBeltPiece::Enter(FName Item, int8 From, double Left, uint16 Look, float Travelled)
{
	FDNIBeltItem New;
	New.Item = Item;
	New.From = From;
	New.Left = Left;
	New.Look = Look;
	New.Travelled = Travelled;
	int32 At = Items.Num();
	while (At > 0 && Items[At - 1].Left > Left)
	{
		--At;
	}
	Items.Insert(New, At);
	OnEntered(From);
}

bool ADNIBeltPiece::CanInsertMiddle() const
{
	const double Middle = LengthFor(0) * 0.5;
	for (const FDNIBeltItem& Item : Items)
	{
		if (FMath::Abs(Item.Left - Middle) < Spacing)
		{
			return false;
		}
	}
	return true;
}

void ADNIBeltPiece::InsertMiddle(FName Item, float Hidden)
{
	Enter(Item, 0, LengthFor(0) * 0.5, static_cast<uint16>(FMath::RandRange(0, 65535)), 0.f);
	for (FDNIBeltItem& On : Items)
	{
		if (On.Item == Item && FMath::IsNearlyEqual(On.Left, LengthFor(0) * 0.5))
		{
			On.Hidden = Hidden;
		}
	}
}

FTransform ADNIBeltPiece::GetItemTransform(const FDNIBeltItem& Item) const
{
	double Yaw = 0.0;
	double Pitch = 0.0;
	const FVector At = LocalPoint(Item.From, Item.Left, Yaw, Pitch);

	// Each item keeps its own lane, facing and gait, so a queue never looks stamped out.
	const double Lane = ((Item.Look & 15) / 15.0 - 0.5) * 9.0;
	const double Facing = ((Item.Look >> 4) & 63) / 63.0 * UE_DOUBLE_TWO_PI;
	const double Gait = ((Item.Look >> 10) & 31) / 31.0;
	const FVector Along(FMath::Cos(Yaw) * FMath::Cos(Pitch), FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch));
	const FVector Across(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0.0);
	const FVector Up = FVector::CrossProduct(Along, Across);

	const double Phase = Item.Travelled / (8.5 + 3.0 * Gait);
	const double Wobble = FMath::Sin(Phase) * (0.08 + 0.06 * Gait);
	const double Roll = FMath::Sin(Phase * 0.63 + Facing) * 0.07;
	const FQuat Tilt = FQuat(Across, -Pitch + Wobble) * FQuat(Along, Roll) * FQuat(FVector::UpVector, Facing);

	bool bTomatoStyle = true;
	DNIFactoryArt::BeltMesh(Item.Item, bTomatoStyle);
	const FVector Point = At + Across * Lane + Up * 0.5;
	const FTransform Local = bTomatoStyle ? DNIFactoryArt::FruitAt(Point, Tilt) : FTransform(Tilt, Point);
	return Local * GetActorTransform();
}

void ADNIBeltPiece::GetSupportPoints(TArray<TPair<FIntVector, double>>& Out) const
{
	const FIntVector Cell = GetGrid();
	if (Cell.Z > 0)
	{
		Out.Emplace(Cell, Cell.Z * DNIGrid::Level + 8.0);
	}
}

FText ADNIBeltPiece::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Items.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("TakeOff", "Take {0} off the belt"), Items.Num());
}

void ADNIBeltPiece::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	if (!Bag || Items.IsEmpty())
	{
		return;
	}
	const int32 Before = Items.Num();
	for (int32 i = Items.Num() - 1; i >= 0; --i)
	{
		if (Bag->Add(Items[i].Item, 1) == 1)
		{
			Items.RemoveAt(i);
		}
	}
	if (Items.Num() < Before)
	{
		DNIFactoryArt::Play(this, TEXT("Plant.Pick"), GetActorLocation());
	}
	else if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("BagFull", "No room in your bag"));
	}
}

void ADNIBeltPiece::GetContents(TArray<FDNIStack>& Out) const
{
	for (const FDNIBeltItem& Item : Items)
	{
		FDNIStack* Stack = Out.FindByPredicate([&Item](const FDNIStack& S) { return S.Item == Item.Item; });
		if (!Stack)
		{
			Stack = &Out.AddDefaulted_GetRef();
			Stack->Item = Item.Item;
		}
		++Stack->Count;
	}
}

void ADNIBeltPiece::ClearContents()
{
	Items.Reset();
}

void ADNIBeltPiece::SaveContents(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = Items.Num();
	Ar << Version << Num;
	if (Ar.IsLoading())
	{
		Items.Reset();
		Num = FMath::Clamp(Num, 0, 64);
	}
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FDNIBeltItem Item = Ar.IsLoading() ? FDNIBeltItem() : Items[i];
		Ar << Item.Item << Item.Left << Item.From << Item.Look << Item.Travelled;
		if (Ar.IsLoading() && DNIItems::Find(Item.Item) && FMath::IsFinite(Item.Left))
		{
			Item.From = FMath::Clamp<int8>(Item.From, -1, 1);
			Items.Add(Item);
		}
	}
	if (Ar.IsLoading())
	{
		Items.StableSort([](const FDNIBeltItem& A, const FDNIBeltItem& B) { return A.Left < B.Left; });
		if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
		{
			Factory->MarkDirty();
		}
	}
}

void ADNIBeltPiece::ShowTread(UStaticMeshComponent* Rubber)
{
	// The material moves the tread by itself: position = data 0 + data 1 * time (metres). One speed, so this is set once.
	const FIntVector Cell = GetGrid();
	Rubber->SetCustomPrimitiveDataFloat(0, (FMath::Abs(Cell.X * 37 + Cell.Y * 61 + Cell.Z * 13) % 100) / 100.f);
	Rubber->SetCustomPrimitiveDataFloat(1, static_cast<float>(Speed * ADNIConveyor::SpeedFactor(ADNIConveyor::BeltTier(this)) / 100.0));
}

void ADNIBeltPiece::DressBelt(UStaticMeshComponent* Frame, UStaticMeshComponent* Rubber, bool bTurn, int8 Side)
{
	Frame->SetRelativeTransform(FTransform::Identity);
	Rubber->SetRelativeTransform(FTransform::Identity);
	Rubber->SetVisibility(true);
	const TCHAR* Whole = bTurn ? TEXT("SM_Belt_Turn") : TEXT("SM_Belt_Straight");
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(Whole))
	{
		DNIArt::SetMesh(Frame, Art);
		Rubber->SetVisibility(false);
		ShowTread(Frame);
	}
	else if (DNIFactoryArt::Mesh(TEXT("SM_Fac_BeltFrame")))
	{
		DNIFactoryArt::DressAny(Frame, { bTurn ? TEXT("SM_Fac_BeltCornerFrame") : TEXT("SM_Fac_BeltFrame") }, FVector(98.0, 72.0, 24.0), FVector(0.0, 0.0, 12.0));
		DNIFactoryArt::DressAny(Rubber, { bTurn ? TEXT("SM_Fac_BeltCornerRubber") : TEXT("SM_Fac_BeltRubber") }, FVector(100.0, 60.0, 6.0), FVector(0.0, 0.0, 27.0));
		Frame->SetRelativeLocation(FVector(0.0, 0.0, -OldArtDrop));
		Rubber->SetRelativeLocation(FVector(0.0, 0.0, -OldArtDrop));
		ShowTread(Rubber);
	}
	else
	{
		DNIFactoryArt::DressAny(Frame, {}, FVector(98.0, 72.0, 24.0), FVector(0.0, 0.0, 12.0));
		DNIFactoryArt::DressAny(Rubber, {}, FVector(100.0, 60.0, 6.0), FVector(0.0, 0.0, 27.0));
	}
	if (bTurn && Side > 0)
	{
		// The turn art is fed from the left; the other hand is its mirror image.
		for (UStaticMeshComponent* Part : { Frame, Rubber })
		{
			const FVector Scale = Part->GetRelativeScale3D();
			Part->SetRelativeScale3D(FVector(Scale.X, -Scale.Y, Scale.Z));
		}
	}
}

// ---------------------------------------------------------------- straight and turns

ADNIConveyor::ADNIConveyor()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
}

void ADNIConveyor::BeginPlay()
{
	SetFed(1);
	Super::BeginPlay();
}

void ADNIConveyor::SetFed(uint8 Fed)
{
	const int8 Wanted = Fed == 2 ? -1 : Fed == 4 ? 1 : 0;
	if (Wanted == Shape)
	{
		return;
	}
	Shape = Wanted;
	Redress();
}

void ADNIConveyor::Redress()
{
	DressBelt(Frame, Rubber, Shape != 0, Shape);
	if (Shape == 0 && BeltTier(this) >= 2)
	{
		if (UStaticMesh* Better = DNIFactoryArt::Mesh(TEXT("SM_Belt_Straight_T2")))
		{
			DNIArt::SetMesh(Frame, Better);
			Rubber->SetVisibility(false);
			ShowTread(Frame);
		}
	}
}

int32 ADNIConveyor::BeltTier(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UDNIFarmState* Farm = World ? World->GetSubsystem<UDNIFarmState>() : nullptr;
	return Farm ? Farm->GetCounter(TEXT("Upgrade.BeltTier")) : 0;
}

// ---------------------------------------------------------------- ramps

ADNIBeltRamp::ADNIBeltRamp()
{
	Footprint.Size = FIntVector(2, 1, 2);
	// Low end in the back cell; the far cell is taken on both levels, as the belt rises through it.
	Footprint.Only = { FIntVector(0, 0, 0), FIntVector(1, 0, 0), FIntVector(1, 0, 1) };
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
}

ADNIBeltRampDown::ADNIBeltRampDown()
{
	Footprint.Only = { FIntVector(0, 0, 0), FIntVector(0, 0, 1), FIntVector(1, 0, 0) };
}

void ADNIBeltRamp::BeginPlay()
{
	// Down is the same ramp turned round, with the items running the other way.
	const double Yaw180 = IsDown() ? 180.0 : 0.0;
	Frame->SetRelativeTransform(FTransform::Identity);
	Rubber->SetRelativeTransform(FTransform::Identity);
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Belt_Ramp")))
	{
		DNIArt::SetMesh(Frame, Art);
		Frame->SetRelativeRotation(FRotator(0.0, Yaw180, 0.0));
		Rubber->SetVisibility(false);
		ShowTread(Frame);
	}
	else
	{
		// Old belt art stretched along the slope, its surface line from (-100, 30) to (100, 130).
		const double Degrees = FMath::RadiansToDegrees(RampPitch);
		const double Rubber34 = DNIFactoryArt::Mesh(TEXT("SM_Fac_BeltFrame")) ? 34.0 : 30.0;
		const FQuat Tilt = FQuat(FRotator(0.0, Yaw180, 0.0)) * FQuat(FRotator(Degrees, 0.0, 0.0));
		const FVector Mid(0.0, 0.0, 80.0);
		const FVector Origin = Mid - Tilt.RotateVector(FVector(0.0, 0.0, Rubber34));
		DNIFactoryArt::DressAny(Frame, { TEXT("SM_Fac_BeltFrame") }, FVector(98.0, 72.0, 24.0), FVector(0.0, 0.0, 12.0));
		DNIFactoryArt::DressAny(Rubber, { TEXT("SM_Fac_BeltRubber") }, FVector(100.0, 60.0, 6.0), FVector(0.0, 0.0, 27.0));
		for (UStaticMeshComponent* Part : { Frame.Get(), Rubber.Get() })
		{
			const FVector Grey = Part->GetRelativeLocation();
			const FVector Scale = Part->GetRelativeScale3D();
			Part->SetRelativeRotation(Tilt);
			Part->SetRelativeLocation(Origin + Tilt.RotateVector(Grey));
			Part->SetRelativeScale3D(FVector(Scale.X * 2.236, Scale.Y, Scale.Z));
		}
		ShowTread(Rubber);
	}
	Super::BeginPlay();
}

void ADNIBeltRamp::GetInputs(TArray<FDNIBeltPort>& Out) const
{
	// Up: in at the low back cell. Down: in at the high back cell.
	const FIntVector Low = GetGrid();
	Out.Add({ IsDown() ? Low + FIntVector(0, 0, 1) : Low, GetFacing(), 0 });
}

void ADNIBeltRamp::GetOutputs(TArray<FDNIBeltPort>& Out) const
{
	const FIntVector Front = DNIGrid::Offset(GetGrid(), GetFacing());
	Out.Add({ IsDown() ? Front : Front + FIntVector(0, 0, 1), GetFacing(), 0 });
}

FVector ADNIBeltRamp::LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const
{
	OutYaw = 0.0;
	const double X = DNIGrid::Cell - Left;             // -100 at the start, +100 at the exit
	const double Run = FMath::Clamp(X + DNIGrid::Cell, 0.0, 2.0 * DNIGrid::Cell);
	const double Rise = IsDown() ? DNIGrid::Level - Run * 0.5 : Run * 0.5;
	OutPitch = Left > 200.0 ? 0.0 : (IsDown() ? -RampPitch : RampPitch);
	return FVector(X, 0.0, DNIGrid::BeltSurface + Rise);
}

void ADNIBeltRamp::GetSupportPoints(TArray<TPair<FIntVector, double>>& Out) const
{
	const FIntVector Low = GetGrid();
	const FIntVector Front = DNIGrid::Offset(Low, GetFacing());
	const FIntVector High = IsDown() ? Low : Front;
	const FIntVector Under = IsDown() ? Front : Low;
	const double Base = Low.Z * DNIGrid::Level;
	Out.Emplace(High, Base + 78.0);
	if (Low.Z > 0)
	{
		Out.Emplace(Under, Base + 28.0);
	}
}

// ---------------------------------------------------------------- merger

ADNIBeltMerger::ADNIBeltMerger()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
	Cap = MakePart(TEXT("Cap"), nullptr, false);
}

void ADNIBeltMerger::BeginPlay()
{
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Belt_Merger")))
	{
		DNIArt::SetMesh(Frame, Art);
		Rubber->SetVisibility(false);
		Cap->SetVisibility(false);
		ShowTread(Frame);
	}
	else
	{
		DressBelt(Frame, Rubber, false, 0);
		// A little funnel frame over the middle so it reads as something other than a belt.
		DNIFactoryArt::DressAny(Cap, {}, FVector(30.0, 96.0, 6.0), FVector(-20.0, 0.0, 62.0));
	}
	Super::BeginPlay();
}

void ADNIBeltMerger::Want(int8 From)
{
	WantedNow |= From == 0 ? 1 : From < 0 ? 2 : 4;
}

bool ADNIBeltMerger::Admits(int8 From) const
{
	const uint8 Bit = Favoured == 0 ? 1 : Favoured < 0 ? 2 : 4;
	return From == Favoured || !(WantedBefore & Bit);
}

void ADNIBeltMerger::OnEntered(int8 From)
{
	// Back, left, right, back...
	Favoured = From == 0 ? -1 : From < 0 ? 1 : 0;
}

// ---------------------------------------------------------------- splitter

ADNIBeltSplitter::ADNIBeltSplitter()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
	Cap = MakePart(TEXT("Cap"), nullptr, false);
}

void ADNIBeltSplitter::BeginPlay()
{
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Belt_Splitter")))
	{
		DNIArt::SetMesh(Frame, Art);
		Rubber->SetVisibility(false);
		Cap->SetVisibility(false);
		ShowTread(Frame);
	}
	else
	{
		DressBelt(Frame, Rubber, false, 0);
		DNIFactoryArt::DressAny(Cap, {}, FVector(12.0, 12.0, 40.0), FVector(30.0, 0.0, 50.0), TEXT("Cylinder"));
	}
	Super::BeginPlay();
}

void ADNIBeltSplitter::GetInputs(TArray<FDNIBeltPort>& Out) const
{
	Out.Add({ GetGrid(), GetFacing(), 0 });
}

void ADNIBeltSplitter::GetOutputs(TArray<FDNIBeltPort>& Out) const
{
	const FIntVector Cell = GetGrid();
	const FIntPoint Right = DNIGrid::Step(GetRot() + 1);
	Out.Add({ Cell, FIntPoint(-Right.X, -Right.Y), 0 });
	Out.Add({ Cell, GetFacing(), 0 });
	Out.Add({ Cell, Right, 0 });
}

// ---------------------------------------------------------------- sorter

ADNIBeltSorter::ADNIBeltSorter()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
	Sample = MakePart(TEXT("Sample"), nullptr, false);
}

void ADNIBeltSorter::BeginPlay()
{
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Belt_Sorter")))
	{
		DNIArt::SetMesh(Frame, Art);
		Rubber->SetVisibility(false);
		ShowTread(Frame);
	}
	else
	{
		DressBelt(Frame, Rubber, false, 0);
	}
	ShowFilter();
	Super::BeginPlay();
}

void ADNIBeltSorter::GetInputs(TArray<FDNIBeltPort>& Out) const
{
	Out.Add({ GetGrid(), GetFacing(), 0 });
}

void ADNIBeltSorter::GetOutputs(TArray<FDNIBeltPort>& Out) const
{
	// Port 0 straight on (the chosen kind), port 1 to the right (everything else). FACTORYART: in -X, match +X, rest +Y.
	Out.Add({ GetGrid(), GetFacing(), 0 });
	Out.Add({ GetGrid(), DNIGrid::Step(GetRot() + 1), 0 });
}

void ADNIBeltSorter::SetFilter(FName Item)
{
	Filter = Item;
	ShowFilter();
}

void ADNIBeltSorter::ShowFilter()
{
	// The chosen kind sits on top of the filter box, so the line reads at a glance.
	bool bTomatoStyle = false;
	UStaticMesh* Mesh = Filter.IsNone() ? nullptr : DNIFactoryArt::BeltMesh(Filter, bTomatoStyle);
	DNIArt::SetMesh(Sample, Mesh);
	Sample->SetVisibility(Mesh != nullptr);
	Sample->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sample->SetRelativeTransform(FTransform(FQuat::Identity, FVector(0.0, 0.0, 96.0), FVector(DNIFactoryArt::FruitScale)));
}

FText ADNIBeltSorter::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	const FDNIItemDef* Def = DNIItems::Find(Filter);
	return Def ? FText::Format(LOCTEXT("SortHint", "Sorting {0} straight on (E: change)"), Def->Name)
		: LOCTEXT("SortNone", "Choose what goes straight on (E)");
}

void ADNIBeltSorter::Interact(APawn* Player, UPrimitiveComponent* Part)
{
	// Holding produce picks that kind; otherwise E steps through every kind of produce, then "nothing".
	const UDNIInventoryComponent* Bag = Player ? Player->FindComponentByClass<UDNIInventoryComponent>() : nullptr;
	const FDNIItemDef* Held = Bag && !Bag->GetHeld().IsEmpty() ? DNIItems::Find(Bag->GetHeld().Item) : nullptr;
	if (Held && Held->Kind == EDNIItemKind::Produce && Held->Id != Filter)
	{
		SetFilter(Held->Id);
	}
	else
	{
		TArray<FName> Kinds;
		for (const FDNIItemDef& Def : DNIItems::All())
		{
			if (Def.Kind == EDNIItemKind::Produce)
			{
				Kinds.Add(Def.Id);
			}
		}
		const int32 At = Kinds.IndexOfByKey(Filter);
		SetFilter(At == INDEX_NONE ? (Kinds.IsEmpty() ? NAME_None : Kinds[0]) : Kinds.IsValidIndex(At + 1) ? Kinds[At + 1] : NAME_None);
	}
	DNIFactoryArt::Play(this, TEXT("Build.Rotate"), GetActorLocation());
	if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(GetInteractHint(Player, Part));
	}
}

void ADNIBeltSorter::SaveContents(FArchive& Ar)
{
	Super::SaveContents(Ar);
	Ar << Filter;
	if (Ar.IsLoading())
	{
		ShowFilter();
	}
}

#undef LOCTEXT_NAMESPACE
