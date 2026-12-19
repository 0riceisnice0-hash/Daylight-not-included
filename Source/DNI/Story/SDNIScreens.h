// Full-screen panels: main menu, customisation, bag, letters, shop. Opened and closed only by ADNIHUD.
#pragma once

#include "CoreMinimal.h"
#include "Factory/DNIBuildSubsystem.h"
#include "InputCoreTypes.h"
#include "Story/DNIAppearance.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class ADNIHUD;
class ADNIProduceLift;
class SBox;
class SVerticalBox;
class UDNIFarmState;
class UDNIInventoryComponent;
class UDNIStorySubsystem;

/** Holds the keyboard while open. Closes on the release of Esc, Tab or E, so the key's repeat never reaches the game. */
class SDNIScreen : public SCompoundWidget
{
public:
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

protected:
	void Begin(TWeakObjectPtr<ADNIHUD> InHUD);
	/** True if the key was used. Called before the closing keys are looked at. */
	virtual bool HandleKey(const FKeyEvent& Event) { return false; }
	virtual bool IsClosingKey(const FKey& Key) const { return Key == EKeys::Escape || Key == EKeys::Tab || Key == EKeys::E; }
	virtual void Close();

	/** Steel panel with a stencilled sign for a title and a key hint at the foot. */
	TSharedRef<SWidget> Panel(const FText& Title, const FText& Footer, float Width, TSharedRef<SWidget> Content, TSharedPtr<SWidget> Corner = nullptr);

	UDNIInventoryComponent* Bag() const;
	UDNIFarmState* Farm() const;
	UDNIStorySubsystem* Story() const;
	APawn* Pawn() const;

	TWeakObjectPtr<ADNIHUD> HUD;

private:
	EActiveTimerReturnType KeepFocus(double, float);
	FKey ClosingKey;
};

/** A vertical list of big buttons driven by mouse or arrow keys alike. */
struct FDNIMenuEntry
{
	FText Text;
	FText Detail;
	TFunction<void()> Do;
	bool bDanger = false;
	/** Shown greyed out and does nothing: "Multiplayer (coming later)". */
	bool bDisabled = false;
};

class SDNIMainMenu : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIMainMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;
	virtual bool IsClosingKey(const FKey& Key) const override { return Key == EKeys::Escape; }
	/** Esc goes one page back; on the first page it does nothing. */
	virtual void Close() override;

private:
	enum class EPage : uint8 { Front, Farms, Overwrite, Confirm };
	void GoTo(EPage NewPage, int32 Slot = INDEX_NONE);
	void Rebuild();
	void AskThen(const FText& Question, const FText& Yes, EPage Back, TFunction<void()> Do);
	TSharedRef<SWidget> MakeEntry(int32 Index);

	EPage Page = EPage::Front;
	EPage ConfirmBack = EPage::Front;
	FText Heading;
	FText ConfirmText;
	FText ConfirmYes;
	TFunction<void()> ConfirmDo;
	TArray<FDNIMenuEntry> Entries;
	int32 Selected = 0;
	TSharedPtr<SVerticalBox> List;
};

class SDNICustomise : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNICustomise) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
		SLATE_ARGUMENT(FDNIAppearance, Look)
		SLATE_EVENT(FSimpleDelegate, OnDone)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

	const FDNIAppearance& GetLook() const { return Look; }

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;
	virtual bool IsClosingKey(const FKey& Key) const override { return Key == EKeys::Escape; }
	virtual void Close() override { OnBack.ExecuteIfBound(); }

private:
	TSharedRef<SWidget> MakeRow(EDNILook Which);
	void Choose(EDNILook Which, int32 Value);
	void Show(EDNILook Changed, bool bReact);

	FDNIAppearance Look;
	FSimpleDelegate OnDone;
	FSimpleDelegate OnBack;
	int32 Row = 0;
	bool bTurning = false;
};

class SDNIBag : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIBag) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;

private:
	void QuickMove(int32 Slot);
	int32 Shown = 0;
};

class SDNILetters : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNILetters) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
		/** None opens the first unread one, or the order. */
		SLATE_ARGUMENT(FName, Note)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;

private:
	void Select(int32 Index);
	TSharedRef<SWidget> MakeSheet(FName Id) const;

	/** Note ids; the current order stands first under the name "order". */
	TArray<FName> Papers;
	int32 Current = 0;
	TSharedPtr<SBox> Sheet;
};

class SDNIShop : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIShop) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIProduceLift>, Lift)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);
	virtual ~SDNIShop() override;

private:
	void Rebuild();
	void Buy(FName Item, int32 Count);
	void Sell(FName Item, int32 Count);
	void Say(const FText& Line, bool bWarn = false);
	TSharedRef<SWidget> MakeGoods(FName Item);
	TSharedRef<SWidget> MakeProduce(FName Item);
	TSharedRef<SWidget> MakeOrder();

	TWeakObjectPtr<ADNIProduceLift> Lift;
	TSharedPtr<SVerticalBox> Goods;
	TSharedPtr<SVerticalBox> Produce;
	FText Remark;
	bool bRemarkWarns = false;
	FDelegateHandle MilestoneHandle;
	TWeakObjectPtr<UDNIFarmState> Watched;
};

/** B: what can be built. Categories on the left, big tiles, and a "what it does" card with the price. */
class SDNIBuildMenu : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIBuildMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);
	virtual ~SDNIBuildMenu() override;

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;
	virtual bool IsClosingKey(const FKey& Key) const override { return Key == EKeys::Escape || Key == EKeys::B; }

private:
	void Refresh();
	void Rebuild();
	void Choose(int32 Index);
	void Move(int32 Across, int32 Down);
	void SetCategory(int32 Index);
	FDNIBuildOffer At(int32 Index) const;
	TSharedRef<SWidget> MakeTile(int32 Index);
	TSharedRef<SWidget> MakeTab(int32 Cat);
	TArray<int32> InCategory() const;

	TArray<FDNIBuildOffer> Offers;
	TArray<FName> Categories;
	int32 Category = 0;
	int32 Selected = 0;          // index into Offers
	TSharedPtr<SVerticalBox> Tabs;
	TSharedPtr<SVerticalBox> Grid;
	TWeakObjectPtr<UDNIFarmState> WatchedFarm;
	TWeakObjectPtr<UDNIInventoryComponent> WatchedBag;
	FDelegateHandle FarmHandle;
	FDelegateHandle BagHandle;
};

/** Esc in play: resume, controls, settings, save, main menu. */
class SDNIPause : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIPause) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;
	virtual bool IsClosingKey(const FKey& Key) const override { return Key == EKeys::Escape; }

private:
	TArray<FDNIMenuEntry> Entries;
	int32 Selected = 0;
};

/** Every key, from PLAYER's table. */
class SDNIControls : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIControls) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

protected:
	virtual bool IsClosingKey(const FKey& Key) const override { return Key == EKeys::Escape; }
	virtual void Close() override { OnBack.ExecuteIfBound(); }

private:
	FSimpleDelegate OnBack;
};

/** The Lift's second tab: permanent upgrades, one row each, next tier, price, and why not. */
class SDNIUpgrades : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIUpgrades) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);
	virtual ~SDNIUpgrades() override;

private:
	void Rebuild();
	void Say(const FText& Line, bool bWarn);

	TSharedPtr<SVerticalBox> List;
	FText Remark;
	bool bRemarkWarns = false;
	TWeakObjectPtr<UDNIFarmState> WatchedFarm;
	FDelegateHandle FarmHandle;
};

/** The journal: your farm in numbers, achievements, and the letters so far. */
class SDNIJournal : public SDNIScreen
{
public:
	SLATE_BEGIN_ARGS(SDNIJournal) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADNIHUD>, HUD)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);

protected:
	virtual bool HandleKey(const FKeyEvent& Event) override;
	virtual bool IsClosingKey(const FKey& Key) const override { return Key == EKeys::Escape || Key == EKeys::J; }

private:
	void SetTab(int32 NewTab);
	TSharedRef<SWidget> MakeStats() const;
	TSharedRef<SWidget> MakeAchievements() const;
	TSharedRef<SWidget> MakeLetters() const;

	int32 Tab = 0;
	TSharedPtr<SBox> Page;
};
