#include "Story/DNIAppearance.h"

#define LOCTEXT_NAMESPACE "DNILooks"

namespace
{
	// Names are mesh suffixes: SM_F_Hair_Crop and so on. Colours are sRGB hex, as picked by eye.
	FDNILookOption Colour(const FText& Name, const TCHAR* Hex, const TCHAR* Accent = TEXT("FFFFFF"))
	{
		return { Name, FLinearColor(FColor::FromHex(Hex)), NAME_None, FLinearColor(FColor::FromHex(Accent)) };
	}

	FDNILookOption Shape(const FText& Name, const TCHAR* Mesh)
	{
		return { Name, FLinearColor::White, FName(Mesh), FLinearColor::White };
	}

	const TArray<FDNILookOption>& List(EDNILook Look)
	{
		static const TArray<FDNILookOption> Build = {
			Shape(LOCTEXT("Sturdy", "Sturdy"), TEXT("Sturdy")),
			Shape(LOCTEXT("Wide", "Well fed"), TEXT("Wide")),
			Shape(LOCTEXT("Lean", "Lean"), TEXT("Lean")) };
		// Beta 3: 16% less saturated and 7% darker than before (the user: hot, "AI-looking" skin). Clay under warm cave light adds the warmth back.
		static const TArray<FDNILookOption> Skin = {
			Colour(LOCTEXT("Skin0", "Porcelain"), TEXT("E2C4B2")),
			Colour(LOCTEXT("Skin1", "Rosy"), TEXT("D9AD96")),
			Colour(LOCTEXT("Skin2", "Sand"), TEXT("C88D6B")),
			Colour(LOCTEXT("Skin3", "Honey"), TEXT("BB8A66")),
			Colour(LOCTEXT("Skin4", "Olive"), TEXT("A47D5A")),
			Colour(LOCTEXT("Skin5", "Chestnut"), TEXT("855C43")),
			Colour(LOCTEXT("Skin6", "Umber"), TEXT("64412F")),
			Colour(LOCTEXT("Skin7", "Ebony"), TEXT("422B20")) };
		static const TArray<FDNILookOption> Face = {
			Shape(LOCTEXT("FaceRound", "Round"), TEXT("Round")),
			Shape(LOCTEXT("FaceSquare", "Square"), TEXT("Square")),
			Shape(LOCTEXT("FaceLong", "Long"), TEXT("Long")) };
		static const TArray<FDNILookOption> Hair = {
			Shape(LOCTEXT("HairNone", "None"), TEXT("")),
			Shape(LOCTEXT("HairCrop", "Crop"), TEXT("Crop")),
			Shape(LOCTEXT("HairCurls", "Curls"), TEXT("Curls")),
			Shape(LOCTEXT("HairBun", "Bun"), TEXT("Bun")),
			Shape(LOCTEXT("HairPlaits", "Plaits"), TEXT("Plaits")) };
		static const TArray<FDNILookOption> HairColour = {
			Colour(LOCTEXT("Soot", "Soot"), TEXT("231F20")),
			Colour(LOCTEXT("Peat", "Peat"), TEXT("4A2F22")),
			Colour(LOCTEXT("Conker", "Conker"), TEXT("7A4423")),
			Colour(LOCTEXT("Rust", "Rust"), TEXT("B4521F")),
			Colour(LOCTEXT("Straw", "Straw"), TEXT("D3A24E")),
			Colour(LOCTEXT("Ash", "Ash"), TEXT("A9A59C")) };
		static const TArray<FDNILookOption> Whiskers = {
			Shape(LOCTEXT("WhiskersNone", "None"), TEXT("")),
			Shape(LOCTEXT("Moustache", "Moustache"), TEXT("Moustache")),
			Shape(LOCTEXT("Beard", "Beard"), TEXT("Beard")) };
		static const TArray<FDNILookOption> Hat = {
			Shape(LOCTEXT("HatNone", "None"), TEXT("")),
			Shape(LOCTEXT("HatHelmet", "Lamp helmet"), TEXT("Helmet")),
			Shape(LOCTEXT("HatBeanie", "Wool hat"), TEXT("Beanie")),
			Shape(LOCTEXT("HatCap", "Flat cap"), TEXT("Cap")) };
		static const TArray<FDNILookOption> Shirt = {
			Colour(LOCTEXT("ShirtMustard", "Mustard"), TEXT("A9823C"), TEXT("8A4F2C")),
			Colour(LOCTEXT("ShirtRed", "Signal red"), TEXT("B23A2A"), TEXT("E6D3B0")),
			Colour(LOCTEXT("ShirtCream", "Oatmeal"), TEXT("D9C6A0"), TEXT("8A5A3A")),
			Colour(LOCTEXT("ShirtTeal", "Verdigris"), TEXT("3D7F78"), TEXT("D9C6A0")),
			Colour(LOCTEXT("ShirtPlum", "Beetroot"), TEXT("74324A"), TEXT("D8A79A")) };
		static const TArray<FDNILookOption> Overalls = {
			Colour(LOCTEXT("OverallsWork", "Workshop green"), TEXT("3E5A56"), TEXT("C9AE7E")),
			Colour(LOCTEXT("OverallsDenim", "Denim"), TEXT("3A536E"), TEXT("C98B3C")),
			Colour(LOCTEXT("OverallsCanvas", "Canvas"), TEXT("9A7446"), TEXT("E0C79A")),
			Colour(LOCTEXT("OverallsMoss", "Moss"), TEXT("56613A"), TEXT("D2B46A")),
			Colour(LOCTEXT("OverallsSlate", "Slate"), TEXT("43484D"), TEXT("C7C0B0")),
			Colour(LOCTEXT("OverallsBrick", "Brick"), TEXT("8C4630"), TEXT("E2C08E")) };
		static const TArray<FDNILookOption> Boots = {
			Colour(LOCTEXT("BootsMud", "Mud brown"), TEXT("5C4231"), TEXT("A8392B")),
			Colour(LOCTEXT("BootsTan", "Tan"), TEXT("A46A34"), TEXT("3B2A20")),
			Colour(LOCTEXT("BootsBlack", "Pit black"), TEXT("2F2B2A"), TEXT("8C7B66")),
			Colour(LOCTEXT("BootsOxblood", "Oxblood"), TEXT("6F2A22"), TEXT("D7B98B")),
			Colour(LOCTEXT("BootsYellow", "Wellies"), TEXT("D6A21F"), TEXT("39352F")) };

		const TArray<FDNILookOption>* const Lists[] = { &Build, &Skin, &Face, &Hair, &HairColour, &Whiskers, &Hat, &Shirt, &Overalls, &Boots };
		static_assert(UE_ARRAY_COUNT(Lists) == static_cast<int32>(EDNILook::Count));
		return *Lists[static_cast<int32>(Look)];
	}
}

void FDNIAppearance::Set(EDNILook Look, int32 Value)
{
	const int32 Num = DNILooks::Options(Look).Num();
	Choice[static_cast<int32>(Look)] = ((Value % Num) + Num) % Num;
}

void FDNIAppearance::Randomise()
{
	for (int32 Look = 0; Look < static_cast<int32>(EDNILook::Count); ++Look)
	{
		Choice[Look] = FMath::RandHelper(DNILooks::Options(static_cast<EDNILook>(Look)).Num());
	}
	// Two in three farmers shave.
	if (FMath::RandHelper(3) > 0)
	{
		Set(EDNILook::Whiskers, 0);
	}
}

void FDNIAppearance::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	int32 Num = static_cast<int32>(EDNILook::Count);
	Ar << Version << Num;
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		int32 Value = i < static_cast<int32>(EDNILook::Count) ? Choice[i] : 0;
		Ar << Value;
		if (Ar.IsLoading() && i < static_cast<int32>(EDNILook::Count))
		{
			const int32 Last = DNILooks::Options(static_cast<EDNILook>(i)).Num() - 1;
			Choice[i] = FMath::Clamp(Value, 0, Last);
		}
	}
}

namespace DNILooks
{
	FText Title(EDNILook Look)
	{
		switch (Look)
		{
		case EDNILook::Build: return LOCTEXT("Build", "Build");
		case EDNILook::Skin: return LOCTEXT("Skin", "Skin");
		case EDNILook::Face: return LOCTEXT("Face", "Face");
		case EDNILook::Hair: return LOCTEXT("Hair", "Hair");
		case EDNILook::HairColour: return LOCTEXT("HairColour", "Hair colour");
		case EDNILook::Whiskers: return LOCTEXT("Whiskers", "Whiskers");
		case EDNILook::Hat: return LOCTEXT("Hat", "Hat");
		case EDNILook::Shirt: return LOCTEXT("Shirt", "Shirt");
		case EDNILook::Overalls: return LOCTEXT("Overalls", "Dungarees");
		case EDNILook::Boots: return LOCTEXT("Boots", "Boots");
		default: return FText::GetEmpty();
		}
	}

	TConstArrayView<FDNILookOption> Options(EDNILook Look) { return List(Look); }

	const FDNILookOption& Chosen(const FDNIAppearance& Appearance, EDNILook Look)
	{
		const TArray<FDNILookOption>& All = List(Look);
		return All[FMath::Clamp(Appearance.Get(Look), 0, All.Num() - 1)];
	}
}

#undef LOCTEXT_NAMESPACE
