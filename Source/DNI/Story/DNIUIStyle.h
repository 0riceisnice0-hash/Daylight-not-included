// The look of every screen: warm, cozy. Honey and cream on dark brown, soft rounded plates, big type. One place for colours, fonts and brushes.
#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Misc/Attribute.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"

namespace DNIUI
{
	// Linear. Names kept from Beta 1 so older code recolours itself: "Steel" is now warm brown wood.
	inline const FLinearColor Cream(0.860f, 0.760f, 0.560f);
	inline const FLinearColor Ink(0.026f, 0.015f, 0.009f);
	inline const FLinearColor SteelDark(0.030f, 0.018f, 0.011f);
	inline const FLinearColor SteelMid(0.070f, 0.042f, 0.024f);
	inline const FLinearColor Green(0.050f, 0.110f, 0.030f);
	inline const FLinearColor Red(0.480f, 0.075f, 0.035f);
	inline const FLinearColor Amber(0.900f, 0.440f, 0.060f);
	inline const FLinearColor PaperTint(0.900f, 0.790f, 0.590f);
	inline const FLinearColor Moss(0.130f, 0.300f, 0.070f);
	inline const FLinearColor Sky(0.150f, 0.380f, 0.520f);
	inline FLinearColor Fade(const FLinearColor& Colour, float Alpha) { return FLinearColor(Colour.R, Colour.G, Colour.B, Alpha); }

	FSlateFontInfo Body(float Size);
	FSlateFontInfo Bold(float Size);
	FSlateFontInfo Stencil(float Size);
	/** typed, neat, scrawl or print, as named in story.json. */
	FSlateFontInfo Hand(FName Which, float Size);

	// Nine-slice plates. All are light grey to white, to be tinted by whoever uses them.
	const FSlateBrush* White();
	const FSlateBrush* Plate();     // soft rounded wood plate
	const FSlateBrush* Sign();      // rounded sign
	const FSlateBrush* Paper();     // torn and creased
	const FSlateBrush* Slot();      // rounded tray
	const FSlateBrush* Round();     // soft pill
	const FSlateBrush* Ring();      // outline only

	/** Null before the icons are imported. */
	const FSlateBrush* Icon(FName Item);

	const FButtonStyle& SignButton();    // cream enamel, ink text
	const FButtonStyle& SteelButton();   // dark steel, cream text
	const FButtonStyle& BareButton();

	TSharedRef<SWidget> KeyCap(const TAttribute<FText>& Key, float Size = 15.f);
	/** Falls back to the item's initial if its picture is missing. */
	TSharedRef<SWidget> ItemIcon(const TAttribute<FName>& Item, float Size);
	/** A stencilled word on a small sign. */
	/** A rounded card with a warm outline: the base of every panel. Tint it with a colour. */
	TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, const FLinearColor& Tint, const FMargin& Padding);
	/** A stencilled word on a small sign. */
	TSharedRef<SWidget> Label(const FText& Text, const FLinearColor& Back, const FLinearColor& Front, float Size = 18.f);
	/** Tag lets the playtest find one button among many that say the same. */
	TSharedRef<SWidget> TextButton(const FText& Text, FSimpleDelegate OnPressed, const TAttribute<bool>& Enabled = true, float Size = 18.f, FName Tag = NAME_None);

	/** UI.Click, UI.Hover, UI.Buy, UI.Error ... through AUDIO. Safe with no world. */
	void PlayUI(FName Sound);

	FText Money(int32 Amount);
	FText ItemName(FName Item);
	/** "After your first sale" and so on. */
	FText UnlockHint(FName Milestone);
}
