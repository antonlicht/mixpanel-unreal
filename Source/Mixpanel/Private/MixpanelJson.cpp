#include "MixpanelJson.h"

#include "MixpanelSubsystem.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

static bool IsSameName(const FString& A, const FString& B)
{
	return A.Equals(B, ESearchCase::CaseSensitive);
}

TSharedPtr<FJsonValue> FMixpanelProperties::Find(const FString& Name) const
{
	const TPair<FString, TSharedPtr<FJsonValue>>* Field = Fields.FindByPredicate([&Name](const auto& Other) { return IsSameName(Other.Key, Name); });
	return Field ? Field->Value : nullptr;
}

void FMixpanelProperties::Set(const FString& Name, const TSharedPtr<FJsonValue>& Value)
{
	if (TPair<FString, TSharedPtr<FJsonValue>>* Field = Fields.FindByPredicate([&Name](const auto& Other) { return IsSameName(Other.Key, Name); }))
	{
		Field->Value = Value;
	}
	else
	{
		Fields.Emplace(Name, Value);
	}
}

void FMixpanelProperties::Set(const FString& Name, const FString& Value)
{
	Set(Name, MakeShared<FJsonValueString>(Value));
}

void FMixpanelProperties::Set(const FString& Name, const double Value)
{
	Set(Name, MakeShared<FJsonValueNumber>(Value));
}

void FMixpanelProperties::Remove(const FString& Name)
{
	Fields.RemoveAll([&Name](const auto& Other) { return IsSameName(Other.Key, Name); });
}

void FMixpanelProperties::Fill(const FMixpanelProperties& Other)
{
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Other.Fields)
	{
		if (!Find(Field.Key).IsValid())
		{
			Fields.Add(Field);
		}
	}
}

namespace MixpanelJson
{
	using FCondensedWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;
	using FCondensedWriterFactory = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

	static bool IsSendable(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid() || Value->Type != EJson::Number)
		{
			return true;
		}
		double Number = 0.0;
		if (!Value->TryGetNumber(Number) || !FMath::IsFinite(Number))
		{
			return false;
		}
		if (Value->PreferStringRepresentation())
		{
			TArray<TSharedPtr<FJsonValue>> Parsed;
			return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(TEXT("[") + Value->AsString() + TEXT("]")), Parsed)
				&& Parsed.Num() == 1 && Parsed[0].IsValid() && Parsed[0]->Type == EJson::Number;
		}
		return true;
	}

	TSharedPtr<FJsonValue> Copy(const FString& Name, const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return MakeShared<FJsonValueNull>();
		}
		if (!IsSendable(Value))
		{
			UE_LOG(LogMixpanel, Warning, TEXT("Left out a value of %s: not a valid number."), *Name);
			return nullptr;
		}
		if (Value->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object.IsValid())
			{
				return MakeShared<FJsonValueNull>();
			}
			return MakeShared<FJsonValueObject>(Copy(*Object));
		}
		if (Value->Type == EJson::Array)
		{
			TArray<TSharedPtr<FJsonValue>> Elements;
			for (const TSharedPtr<FJsonValue>& Element : Value->AsArray())
			{
				if (const TSharedPtr<FJsonValue> ElementCopy = Copy(Name, Element))
				{
					Elements.Add(ElementCopy);
				}
			}
			return MakeShared<FJsonValueArray>(Elements);
		}
		return Value;
	}

	TSharedRef<FJsonObject> Copy(const FJsonObject& Source)
	{
		const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
		for (const auto& Field : Source.Values)
		{
			const FString Name(*Field.Key);
			if (Name.IsEmpty())
			{
				continue;
			}
			if (const TSharedPtr<FJsonValue> ValueCopy = Copy(Name, Field.Value))
			{
				Result->Values.Add(Field.Key, ValueCopy);
			}
		}
		return Result;
	}

	FMixpanelProperties CopyProperties(const FJsonObject& Source)
	{
		FMixpanelProperties Result;
		const TSharedRef<FJsonObject> Object = Copy(Source);
		for (const auto& Field : Object->Values)
		{
			Result.Fields.Emplace(FString(*Field.Key), Field.Value);
		}
		return Result;
	}

	FString ToText(const FMixpanelProperties& Properties)
	{
		FString Text;
		const TSharedRef<FCondensedWriter> Writer = FCondensedWriterFactory::Create(&Text);
		Writer->WriteObjectStart();
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Properties.Fields)
		{
			FJsonSerializer::Serialize(Field.Value, Field.Key, Writer, false);
		}
		Writer->WriteObjectEnd();
		Writer->Close();
		return Text;
	}

	FString ToText(const TSharedRef<FJsonObject>& Object)
	{
		FString Text;
		FJsonSerializer::Serialize(Object, FCondensedWriterFactory::Create(&Text));
		return Text;
	}

	FString ToText(const TSharedPtr<FJsonValue>& Value)
	{
		FString Text;
		const TSharedRef<FCondensedWriter> Writer = FCondensedWriterFactory::Create(&Text);
		FJsonSerializer::Serialize(Value, FString(), Writer);
		return Text;
	}

	TSharedPtr<FJsonObject> ParseObject(const FString& Text)
	{
		TSharedPtr<FJsonObject> Object;
		return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object) ? Object : nullptr;
	}

	bool SplitList(const FString& Text, TArray<FString>& OutObjects)
	{
		TArray<TSharedPtr<FJsonValue>> Values;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Values))
		{
			return false;
		}
		int32 Depth = 0;
		int32 Start = 0;
		bool bInString = false;
		for (int32 Index = 0; Index < Text.Len(); ++Index)
		{
			const TCHAR Character = Text[Index];
			if (bInString)
			{
				if (Character == TEXT('\\'))
				{
					++Index;
				}
				bInString = Character != TEXT('"');
			}
			else if (Character == TEXT('"'))
			{
				bInString = true;
			}
			else if (Character == TEXT('{') || Character == TEXT('['))
			{
				if (++Depth == 2)
				{
					Start = Index;
				}
			}
			else if (Character == TEXT('}') || Character == TEXT(']'))
			{
				if (Depth-- == 2 && Character == TEXT('}'))
				{
					OutObjects.Add(Text.Mid(Start, Index - Start + 1));
				}
			}
		}
		return true;
	}
}
