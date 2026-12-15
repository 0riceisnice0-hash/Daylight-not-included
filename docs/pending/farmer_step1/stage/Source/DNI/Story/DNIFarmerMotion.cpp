#include "Story/DNIFarmerMotion.h"

#include "Core/DNITypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace
{
	constexpr uint32 Version = 1;

	FName ReadName(FMemoryReader& Ar)
	{
		uint8 Length = 0;
		Ar << Length;
		TArray<ANSICHAR> Text;
		Text.SetNumZeroed(Length + 1);
		Ar.Serialize(Text.GetData(), Length);
		return FName(ANSI_TO_TCHAR(Text.GetData()));
	}

	bool Read(DNIFarmerMotion::FSet& Set)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Story/FarmerMotion.bin");
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			UE_LOG(LogDNI, Error, TEXT("Farmer motion: cannot read %s"), *Path);
			return false;
		}
		FMemoryReader Ar(Bytes);
		uint8 Magic[4] = {};
		uint32 FileVersion = 0;
		uint16 Rate = 0, NumBones = 0, NumClips = 0;
		Ar.Serialize(Magic, 4);
		Ar << FileVersion << Rate << NumBones << NumClips;
		if (FMemory::Memcmp(Magic, "DNFM", 4) != 0 || FileVersion != Version || Rate == 0 || NumBones == 0)
		{
			UE_LOG(LogDNI, Error, TEXT("Farmer motion: %s is not version %u"), *Path, Version);
			return false;
		}
		Set.Rate = Rate;
		for (int32 Index = 0; Index < NumBones && !Ar.IsError(); ++Index)
		{
			Set.Bones.Add(ReadName(Ar));
			int16 Parent = 0;
			Ar << Parent;
			if (Parent >= Index)
			{
				return false;
			}
			Set.Parents.Add(Parent < 0 ? INDEX_NONE : Parent);
		}
		for (int32 Index = 0; Index < NumClips && !Ar.IsError(); ++Index)
		{
			DNIFarmerMotion::FClip& Clip = Set.Clips.AddDefaulted_GetRef();
			Clip.Name = ReadName(Ar);
			uint8 Loop = 0, NumEvents = 0;
			uint16 Frames = 0;
			Ar << Loop << Frames << NumEvents;
			Clip.bLoop = Loop != 0;
			Clip.Frames = Frames;
			for (int32 Event = 0; Event < NumEvents && !Ar.IsError(); ++Event)
			{
				const FName Name = ReadName(Ar);
				uint16 Frame = 0;
				Ar << Frame;
				Clip.Events.Emplace(Name, Frame);
			}
			Clip.Switches.SetNum(Frames);
			for (DNIFarmerMotion::FSwitches& Row : Clip.Switches)
			{
				Ar << Row.Right << Row.Left << Row.Prop << Row.Set;
			}
			Clip.Samples.Reserve(Frames * NumBones);
			for (int32 Sample = 0; Sample < Frames * NumBones && !Ar.IsError(); ++Sample)
			{
				int16 V[10] = {};
				for (int16& Value : V)
				{
					Ar << Value;
				}
				const FQuat Turn = FQuat(V[3], V[4], V[5], V[6]).GetNormalized();
				Clip.Samples.Emplace(Turn, FVector(V[0], V[1], V[2]) / 100.0, FVector(V[7], V[8], V[9]) / 4096.0);
			}
			if (Frames < 2)
			{
				return false;
			}
		}
		if (Ar.IsError() || Ar.Tell() != Bytes.Num())
		{
			UE_LOG(LogDNI, Error, TEXT("Farmer motion: %s is damaged"), *Path);
			return false;
		}
		return true;
	}
}

const DNIFarmerMotion::FClip* DNIFarmerMotion::FSet::Find(FName Name) const
{
	return Clips.FindByPredicate([Name](const FClip& Clip) { return Clip.Name == Name; });
}

const DNIFarmerMotion::FSet* DNIFarmerMotion::Get()
{
	static TOptional<FSet> Loaded;
	static bool bTried = false;
	if (!bTried)
	{
		bTried = true;
		FSet Set;
		if (Read(Set))
		{
			Loaded = MoveTemp(Set);
		}
	}
	return Loaded.IsSet() ? &Loaded.GetValue() : nullptr;
}

void DNIFarmerMotion::Sample(const FSet& Set, const FClip& Clip, float Seconds, TArray<FTransform>& OutLocal, FSwitches* OutSwitches)
{
	const int32 NumBones = Set.Bones.Num();
	const float Length = Set.Duration(Clip);
	const float Time = Clip.bLoop ? FMath::Fmod(FMath::Max(Seconds, 0.f), Length) : FMath::Clamp(Seconds, 0.f, Length);
	const float Frame = Time * Set.Rate;
	const int32 A = FMath::Clamp(FMath::FloorToInt(Frame), 0, Clip.Frames - 1);
	const int32 B = FMath::Min(A + 1, Clip.Frames - 1);
	const float Alpha = Frame - A;
	OutLocal.SetNum(NumBones, EAllowShrinking::No);
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		const FTransform& P = Clip.Samples[A * NumBones + Bone];
		const FTransform& Q = Clip.Samples[B * NumBones + Bone];
		OutLocal[Bone] = FTransform(FQuat::Slerp(P.GetRotation(), Q.GetRotation(), Alpha).GetNormalized(),
			FMath::Lerp(P.GetTranslation(), Q.GetTranslation(), Alpha), FMath::Lerp(P.GetScale3D(), Q.GetScale3D(), Alpha));
	}
	if (OutSwitches)
	{
		// Hand sculpts swap, they never morph: take the nearer sample.
		*OutSwitches = Clip.Switches[Alpha < 0.5f ? A : B];
	}
}

void DNIFarmerMotion::Blend(TArray<FTransform>& InOut, const TArray<FTransform>& Other, float Alpha)
{
	for (int32 Bone = 0; Bone < FMath::Min(InOut.Num(), Other.Num()); ++Bone)
	{
		FTransform& P = InOut[Bone];
		const FTransform& Q = Other[Bone];
		P = FTransform(FQuat::Slerp(P.GetRotation(), Q.GetRotation(), Alpha).GetNormalized(),
			FMath::Lerp(P.GetTranslation(), Q.GetTranslation(), Alpha), FMath::Lerp(P.GetScale3D(), Q.GetScale3D(), Alpha));
	}
}

void DNIFarmerMotion::ToComponent(const FSet& Set, const TArray<FTransform>& Local, TArray<FTransform>& OutComponent)
{
	OutComponent.SetNum(Local.Num(), EAllowShrinking::No);
	for (int32 Bone = 0; Bone < Local.Num(); ++Bone)
	{
		const int32 Parent = Set.Parents[Bone];
		OutComponent[Bone] = Parent == INDEX_NONE ? Local[Bone] : Local[Bone] * OutComponent[Parent];
	}
}
