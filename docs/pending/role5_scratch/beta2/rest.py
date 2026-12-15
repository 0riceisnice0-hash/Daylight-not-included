import sys
R=sys.argv[1]
def ed(p,*subs):
    f=f"{R}/{p}"; raw=open(f,encoding="utf-8",newline="").read(); crlf="\r\n" in raw; t=raw.replace("\r\n","\n")
    for a,b in subs:
        assert t.count(a)==1,(p,t.count(a),a[:70]); t=t.replace(a,b)
    open(f,"w",encoding="utf-8",newline="").write(t.replace("\n","\r\n") if crlf else t)
S="Source/DNI/"
ed(S+"Story/SDNIHudLayer.h",("	class UDNIFarmState* Farm() const;\n","	class UDNIFarmState* Farm() const;\n	/** What the build menu put in the player's hands, or None. */\n	FName Building() const;\n"))
ed(S+"Story/SDNIHudLayer.cpp",
 ('#include "Engine/World.h"\n','#include "Engine/World.h"\n#include "Factory/DNIPlacementComponent.h"\n'),
 ("UDNIStorySubsystem* SDNIHudLayer::Story() const {",'''FName SDNIHudLayer::Building() const
{
	const APlayerController* PC = HUD.IsValid() ? HUD->GetOwningPlayerController() : nullptr;
	const UDNIPlacementComponent* Placement = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UDNIPlacementComponent>() : nullptr;
	return Placement ? Placement->GetChosen() : FName();
}

UDNIStorySubsystem* SDNIHudLayer::Story() const {'''),
 ("return !Held().IsEmpty() && (SelectTime < 2.5f || State().Gauge >= 0.f || HasNote()) ?","return !Building().IsNone() || (!Held().IsEmpty() && (SelectTime < 2.5f || State().Gauge >= 0.f || HasNote())) ?"),
 (".Text_Lambda([Held] { return ItemName(Held().Item); })\n			]",'''.Text_Lambda([this, Held] { return ItemName(Building().IsNone() ? Held().Item : Building()); })
			]
			// Where the next one comes from: the bag first, then the purse.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Bold(16.f)).ColorAndOpacity(Amber)
				.Visibility_Lambda([this] { return Building().IsNone() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				.Text_Lambda([this]
				{
					const FName Item = Building();
					const int32 InBag = Bag() ? Bag()->CountOf(Item) : 0;
					const FDNIItemDef* Def = DNIItems::Find(Item);
					return InBag > 0 ? FText::Format(LOCTEXT("BuildBag", "{0} in bag"), InBag)
						: Def ? FText::Format(LOCTEXT("BuildPrice", "{0} coins each"), Money(Def->Price)) : FText::GetEmpty();
				})
			]'''),
 ("const auto Chosen = [this, Index] { return Bag() && Bag()->GetSelected() == Index; };","const auto Chosen = [this, Index] { return Bag() && Bag()->GetSelected() == Index && Building().IsNone(); };"))
ed(S+"Settings/DNIGameUserSettings.h",
 ("	EDNIQuality GetQuality() const;\n",'''	/** How hard the sun dazzles, 0 to 100. Handed to dni.SunGlare. */
	float GetSunGlare() const { return FMath::Clamp(SunGlare, 0.f, 100.f); }
	void SetSunGlare(float NewValue);
	/** Does nothing while the console variable does not exist. */
	void ApplySunGlare() const;

	EDNIQuality GetQuality() const;
'''),
 ("	float MouseSensitivity = 1.f;\n","	float MouseSensitivity = 1.f;\n\n	UPROPERTY(config)\n	float SunGlare = 70.f;\n"))
ed(S+"Settings/DNIGameUserSettings.cpp",
 ("EDNIQuality UDNIGameUserSettings::GetQuality() const\n",'''void UDNIGameUserSettings::SetSunGlare(float NewValue)
{
	SunGlare = FMath::Clamp(NewValue, 0.f, 100.f);
	ApplySunGlare();
}

void UDNIGameUserSettings::ApplySunGlare() const
{
	if (IConsoleVariable* Glare = IConsoleManager::Get().FindConsoleVariable(TEXT("dni.SunGlare")))
	{
		Glare->Set(GetSunGlare(), ECVF_SetByGameSetting);
	}
}

EDNIQuality UDNIGameUserSettings::GetQuality() const
'''),
 ("	Super::ApplyNonResolutionSettings();\n	ApplyAntiAliasingMethod();\n","	Super::ApplyNonResolutionSettings();\n	ApplyAntiAliasingMethod();\n	ApplySunGlare();\n"),
 ("	MouseSensitivity = 1.f;\n	bHard","	MouseSensitivity = 1.f;\n	SunGlare = 70.f;\n	bHard"))
ed(S+"Player/DNIHUD.cpp",("	Layer = SNew(SDNIHudLayer).HUD(this);\n",'''	// The settings load before every module has registered its console variables.
	if (const UDNIGameUserSettings* Settings = UDNIGameUserSettings::Get())
	{
		Settings->ApplySunGlare();
	}
	Layer = SNew(SDNIHudLayer).HUD(this);
'''))
ed(S+"Settings/SDNISettingsMenu.h",("		TFunction<bool()> Enabled;\n",'''		TFunction<bool()> Enabled;
		/** Set on rows that are a slider, 0..1. */
		TFunction<float()> Fraction;
		TFunction<void(float)> SetFraction;
'''))
ed(S+"Settings/SDNISettingsMenu.cpp",
 ('#include "Widgets/Input/SButton.h"\n','#include "Widgets/Input/SButton.h"\n#include "Widgets/Input/SSlider.h"\n'),
 ('	Rows.Add({ bFromMainMenu ?','''	Rows.Add({ LOCTEXT("SunGlare", "Sun glare"),
		[this] { return FText::AsNumber(FMath::RoundToInt32(Settings->GetSunGlare())); },
		[this](int32 Direction)
		{
			// Snap to fives: dragging can stop anywhere.
			const float Fives = Settings->GetSunGlare() / 5.f;
			Settings->SetSunGlare(5.f * (Direction > 0 ? FMath::FloorToFloat(Fives + 0.01f) + 1.f : FMath::CeilToFloat(Fives - 0.01f) - 1.f));
			Settings->SaveSettings();
		}, nullptr, Always,
		[this] { return Settings->GetSunGlare() / 100.f; },
		[this](float Value) { Settings->SetSunGlare(FMath::RoundToFloat(Value * 100.f)); } });

	Rows.Add({ bFromMainMenu ?'''),
 ('''		Line->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(210.f)
			[
''','''		const bool bSlider = static_cast<bool>(Rows[Index].SetFraction);
		if (bSlider)
		{
			Line->AddSlot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150.f).Padding(FMargin(10.f, 0.f, 0.f, 0.f))
				[
					SNew(SSlider)
					.IsFocusable(false)
					.SliderBarColor(DNIUI::Fade(DNIUI::Cream, 0.35f))
					.SliderHandleColor(DNIUI::Amber)
					.Value_Lambda([this, Index] { return Settings.IsValid() ? Rows[Index].Fraction() : 0.f; })
					.OnValueChanged_Lambda([this, Index](float Value)
					{
						Selected = Index;
						if (Settings.IsValid())
						{
							Rows[Index].SetFraction(Value);
						}
					})
					// The file is written once, when the mouse lets go.
					.OnMouseCaptureEnd_Lambda([this]
					{
						if (Settings.IsValid())
						{
							Settings->SaveSettings();
						}
					})
				]
			];
		}
		Line->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(bSlider ? 60.f : 210.f)
			[
'''))
J="Content/Story/story.json"
ed(J,
 ('"needs": ["SolarPanel", "Conveyor", "Footbridge"]','"needs": ["SolarPanel", "Conveyor"]'),
 ("The Council has also agreed that the gap beyond your terrace may be bridged, as an 'extension'. Please use that word if anybody asks.","The Council does not object. It asks only whether you could hum something we know."),
 ('"id": "pim3", "needs": ["Footbridge"], "from": "pim", "when": "milestone:LedgeOpened"','"id": "pim3", "from": "pim", "when": "order:sunday"'),
 ('		{ "id": "ledge", "needs": ["Footbridge"], "text": "Buy the footbridge and see what\'s across", "done": "milestone:LedgeOpened" },\n',''),
 ('"done": "milestone:MountPlaced" },\n','"done": "milestone:MountPlaced" },\n		{ "id": "build", "text": "Press B to see what you can build", "done": "count:Opened.Build>=1" },\n'),
 ('"done": "count:Bought.Splitter>=1"','"done": "count:Placed.Splitter>=1"'))
f=f"{R}/{J}"; t=open(f,encoding="utf-8",newline="").read()
a=t.index('		{',t.rindex('}',0,t.index('"id": "ledge"'))); b=t.index('"id": "pim3"'); b=t.rindex('		{',0,b)
t=t[:a]+t[b:]; open(f,"w",encoding="utf-8",newline="").write(t)
import json; d=json.loads(t); ids=[n["id"] for n in d["notes"]]; print(ids,[g["id"] for g in d["goals"]]); assert "Footbridge" not in t and "ledge" not in t.lower()
