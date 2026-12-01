#include "MixpanelValue.h"

#include "MixpanelJson.h"

FMixpanelValue::FMixpanelValue(const FString& Value)
	: Json(MakeShared<FJsonValueString>(Value))
{
}

FMixpanelValue::FMixpanelValue(const TCHAR* Value)
{
	if (Value)
	{
		Json = MakeShared<FJsonValueString>(FString(Value));
	}
}

FMixpanelValue::FMixpanelValue(const FName Value)
	: Json(MakeShared<FJsonValueString>(Value.ToString()))
{
}

FMixpanelValue::FMixpanelValue(const TSharedPtr<FJsonObject>& Value)
{
	if (Value.IsValid())
	{
		Json = MakeShared<FJsonValueObject>(Value);
	}
}

FMixpanelValue::FMixpanelValue(const TSharedRef<FJsonObject>& Value)
	: Json(MakeShared<FJsonValueObject>(Value))
{
}

void FMixpanelValue::SetBool(const bool bValue)
{
	Json = MakeShared<FJsonValueBoolean>(bValue);
}

void FMixpanelValue::SetNumber(const double Value)
{
	Json = MakeShared<FJsonValueNumber>(Value);
}

void FMixpanelValue::SetDigits(const FString& Value)
{
	Json = MakeShared<FJsonValueNumberString>(Value);
}

void FMixpanelValue::SetList(const TArray<FMixpanelValue>& Values)
{
	TArray<TSharedPtr<FJsonValue>> List;
	for (const FMixpanelValue& Value : Values)
	{
		if (Value.IsSet())
		{
			List.Add(Value.Json);
		}
	}
	Json = MakeShared<FJsonValueArray>(List);
}

bool FMixpanelValue::Identical(const FMixpanelValue* Other, uint32) const
{
	if (!Other || !Json.IsValid() || !Other->Json.IsValid())
	{
		return Other && Json.IsValid() == Other->Json.IsValid();
	}
	return Json->Type == Other->Json->Type && ToString().Equals(Other->ToString(), ESearchCase::CaseSensitive);
}

FString FMixpanelValue::ToString() const
{
	if (Json.IsValid() && Json->Type == EJson::String)
	{
		return Json->AsString();
	}
	const TSharedPtr<FJsonValue> Copy = Json.IsValid() ? MixpanelJson::Copy(TEXT("a Mixpanel Value"), Json) : nullptr;
	return Copy.IsValid() ? MixpanelJson::ToText(Copy) : FString();
}

double FMixpanelValue::ToNumber(const double Fallback) const
{
	double Number = Fallback;
	if (Json.IsValid() && (Json->Type == EJson::Number || Json->Type == EJson::String) && Json->TryGetNumber(Number))
	{
		return Number;
	}
	return Fallback;
}

bool FMixpanelValue::ToBool(const bool bFallback) const
{
	return Json.IsValid() && Json->Type == EJson::Boolean ? Json->AsBool() : bFallback;
}
