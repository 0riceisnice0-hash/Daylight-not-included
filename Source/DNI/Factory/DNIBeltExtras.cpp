#include "Factory/DNIBeltExtras.h"
#include "Player/DNIArt.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Factory/DNIGrid.h"

#define LOCTEXT_NAMESPACE "DNIBeltExtras"

// ---------------------------------------------------------------- counter

ADNIBeltCounter::ADNIBeltCounter()
{
	SignPost = MakePart(TEXT("SignPost"));
	SignBoard = MakePart(TEXT("SignBoard"));
	const auto MakeText = [this](const TCHAR* Name, double Yaw, double X)
	{
		UTextRenderComponent* Text = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(LandingPivot);
		Text->SetRelativeLocation(FVector(X, 46.0, 104.0));
		Text->SetRelativeRotation(FRotator(0.0, Yaw, 0.0));
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(11.f);
		Text->SetTextRenderColor(FColor(255, 232, 190));
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Text;
	};
	FrontText = MakeText(TEXT("FrontText"), 180.0, -5.8);
	BackText = MakeText(TEXT("BackText"), 0.0, 5.8);
}

void ADNIBeltCounter::BeginPlay()
{
	Super::BeginPlay();
	DressSign();
	ShowCount();
}

void ADNIBeltCounter::SetFed(uint8 Fed)
{
	Super::SetFed(1);
	DressSign();
}

void ADNIBeltCounter::DressSign()
{
	// FACTORYART's piece is the whole thing: belt, post and board (cream faces both ways, "display" socket at 0, 46, 104).
	if (UStaticMesh* Art = DNIFactoryArt::Mesh(TEXT("SM_Belt_Counter")))
	{
		DNIArt::SetMesh(Frame, Art);
		Rubber->SetVisibility(false);
		SignPost->SetVisibility(false);
		SignBoard->SetVisibility(false);
		ShowTread(Frame);
		return;
	}
	if (SignBoard->GetStaticMesh())
	{
		return;
	}
	// A post at the belt's right edge and a small board on it, facing along the belt both ways. Warm wood.
	DNIFactoryArt::DressAny(SignBoard, {}, FVector(6.0, 44.0, 26.0), FVector(0.0, 46.0, 104.0));
	{
		DNIFactoryArt::DressAny(SignPost, {}, FVector(6.0, 6.0, 92.0), FVector(0.0, 46.0, 46.0));
		const FLinearColor Wood(0.42f, 0.24f, 0.1f);
		for (UStaticMeshComponent* Part : { SignPost.Get(), SignBoard.Get() })
		{
			if (UMaterialInstanceDynamic* Paint = Part->CreateDynamicMaterialInstance(0))
			{
				Paint->SetVectorParameterValue(TEXT("Color"), Wood);
				Paint->SetVectorParameterValue(TEXT("Colour"), Wood);
			}
		}
	}
}

void ADNIBeltCounter::OnEntered(int8 From)
{
	Super::OnEntered(From);
	++Counts[Bucket];
	++Total;
}

void ADNIBeltCounter::Travel(double Move, float DeltaTime)
{
	Clock += DeltaTime;
	BucketClock += DeltaTime;
	if (BucketClock >= BucketSeconds)
	{
		BucketClock -= BucketSeconds;
		Bucket = (Bucket + 1) % NumBuckets;
		Counts[Bucket] = 0;
	}
	ShowCount();
}

int32 ADNIBeltCounter::GetPerMinute() const
{
	int32 Sum = 0;
	for (const int32 Count : Counts)
	{
		Sum += Count;
	}
	const float Window = FMath::Clamp(Clock, 1.f, NumBuckets * BucketSeconds);
	return FMath::RoundToInt32(Sum * 60.f / Window);
}

void ADNIBeltCounter::ShowCount()
{
	const int32 Now = GetPerMinute();
	if (Now == Shown || !FrontText)
	{
		return;
	}
	Shown = Now;
	const FText Words = FText::Format(LOCTEXT("PerMinute", "{0} / min"), Now);
	FrontText->SetText(Words);
	BackText->SetText(Words);
}

// ---------------------------------------------------------------- tunnel

namespace
{
	/** True when FACTORYART's whole piece (belt and hood) is in: then it goes on Frame and the rest hides. */
	bool DressTunnel(UStaticMeshComponent* Frame, UStaticMeshComponent* Rubber, UStaticMeshComponent* Hood, const TCHAR* Art, double HoodX)
	{
		if (UStaticMesh* Whole = DNIFactoryArt::Mesh(Art))
		{
			DNIArt::SetMesh(Frame, Whole);
			Rubber->SetVisibility(false);
			Hood->SetVisibility(false);
			Hood->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			return true;
		}
		// A low dark hood over half the cell, the belt running into (or out of) its mouth.
		DNIFactoryArt::DressAny(Hood, {}, FVector(50.0, 100.0, 64.0), FVector(HoodX, 0.0, 32.0));
		const FLinearColor Stone(0.2f, 0.17f, 0.14f);
		if (UMaterialInstanceDynamic* Paint = Hood->CreateDynamicMaterialInstance(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Stone);
			Paint->SetVectorParameterValue(TEXT("Colour"), Stone);
		}
		return false;
	}
}

ADNIBeltTunnelIn::ADNIBeltTunnelIn()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
	Hood = MakePart(TEXT("Hood"));
}

void ADNIBeltTunnelIn::BeginPlay()
{
	DressBelt(Frame, Rubber, false, 0);
	if (DressTunnel(Frame, Rubber, Hood, TEXT("SM_Belt_TunnelIn"), 25.0))
	{
		ShowTread(Frame);
	}
	Super::BeginPlay();
}

void ADNIBeltTunnelIn::GetInputs(TArray<FDNIBeltPort>& Out) const
{
	Out.Add({ GetGrid(), GetFacing(), 0 });
}

FVector ADNIBeltTunnelIn::LocalPoint(int8 From, double Left, double& OutYaw, double& OutPitch) const
{
	OutPitch = 0.0;
	OutYaw = 0.0;
	return FVector(-Left, 0.0, DNIGrid::BeltSurface);
}

ADNIBeltTunnelOut* ADNIBeltTunnelIn::FindExit() const
{
	const UDNIGridSubsystem* Grid = UDNIGridSubsystem::Get(this);
	if (!Grid || IsGhost())
	{
		return nullptr;
	}
	const FIntPoint Step = GetFacing();
	for (int32 Ahead = 1; Ahead <= MaxGap + 1; ++Ahead)
	{
		const AActor* There = Grid->GetAt(DNIGrid::Offset(GetGrid(), FIntPoint(Step.X * Ahead, Step.Y * Ahead)));
		if (const ADNIBeltTunnelIn* Other = Cast<ADNIBeltTunnelIn>(There); Other && Other->GetRot() == GetRot())
		{
			return nullptr;
		}
		if (ADNIBeltTunnelOut* Exit = const_cast<ADNIBeltTunnelOut*>(Cast<ADNIBeltTunnelOut>(There)); Exit && Exit->GetRot() == GetRot() && !Exit->IsGhost())
		{
			return Exit;
		}
	}
	return nullptr;
}

bool ADNIBeltTunnelIn::Consume(FName Item, const FVector& At)
{
	ADNIBeltTunnelOut* Exit = FindExit();
	if (!Exit)
	{
		return false;
	}
	const double Distance = FVector::Dist2D(GetActorLocation(), Exit->GetActorLocation());
	return Exit->Accept(Item, Distance);
}

FText ADNIBeltTunnelIn::GetInteractHint(const APawn* Player, const UPrimitiveComponent* Part) const
{
	if (!FindExit())
	{
		return LOCTEXT("NoExit", "Needs a tunnel exit facing the same way, up to 4 cells ahead");
	}
	return Super::GetInteractHint(Player, Part);
}

ADNIBeltTunnelOut::ADNIBeltTunnelOut()
{
	Frame = MakePart(TEXT("Frame"));
	Rubber = MakePart(TEXT("Rubber"), nullptr, false);
	Hood = MakePart(TEXT("Hood"));
}

void ADNIBeltTunnelOut::BeginPlay()
{
	DressBelt(Frame, Rubber, false, 0);
	if (DressTunnel(Frame, Rubber, Hood, TEXT("SM_Belt_TunnelOut"), -25.0))
	{
		ShowTread(Frame);
	}
	Super::BeginPlay();
}

bool ADNIBeltTunnelOut::Accept(FName Item, double Distance)
{
	const int32 Room = FMath::Max(1, FMath::FloorToInt32(Distance / Spacing));
	if (Under.Num() >= Room || (!Under.IsEmpty() && Under.Last().Left > Distance - Spacing))
	{
		return false;
	}
	Under.Add({ Item, Distance });
	return true;
}

FName ADNIBeltTunnelOut::PeekSource() const
{
	return !Under.IsEmpty() && Under[0].Left <= 0.0 ? Under[0].Item : NAME_None;
}

void ADNIBeltTunnelOut::PopSource()
{
	if (!Under.IsEmpty())
	{
		Under.RemoveAt(0);
	}
}

void ADNIBeltTunnelOut::Travel(double Move, float DeltaTime)
{
	for (int32 i = 0; i < Under.Num(); ++i)
	{
		const double Floor = i > 0 ? Under[i - 1].Left + Spacing : 0.0;
		Under[i].Left = FMath::Max(Under[i].Left - Move, FMath::Min(Under[i].Left, Floor));
	}
}

void ADNIBeltTunnelOut::SaveContents(FArchive& Ar)
{
	Super::SaveContents(Ar);
	int32 Count = Under.Num();
	Ar << Count;
	if (Ar.IsLoading())
	{
		Under.SetNum(FMath::Clamp(Count, 0, 64));
	}
	for (FUnder& Each : Under)
	{
		Ar << Each.Item;
		Ar << Each.Left;
	}
}

void ADNIBeltTunnelOut::GetContents(TArray<FDNIStack>& Out) const
{
	Super::GetContents(Out);
	for (const FUnder& Each : Under)
	{
		FDNIStack Stack;
		Stack.Item = Each.Item;
		Stack.Count = 1;
		Out.Add(Stack);
	}
}

void ADNIBeltTunnelOut::ClearContents()
{
	Super::ClearContents();
	Under.Reset();
}

#undef LOCTEXT_NAMESPACE
