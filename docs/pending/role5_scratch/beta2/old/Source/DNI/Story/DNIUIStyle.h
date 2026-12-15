// The look of every screen: enamel signs, stencils, steel and paper. One place for colours, fonts and brushes.
#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Misc/Attribute.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"

namespace DNIUI
{
	// Linear.
	inline const FLinearColor Cream(0.807f, 0.723f, 0.527f);
	inline const FLinearColor Ink(0.013f, 0.011f, 0.009f);
	inline const FLinearColor SteelDark(0.010f, 0.013f, 0.015f);
	inline const FLinearColor SteelMid(0.028f, 0.036f, 0.040f);
	inline const FLinearColor Green(0.016f, 0.055f, 0.046f);
	inline const FLinearColor Red(0.445f, 0.042f, 0.023f);
	inline const FLinearColor Amber(0.807f, 0.342f, 0.042f);
	inline const FLinearColor PaperTint(0.871f, 0.776f, 0.578f);

	inline FLinearColor Fade(const FLinearColor& Colour, float Alpha) { return FLinearColor(Colour.R, Colour.G, Colour.B, Alpha); }

	FSlateFontInfo Body(float Size);
	FSlateFontInfo Bold(float Size);
	FSlateFontInfo Stencil(float Size);
	/** typed, neat, scrawl or print, as named in story.json. */
	FSlateFontInfo Hand(FName Which, float Size);

	// Nine-slice plates. All are light grey to white, to be tinted by whoever uses them.
	const FSlateBrush* White();
	const FSlateBrush* Plate();     // painted steel: worn edge, rivets
	const FSlateBrush* Sign();      // enamel: rounded, chipped rim
	const FSlateBrush* Paper();     // torn and creased
	const FSlateBrush* Slot();      // pressed tin tray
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
	TSharedRef<SWidget> Label(const FText& Text, const FLinearColor& Back, const FLinearColor& Front, float Size = 18.f);
	/** Tag lets the playtest find one button among many that say the same. */
	TSharedRef<SWidget> TextButton(const FText& Text, FSimpleDelegate OnPressed, const TAttribute<bool>& Enabled = true, float Size = 18.f, FName Tag = NAME_None);

	FText Money(int32 Amount);
	FText ItemName(FName Item);
	/** "After your first sale" and so on. */
	FText UnlockHint(FName Milestone);
}
