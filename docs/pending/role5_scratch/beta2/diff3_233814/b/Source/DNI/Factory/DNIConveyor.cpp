#include "Factory/DNIConveyor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Factory/DNIBuildSubsystem.h"
#include "Factory/DNIFactorySubsystem.h"
#include "Factory/DNISolarPanel.h"
#include "Player/DNIHUD.h"

#define LOCTEXT_NAMESPACE "DNIConveyor"

namespace
{
	constexpr double HalfCell = UDNIBuildSubsystem::Cell * 0.5;
	constexpr double RollerRadius = 8.0;
	constexpr double RollerHeight = ADNIConveyor::BeltHeight - RollerRadius;
}

ADNIConveyor::ADNIConveyor()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"));
	RollerIn = MakePart(TEXT("RollerIn"), nullptr, false);
	RollerOut = MakePart(TEXT("RollerOut"), nullptr, false);
	RollerIn->SetRelativeLocation(FVector(-42.0, 0.0, RollerHeight));
	RollerOut->SetRelativeLocation(FVector(42.0, 0.0, RollerHeight));
	Lamp = MakePart(TEXT("Lamp"), nullptr, false);
	Lamp->SetCastShadow(false);
}

void ADNIConveyor::BeginPlay()
{
	for (UStaticMeshComponent* Roller : { RollerIn.Get(), RollerOut.Get() })
	{
		if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Fac_Roller")))
		{
			Roller->SetStaticMesh(Art);
		}
	}
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Fac_BeltLamp")))
	{
		Lamp->SetStaticMesh(Art);
	}
	SetShape(0);
	// Every belt's scuffs start somewhere else, or the repeat shows.
	const FIntPoint Cell = GetCell();
	Tread = (FMath::Abs(Cell.X * 37 + Cell.Y * 61) % 100) / 100.0;
	ShowTread(0.0);
	Super::BeginPlay();
}

void ADNIConveyor::SetShape(int8 Corner)
{
	if (Shape == Corner)
	{
		return;
	}
	Shape = Corner;
	const bool bCorner = Corner != 0;
	for (UStaticMeshComponent* Part : { Frame.Get(), Rubber.Get() })
	{
		Part->SetRelativeTransform(FTransform::Identity);
	}
	DNIFactoryArt::Dress(Frame, bCorner ? TEXT("SM_Fac_BeltCornerFrame") : TEXT("SM_Fac_BeltFrame"), FVector(98.0, 72.0, 24.0), FVector(0.0, 0.0, 16.0));
	DNIFactoryArt::Dress(Rubber, bCorner ? TEXT("SM_Fac_BeltCornerRubber") : TEXT("SM_Fac_BeltRubber"), FVector(100.0, 60.0, 6.0), FVector(0.0, 0.0, 31.0));
	if (bCorner && Corner > 0)
	{
		// The corner mesh is fed from the left; the other hand is its mirror image.
		for (UStaticMeshComponent* Part : { Frame.Get(), Rubber.Get() })
		{
			const FVector Scale = Part->GetRelativeScale3D();
			Part->SetRelativeScale3D(FVector(Scale.X, -Scale.Y, Scale.Z));
		}
	}
	// On a corner the first roller sits under the side the belt comes in from.
	const double Side = Corner;
	RollerIn->SetRelativeLocation(bCorner ? FVector(0.0, Side * 42.0, RollerHeight) : FVector(-42.0, 0.0, RollerHeight));
	RollerIn->SetRelativeRotation(FRotator(0.0, bCorner ? -90.0 * Side : 0.0, 0.0));
}

FIntPoint ADNIConveyor::GetCell() const
{
	return UDNIBuildSubsystem::CellOf(GetActorLocation());
}

FIntPoint ADNIConveyor::GetDirection() const
{
	const FVector Forward = GetActorForwardVector();
	return FIntPoint(FMath::RoundToInt32(Forward.X), FMath::RoundToInt32(Forward.Y));
}

double ADNIConveyor::LengthFor(int8 From)
{
	return From == 0 ? UDNIBuildSubsystem::Cell : HalfCell * UE_DOUBLE_HALF_PI;
}

int8 ADNIConveyor::SideOf(const FIntPoint& FromCell) const
{
	const FIntPoint Way = FromCell - GetCell();
	const FIntPoint Forward = GetDirection();
	const int32 Along = Way.X * Forward.X + Way.Y * Forward.Y;
	const int32 Across = Forward.X * Way.Y - Forward.Y * Way.X;     // +1 = on the right (Y is right of X)
	if (FMath::Abs(Way.X) + FMath::Abs(Way.Y) != 1 || Along > 0)
	{
		return 2;
	}
	return Along < 0 ? 0 : static_cast<int8>(Across);
}

double ADNIConveyor::RoomFor(int8 From) const
{
	// Ways on meet at the far edge, so distance left is the one measure they share.
	const double Start = LengthFor(From);
	double Room = Start;
	for (const FDNIBeltItem& Item : Items)
	{
		if (Item.Left < Start + UDNIFactorySubsystem::Spacing)
		{
			Room = FMath::Min(Room, Start - Item.Left);
		}
	}
	return Room;
}

void ADNIConveyor::Enter(FName Item, int8 From, double Left, uint16 Look, float Travelled)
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
}

FTransform ADNIConveyor::GetItemTransform(const FDNIBeltItem& Item) const
{
	const double Length = LengthFor(Item.From);
	FVector At;
	double Heading = 0.0;
	if (Item.From == 0)
	{
		At = FVector(HalfCell - Item.Left, 0.0, 0.0);
	}
	else
	{
		const double Angle = (1.0 - Item.Left / Length) * UE_DOUBLE_HALF_PI;
		const double Side = Item.From;
		At = FVector(HalfCell - HalfCell * FMath::Cos(Angle), Side * (HalfCell - HalfCell * FMath::Sin(Angle)), 0.0);
		Heading = -Side * (UE_DOUBLE_HALF_PI - Angle);
	}

	// Each tomato keeps its own lane, facing and gait, so a queue never looks stamped out.
	const double Lane = ((Item.Look & 15) / 15.0 - 0.5) * 11.0;
	const double Facing = ((Item.Look >> 4) & 63) / 63.0 * UE_DOUBLE_TWO_PI;
	const double Gait = ((Item.Look >> 10) & 31) / 31.0;
	const FVector Along(FMath::Cos(Heading), FMath::Sin(Heading), 0.0);
	const FVector Across(-Along.Y, Along.X, 0.0);

	const double Phase = Item.Travelled / (8.5 + 3.0 * Gait);
	const double Pitch = FMath::Sin(Phase) * (0.10 + 0.07 * Gait);
	const double Roll = FMath::Sin(Phase * 0.63 + Facing) * 0.08;
	// The belts curve down round their rollers, so everything dips a little on its way across the gap.
	const double Seam = FMath::Min(FMath::Abs(Item.Left), FMath::Abs(Length - Item.Left)) / 4.5;
	const double Bump = -2.0 * FMath::Exp(-Seam * Seam);

	const FQuat Tilt = FQuat(Across, Pitch) * FQuat(Along, Roll) * FQuat(FVector::UpVector, Facing);
	const FTransform Local = DNIFactoryArt::FruitAt(At + Across * Lane + FVector(0.0, 0.0, BeltHeight + Bump), Tilt);
	return Local * FTransform(GetActorQuat(), GetActorLocation());
}

double ADNIConveyor::TreadNow() const
{
	return FMath::Frac(Tread + ShownSpeed * GetWorld()->GetTimeSeconds());
}

void ADNIConveyor::ShowTread(double MetresPerSecond)
{
	const double Now = TreadNow();
	ShownSpeed = MetresPerSecond;
	Tread = FMath::Frac(Now - ShownSpeed * GetWorld()->GetTimeSeconds());
	Rubber->SetCustomPrimitiveDataFloat(0, static_cast<float>(Tread));
	Rubber->SetCustomPrimitiveDataFloat(1, static_cast<float>(ShownSpeed));
}

void ADNIConveyor::Animate(float DeltaTime, bool bNear)
{
	// 0 = no power, 0.5 = slow, 1 = full speed. The lamp material turns that into a colour.
	const float Share = TargetSpeed / UDNIFactorySubsystem::FullSpeed;
	const float Wanted = Share <= 0.f ? 0.f : Share < 0.98f ? 0.5f : 1.f;
	if (Wanted != LampShown)
	{
		LampShown = Wanted;
		Lamp->SetCustomPrimitiveDataFloat(0, Wanted);
	}
	// At a steady speed the material moves the tread by itself and the belt costs nothing here.
	if (Speed / 100.0 != ShownSpeed)
	{
		ShowTread(Speed / 100.0);
	}
	if (Speed <= 0.f || !bNear)
	{
		return;
	}
	RollerAngle = FMath::Fmod(RollerAngle + FMath::RadiansToDegrees(Speed * DeltaTime / static_cast<float>(RollerRadius)), 360.f);
	const FQuat Spin(FVector::RightVector, FMath::DegreesToRadians(RollerAngle));
	RollerOut->SetRelativeRotation(Spin);
	RollerIn->SetRelativeRotation(FQuat(FVector::UpVector, Shape != 0 ? -Shape * UE_DOUBLE_HALF_PI : 0.0) * Spin);
}

FText ADNIConveyor::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	return Items.IsEmpty() ? FText::GetEmpty()
		: FText::Format(LOCTEXT("TakeOff", "Take {0} {0}|plural(one=tomato,other=tomatoes) off the belt"), Items.Num());
}

void ADNIConveyor::Interact(APawn* Player, UPrimitiveComponent* Part)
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
		DNIFactoryArt::Play(this, TEXT("S_Fac_PopOut"), GetActorLocation(), 0.6f);
	}
	else if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->Notify(LOCTEXT("BagFull", "No room in your bag"));
	}
}

void ADNIConveyor::GetContents(TArray<FDNIStack>& Out) const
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

void ADNIConveyor::ClearContents()
{
	Items.Reset();
}

void ADNIConveyor::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = Items.Num();
	float Scroll = static_cast<float>(TreadNow() * 100.0);
	Ar << Version << Num << Speed << Scroll;
	if (Ar.IsLoading())
	{
		Items.Reset();
	}
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FDNIBeltItem Item = Ar.IsLoading() ? FDNIBeltItem() : Items[i];
		Ar << Item.Item << Item.Left << Item.From << Item.Look << Item.Travelled;
		if (Ar.IsLoading() && DNIItems::Find(Item.Item))
		{
			Items.Add(Item);
		}
	}
	if (Ar.IsLoading())
	{
		ShownSpeed = 0.0;
		Tread = FMath::IsFinite(Scroll) ? FMath::Frac(Scroll / 100.0) : 0.0;
		ShowTread(0.0);
		if (UDNIFactorySubsystem* Factory = GetWorld()->GetSubsystem<UDNIFactorySubsystem>())
		{
			Factory->MarkDirty();
		}
	}
}

#undef LOCTEXT_NAMESPACE
