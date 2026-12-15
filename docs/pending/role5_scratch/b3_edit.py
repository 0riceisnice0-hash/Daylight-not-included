"""Beta 3 edits, on top of b2a_edit.py. usage: python b3_edit.py <project root>. Needs role 3's Factory/DNIWater.h (IDNIWaterUser)."""
import os, sys, shutil
ROOT = sys.argv[1]; HERE = os.path.dirname(os.path.abspath(__file__)); files = {}; ends = {}
BH, BC = "Source/DNI/Crops/DNICropBed.h", "Source/DNI/Crops/DNICropBed.cpp"
RH, RC = "Source/DNI/Crops/DNICropPlant.h", "Source/DNI/Crops/DNICropPlant.cpp"
CC = "Source/DNI/Player/DNICharacter.cpp"
def load(p):
    if p not in files:
        raw = open(os.path.join(ROOT, p), encoding="utf8", newline="").read(); ends[p] = "\r\n" if "\r\n" in raw else "\n"; files[p] = raw.replace("\r\n", "\n")
    return files[p]
def sub(p, a, b):
    s = load(p); assert s.count(a) == 1, (p, s.count(a), a[:90]); files[p] = s.replace(a, b)
def between(p, a, b, new):
    s = load(p); i = s.index(a); j = s.index(b, i) if b else len(s); files[p] = s[:i] + new + s[j:]

sub(BH, "class ADNICropPlant;\n", "class ADNICropPlant;\nclass UDNIPlantRow;\n")
sub(BH, "	/** Water landing at a point soaks in around it. Amount is what one spot would get right underneath. */\n	void AddWaterAt(const FVector& Where, float Amount);\n\n", "")
sub(BH, "	int32 GetSpotCount() const { return SpotCount; }\n", "")
sub(BH, "	UPROPERTY(Transient) TArray<TObjectPtr<ADNICropPlant>> Plants;\n", "	UPROPERTY(VisibleAnywhere, Category = \"DNI\") TObjectPtr<UDNIPlantRow> Row;\n")
sub(BC, "#include \"Crops/DNICropPlant.h\"\n#include \"Engine/World.h\"\n", "#include \"Crops/DNIPlantRow.h\"\n")
sub(BC, "	Bed->SetCollisionProfileName(TEXT(\"BlockAll\"));\n}\n", "	Bed->SetCollisionProfileName(TEXT(\"BlockAll\"));\n	Row = CreateDefaultSubobject<UDNIPlantRow>(TEXT(\"Row\"));\n}\n")
sub(BC, "	return Plants.IsValidIndex(Spot) ? Plants[Spot].Get() : nullptr;\n", "	return Row->Get(Spot);\n")
between(BC, "	for (int32 i = 0; i < SpotCount; ++i)\n", None, """	Row->Spawn(SpotCount, Spacing, SoilHeight);
}

void ADNICropBed::SaveState(FArchive& Ar)
{
	int32 Version = 1;
	Ar << Version;
	Row->SaveSpots(Ar);
}
""")
sub(RH, "	/** For ADNICropBed. */\n", "	/** Takes the plant out of the soil, which stays as wet as it was. */\n	void Uproot();\n	/** For UDNIPlantRow. */\n")
sub(RH, "Spawned at soil level by ADNICropBed, which also saves it.", "Spawned at soil level by UDNIPlantRow, which also saves it.")
sub(RC, "#include \"Crops/DNICropBed.h\"\n", "#include \"Crops/DNIPlantRow.h\"\n")
sub(RC, "	const ADNICropBed* Bed = Cast<ADNICropBed>(GetOwner());\n	// Measured to the bed,", "	const UDNIPlantRow* Row = GetOwner() ? GetOwner()->FindComponentByClass<UDNIPlantRow>() : nullptr;\n	// Measured to the bed,")
sub(RC, "Bed ? Bed->GetActorLocation() : GetActorLocation()", "Row ? Row->GetOwner()->GetActorLocation() : GetActorLocation()")
sub(RC, "	if (Bed)\n	{\n		const double Needed", "	if (Row && Row->Num() > 0)\n	{\n		const double Needed")
sub(RC, "Scale / Bed->Spacing;", "Scale / Row->GetSpacing();")
sub(RC, "Needed <= 3.0 ? 3 : Bed->GetSpotCount();", "Needed <= 3.0 ? 3 : Row->Num();")
sub(RC, "Share == 1 ? this : Bed->GetPlant(i);", "Share == 1 ? this : Row->Get(i);")
sub(RC, "bool ADNICropPlant::AnyPlanted(", """void ADNICropPlant::Uproot()
{
	bPlanted = false;
	Growth = 0.f;
	LastStage = 0;
	PickedCount = 0;
	for (FFruit& Fruit : Fruits)
	{
		Fruit = FFruit();
	}
	RefreshAll();
	if (UDNIOpticsSubsystem* Optics = GetWorld()->GetSubsystem<UDNIOpticsSubsystem>())
	{
		Optics->RequestSolve();
	}
}

bool ADNICropPlant::AnyPlanted(""")
sub(CC, "#include \"Crops/DNICropBed.h\"\n#include \"Crops/DNICropPlant.h\"\n", "#include \"Crops/DNICropPlant.h\"\n#include \"Crops/DNIPlantRow.h\"\n")
sub(CC, "			for (TActorIterator<ADNICropBed> It(GetWorld()); It; ++It)\n			{\n				It->AddWaterAt(StreamTo, Soak);\n			}\n", "			UDNIPlantRow::WaterAt(GetWorld(), StreamTo, Soak);\n")
for p, s in files.items():
    open(os.path.join(ROOT, p), "w", encoding="utf8", newline=ends[p]).write(s)
for f in os.listdir(os.path.join(HERE, "b3")):
    shutil.copy(os.path.join(HERE, "b3", f), os.path.join(ROOT, "Source/DNI/Crops", f))
print("edited", len(files), "files, added", len(os.listdir(os.path.join(HERE, "b3"))))
