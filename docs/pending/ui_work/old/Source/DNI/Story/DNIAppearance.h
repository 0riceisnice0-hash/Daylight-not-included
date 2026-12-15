// How the farmer looks. Indices into the lists in DNIAppearance.cpp; saved, so only ever append to those lists.
#pragma once

#include "CoreMinimal.h"

/** One thing the customisation screen can change. */
enum class EDNILook : uint8 { Build, Skin, Face, Hair, HairColour, Whiskers, Hat, Shirt, Overalls, Boots, Count };

struct FDNIAppearance
{
	int32 Choice[static_cast<int32>(EDNILook::Count)] = { 0, 2, 0, 2, 1, 0, 2, 0, 0, 0 };

	int32 Get(EDNILook Look) const { return Choice[static_cast<int32>(Look)]; }
	void Set(EDNILook Look, int32 Value);
	void Randomise();
	void SaveState(FArchive& Ar);

	bool operator==(const FDNIAppearance& Other) const { return FMemory::Memcmp(Choice, Other.Choice, sizeof(Choice)) == 0; }
};

struct FDNILookOption
{
	FText Name;
	/** Linear. For options that are a shape rather than a colour, the shape's mesh suffix is in Mesh. */
	FLinearColor Colour = FLinearColor::White;
	FName Mesh;
	/** Second colour of two-coloured options: shirt stripes, boot soles. */
	FLinearColor Accent = FLinearColor::White;
};

namespace DNILooks
{
	FText Title(EDNILook Look);
	TConstArrayView<FDNILookOption> Options(EDNILook Look);
	const FDNILookOption& Chosen(const FDNIAppearance& Appearance, EDNILook Look);
}
