#include "Story/DNIStoryData.h"
#include "Story/DNIValley.h"

#include "Core/DNIGame.h"
#include "Core/DNITypes.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using FObject = TSharedPtr<FJsonObject>;

	FString Str(const FObject& O, const TCHAR* Field)
	{
		FString Out;
		O->TryGetStringField(Field, Out);
		return Out;
	}

	FText Txt(const FObject& O, const TCHAR* Field)
	{
		// Long texts may be written as a list of paragraphs.
		const TArray<TSharedPtr<FJsonValue>>* Lines = nullptr;
		if (O->TryGetArrayField(Field, Lines))
		{
			TArray<FString> Parts;
			for (const TSharedPtr<FJsonValue>& Line : *Lines)
			{
				Parts.Add(Line->AsString());
			}
			return FText::FromString(FString::Join(Parts, TEXT("\n\n")));
		}
		return FText::FromString(Str(O, Field));
	}

	FName Nam(const FObject& O, const TCHAR* Field) { return FName(*Str(O, Field)); }

	int32 Int(const FObject& O, const TCHAR* Field, int32 Default = 0)
	{
		int32 Out = Default;
		O->TryGetNumberField(Field, Out);
		return Out;
	}

	FDNIStoryTest Test(const FObject& O, const TCHAR* Field)
	{
		FDNIStoryTest Out;
		FString Text = Str(O, Field);
		FString Right;
		if (Text.Split(TEXT(">="), &Text, &Right))
		{
			Out.AtLeast = FCString::Atoi(*Right);
		}
		if (!Text.IsEmpty() && (!Text.Split(TEXT(":"), &Out.Kind, &Right) || Right.IsEmpty()))
		{
			UE_LOG(LogDNI, Error, TEXT("story.json: cannot read condition '%s'"), *Text);
		}
		Out.Name = FName(*Right.TrimStartAndEnd());
		if (Out.Kind == TEXT("wait") || Out.Kind == TEXT("bedsinbox") || Out.Kind == TEXT("bedsfed") || Out.Kind == TEXT("rep")
			|| Out.Kind == TEXT("canwater") || Out.Kind == TEXT("handlight") || Out.Kind == TEXT("infarm"))
		{
			// "wait:7" means seven; there is no name.
			Out.AtLeast = FCString::Atoi(*Right);
			Out.Name = NAME_None;
		}
		if (Out.Kind == TEXT("has") && !DNIItems::Find(Out.Name))
		{
			UE_LOG(LogDNI, Error, TEXT("story.json: condition names unknown item '%s'"), *Right);
		}
		return Out;
	}

	/** False while any item in the entry's "needs" list is unreleased: the entry is then left out, and returns by itself on release. */
	bool Ready(const FObject& O)
	{
		const TArray<TSharedPtr<FJsonValue>>* Needs = nullptr;
		if (!O->TryGetArrayField(TEXT("needs"), Needs))
		{
			return true;
		}
		bool bReady = true;
		for (const TSharedPtr<FJsonValue>& Need : *Needs)
		{
			const FName Item(*Need->AsString());
			if (!DNIItems::Find(Item))
			{
				UE_LOG(LogDNI, Error, TEXT("story.json: 'needs' names unknown item '%s'"), *Item.ToString());
			}
			bReady &= DNIItems::IsReleased(Item);
		}
		return bReady;
	}

	template <typename F>
	void ForEach(const FObject& Root, const TCHAR* Field, F&& Do)
	{
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!Root->TryGetArrayField(Field, List))
		{
			UE_LOG(LogDNI, Error, TEXT("story.json has no list '%s'"), Field);
			return;
		}
		for (const TSharedPtr<FJsonValue>& Value : *List)
		{
			const TSharedPtr<FJsonObject>* O = nullptr;
			if (Value->TryGetObject(O) && Ready(*O))
			{
				Do(*O);
			}
		}
	}

	FDNIStoryData Load()
	{
		FDNIStoryData Data;
		// VALLEY: its own short route (no cave tutorial, lift, green boxes or Hollow letters). story.json stays for the cave.
		const FString Path = FPaths::ProjectContentDir() / (DNIValley::IsValleyRun() ? TEXT("Story/valley_story.json") : TEXT("Story/story.json"));
		FString Json;
		FObject Root;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDNI, Error, TEXT("Cannot read %s"), *Path);
			return Data;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			UE_LOG(LogDNI, Error, TEXT("story.json, line %u: %s"), Reader->GetLineNumber(), *Reader->GetErrorMessage());
			return Data;
		}

		ForEach(Root, TEXT("people"), [&](const FObject& O)
		{
			Data.People.Add({ Nam(O, TEXT("id")), Txt(O, TEXT("name")), Txt(O, TEXT("role")), Nam(O, TEXT("hand")),
				FLinearColor(FColor::FromHex(Str(O, TEXT("ink")))) });
		});
		const auto CheckPerson = [&](FName Who)
		{
			if (!Data.FindPerson(Who))
			{
				UE_LOG(LogDNI, Error, TEXT("story.json: unknown person '%s'"), *Who.ToString());
			}
		};
		ForEach(Root, TEXT("notes"), [&](const FObject& O)
		{
			FDNIStoryNote& N = Data.Notes.AddDefaulted_GetRef();
			N.Id = Nam(O, TEXT("id"));
			N.From = Nam(O, TEXT("from"));
			N.Title = Txt(O, TEXT("title"));
			N.Body = Txt(O, TEXT("text"));
			N.When = Test(O, TEXT("when"));
			N.Delay = static_cast<float>(Int(O, TEXT("delay")));
			O->TryGetBoolField(TEXT("onBoard"), N.bOnBoard);
			CheckPerson(N.From);
		});
		ForEach(Root, TEXT("orders"), [&](const FObject& O)
		{
			FDNIStoryOrder& N = Data.Orders.AddDefaulted_GetRef();
			N.Id = Nam(O, TEXT("id"));
			N.From = Nam(O, TEXT("from"));
			N.Title = Txt(O, TEXT("title"));
			N.Body = Txt(O, TEXT("text"));
			N.Thanks = Txt(O, TEXT("thanks"));
			N.Short = O->HasField(TEXT("short")) ? Txt(O, TEXT("short")) : N.Title;
			N.Rep = Int(O, TEXT("rep"));
			const TArray<TSharedPtr<FJsonValue>>* Multi = nullptr;
			if (O->TryGetArrayField(TEXT("items"), Multi))
			{
				for (const TSharedPtr<FJsonValue>& V : *Multi)
				{
					const TSharedPtr<FJsonObject>* L = nullptr;
					if (V->TryGetObject(L))
					{
						N.Lines.Add({ Nam(*L, TEXT("item")), FMath::Max(1, Int(*L, TEXT("count"), 1)) });
					}
				}
			}
			else
			{
				N.Lines.Add({ Nam(O, TEXT("item")), FMath::Max(1, Int(O, TEXT("count"), 1)) });
			}
			N.Item = N.Lines.IsEmpty() ? NAME_None : N.Lines[0].Item;
			N.Count = 0;
			for (const FDNIOrderLine& L : N.Lines)
			{
				N.Count += L.Count;
				if (!DNIItems::Find(L.Item))
				{
					UE_LOG(LogDNI, Error, TEXT("story.json: order '%s' wants unknown item '%s'"), *N.Id.ToString(), *L.Item.ToString());
				}
			}
			N.RushSeconds = static_cast<float>(Int(O, TEXT("rush")));
			N.RushBonus = Int(O, TEXT("rushBonus"));
			O->TryGetBoolField(TEXT("daily"), N.bDaily);
			N.Money = Int(O, TEXT("money"));
			N.GiftItem = Nam(O, TEXT("gift"));
			N.GiftCount = Int(O, TEXT("giftCount"));
			if (!N.GiftItem.IsNone() && !DNIItems::IsReleased(N.GiftItem))
			{
				N.GiftItem = NAME_None;
				N.GiftCount = 0;
			}
			N.Milestone = Nam(O, TEXT("milestone"));
			N.When = Test(O, TEXT("when"));
			CheckPerson(N.From);
		});
		ForEach(Root, TEXT("goals"), [&](const FObject& O)
		{
			FDNIStoryGoal& G = Data.Goals.AddDefaulted_GetRef();
			G.Id = Nam(O, TEXT("id"));
			G.Text = Txt(O, TEXT("text"));
			G.Key = Txt(O, TEXT("key"));
			G.Done = Test(O, TEXT("done"));
			G.When = Test(O, TEXT("when"));
			G.Until = Test(O, TEXT("until"));
			G.Skip = Test(O, TEXT("skip"));
			O->TryGetBoolField(TEXT("tutorial"), G.bTutorial);
			G.Prompt = Txt(O, TEXT("prompt"));
			G.Guide = Nam(O, TEXT("guide"));
			G.Icon = Nam(O, TEXT("icon"));
			G.Rep = Int(O, TEXT("rep"));
			const TArray<TSharedPtr<FJsonValue>>* Alts = nullptr;
			if (O->TryGetArrayField(TEXT("alts"), Alts))
			{
				for (const TSharedPtr<FJsonValue>& Value : *Alts)
				{
					const TSharedPtr<FJsonObject>* AltObject = nullptr;
					if (Value.IsValid() && Value->TryGetObject(AltObject))
					{
						FDNIStoryGoal::FAlt& Alt = G.Alts.AddDefaulted_GetRef();
						Alt.When = Test(*AltObject, TEXT("when"));
						Alt.Prompt = Txt(*AltObject, TEXT("prompt"));
						Alt.Key = Txt(*AltObject, TEXT("key"));
					}
				}
			}
		});
		ForEach(Root, TEXT("achievements"), [&](const FObject& O)
		{
			FDNIStoryAchievement& A = Data.Achievements.AddDefaulted_GetRef();
			A.Id = Nam(O, TEXT("id"));
			A.Title = Txt(O, TEXT("title"));
			A.Text = Txt(O, TEXT("text"));
			A.When = Test(O, TEXT("when"));
			A.Money = Int(O, TEXT("money"));
			A.Rep = Int(O, TEXT("rep"));
		});
		const TSharedPtr<FJsonObject>* Lines = nullptr;
		if (Root->TryGetObjectField(TEXT("lines"), Lines))
		{
			for (const auto& Pair : (*Lines)->Values)
			{
				Data.Lines.Add(FName(*FString(*Pair.Key)), FText::FromString(Pair.Value->AsString()));
			}
		}
		UE_LOG(LogDNI, Display, TEXT("Story: %d notes, %d orders, %d goals"), Data.Notes.Num(), Data.Orders.Num(), Data.Goals.Num());
		return Data;
	}
}

const FDNIStoryData& FDNIStoryData::Get()
{
	static const FDNIStoryData Data = Load();
	return Data;
}
