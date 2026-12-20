#include "Story/DNINoticeBoard.h"
#include "Player/DNIArt.h"

#include "Components/StaticMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Core/DNITypes.h"
#include "Player/DNIHUD.h"
#include "Story/DNIFarmer.h"
#include "Story/DNIStorySubsystem.h"

#define LOCTEXT_NAMESPACE "DNIBoard"

namespace
{
	TAutoConsoleVariable<int32> CVarShowBoard(TEXT("dni.Board.Show"), 0, TEXT("1: the notice board stands in the world (parked for Beta 3). Read at BeginPlay."));
	constexpr int32 MaxSlips = 4;
	FRotator SlipTilt(int32 Index, float Lift) { return FRotator(Lift, 0.f, Index % 2 ? -5.f : 4.f); }
}

ADNINoticeBoard::ADNINoticeBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f / 15.f;
	const auto Make = [this](FName Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		if (Parent)
		{
			Part->SetupAttachment(Parent);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		else
		{
			RootComponent = Part;
			Part->SetCollisionProfileName(TEXT("BlockAll"));
		}
		return Part;
	};
	Board = Make(TEXT("Board"), nullptr);
	Listing = Make(TEXT("Listing"), Board);
	OrderSheet = Make(TEXT("OrderSheet"), Board);
	for (int32 i = 0; i < 2; ++i)
	{
		MoreSheets.Add(Make(FName(TEXT("OrderSheet"), i + 2), Board));
		MoreSheets[i]->SetMobility(EComponentMobility::Movable);
	}
	for (int32 i = 0; i < MaxSlips; ++i)
	{
		Slips.Add(Make(FName(TEXT("Slip"), i + 1), Board));
	}
	// Papers move and change during play.
	for (UStaticMeshComponent* Part : { Board.Get(), Listing.Get(), OrderSheet.Get() })
	{
		Part->SetMobility(EComponentMobility::Movable);
	}
	for (UStaticMeshComponent* Slip : Slips)
	{
		Slip->SetMobility(EComponentMobility::Movable);
	}
}

void ADNINoticeBoard::BeginPlay()
{
	Super::BeginPlay();
	// Beta 3 (FLOW): parked. The user: "facing the wrong way, overexposed, I don't even know what it's meant to do". Orders are on the HUD and
	// in Village Trade, letters in the journal (J), so the board told the player nothing they needed. Hidden and out of the way until it does.
	if (CVarShowBoard.GetValueOnGameThread() == 0)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		SetActorTickEnabled(false);
		return;
	}
	DNIArt::SetMesh(Board, DNIPuppet::Mesh(TEXT("NoticeBoard")));
	DNIArt::SetMesh(Listing, DNIPuppet::Mesh(TEXT("Paper_Listing")));
	Listing->SetRelativeLocation(FVector(5.f, -30.f, 142.f));
	OrderSheet->SetRelativeLocation(FVector(5.f, 22.f, 146.f));
	OrderSheet->SetRelativeRotation(FRotator(0.f, 0.f, 2.5f));
	for (int32 i = 0; i < Slips.Num(); ++i)
	{
		DNIArt::SetMesh(Slips[i], DNIPuppet::Mesh(TEXT("Paper_Slip")));
		Slips[i]->SetRelativeLocation(FVector(5.5f, 6.f + 15.f * i, 102.f - 3.f * (i % 2)));
		Slips[i]->SetRelativeRotation(SlipTilt(i, 0.f));
	}
	if (UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this))
	{
		Story->OnChanged.AddUObject(this, &ADNINoticeBoard::Refresh);
	}
	Refresh();
}

void ADNINoticeBoard::Refresh()
{
	const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this);
	TArray<const FDNIStoryOrder*> Open;
	if (Story)
	{
		Story->GetOpenOrders(Open);
	}
	// Up to three open orders are pinned side by side.
	const FVector Spots[3] = { FVector(5.f, 22.f, 146.f), FVector(5.5f, 46.f, 132.f), FVector(5.5f, 0.f, 124.f) };
	TArray<UStaticMeshComponent*> Sheets = { OrderSheet.Get() };
	Sheets.Append(MoreSheets);
	for (int32 i = 0; i < Sheets.Num(); ++i)
	{
		const FDNIStoryOrder* Order = Open.IsValidIndex(i) ? Open[i] : nullptr;
		Sheets[i]->SetVisibility(Order != nullptr);
		Sheets[i]->SetRelativeLocation(Spots[i]);
		Sheets[i]->SetRelativeRotation(FRotator(0.f, 0.f, 2.5f - 3.f * i));
		if (Order)
		{
			DNIPuppet::SwapMesh(Sheets[i], TEXT("Paper_Order_") + Order->Id.ToString());
			// An order added to story.json since the papers were painted still gets a sheet.
			if (!Sheets[i]->GetStaticMesh())
			{
				DNIPuppet::SwapMesh(Sheets[i], TEXT("Paper_Order"));
			}
		}
	}
	const int32 Unread = Story ? Story->NumUnread() : 0;
	for (int32 i = 0; i < Slips.Num(); ++i)
	{
		Slips[i]->SetVisibility(i < Unread);
	}
}

void ADNINoticeBoard::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Flutter += DeltaTime;
	for (int32 i = 0; i < Slips.Num(); ++i)
	{
		// A draught from the lift shaft lifts the loose ones.
		Slips[i]->SetRelativeRotation(SlipTilt(i, FMath::Max(0.f, FMath::Sin(Flutter * 2.3f + i * 1.9f)) * 5.f));
	}
}

FText ADNINoticeBoard::GetInteractHint(const APawn*, const UPrimitiveComponent*) const
{
	const UDNIStorySubsystem* Story = UDNIStorySubsystem::Get(this);
	const int32 Unread = Story ? Story->NumUnread() : 0;
	return Unread > 0 ? FText::Format(LOCTEXT("ReadNew", "Read the board ({0} new)"), Unread) : LOCTEXT("Read", "Read the board");
}

void ADNINoticeBoard::Interact(APawn*, UPrimitiveComponent*)
{
	if (ADNIHUD* HUD = ADNIHUD::Get(this))
	{
		HUD->OpenBoard();
	}
}

#undef LOCTEXT_NAMESPACE
