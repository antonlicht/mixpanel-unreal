#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include <cstddef>
#include <type_traits>
#include "MixpanelValue.generated.h"

/** The value of a property: a string, number, boolean, list, or object. */
USTRUCT(BlueprintType, meta = (DisplayName = "Mixpanel Value", HasNativeMake = "/Script/Mixpanel.MixpanelBlueprintLibrary.MakeValueFromString", DisableSplitPin))
struct MIXPANEL_API FMixpanelValue
{
	GENERATED_BODY()

	FMixpanelValue() = default;
	FMixpanelValue(std::nullptr_t) = delete;

	FMixpanelValue(const FString& Value);
	FMixpanelValue(const TCHAR* Value);
	FMixpanelValue(FName Value);

	template <typename T>
		requires std::is_arithmetic_v<T>
	FMixpanelValue(const T Value)
	{
		if constexpr (std::is_same_v<T, bool>)
		{
			SetBool(Value);
		}
		else if constexpr (std::is_integral_v<T> && sizeof(T) > 4)
		{
			SetDigits(LexToString(Value));
		}
		else
		{
			SetNumber(static_cast<double>(Value));
		}
	}

	template <typename T>
	FMixpanelValue(const TArray<T>& Values)
	{
		TArray<FMixpanelValue> List;
		for (const T& Value : Values)
		{
			List.Emplace(Value);
		}
		SetList(List);
	}

	FMixpanelValue(const TSharedPtr<FJsonObject>& Value);
	FMixpanelValue(const TSharedRef<FJsonObject>& Value);

	template <typename T>
		requires std::is_base_of_v<FJsonValue, T>
	FMixpanelValue(const TSharedPtr<T>& Value)
		: Json(Value)
	{
	}

	template <typename T>
		requires std::is_base_of_v<FJsonValue, T>
	FMixpanelValue(const TSharedRef<T>& Value)
		: Json(Value)
	{
	}

	bool IsSet() const { return Json.IsValid(); }
	const TSharedPtr<FJsonValue>& GetJson() const { return Json; }

	FString ToString() const;
	double ToNumber(double Fallback = 0.0) const;
	bool ToBool(bool bFallback = false) const;

	bool Identical(const FMixpanelValue* Other, uint32 PortFlags) const;
	void PostScriptConstruct() { Json.Reset(); }

private:
	void SetBool(bool bValue);
	void SetNumber(double Value);
	void SetDigits(const FString& Value);
	void SetList(const TArray<FMixpanelValue>& Values);

	TSharedPtr<FJsonValue> Json;
};

template <>
struct TStructOpsTypeTraits<FMixpanelValue> : TStructOpsTypeTraitsBase2<FMixpanelValue>
{
	enum
	{
		WithIdentical = true,
		WithPostScriptConstruct = true
	};
};
