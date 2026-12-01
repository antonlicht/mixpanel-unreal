#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

struct FMixpanelProperties
{
	TArray<TPair<FString, TSharedPtr<FJsonValue>>> Fields;

	TSharedPtr<FJsonValue> Find(const FString& Name) const;
	void Set(const FString& Name, const TSharedPtr<FJsonValue>& Value);
	void Set(const FString& Name, const FString& Value);
	void Set(const FString& Name, double Value);
	void Remove(const FString& Name);
	void Fill(const FMixpanelProperties& Other);
};

namespace MixpanelJson
{
	TSharedRef<FJsonObject> Copy(const FJsonObject& Source);
	FMixpanelProperties CopyProperties(const FJsonObject& Source);
	TSharedPtr<FJsonValue> Copy(const FString& Name, const TSharedPtr<FJsonValue>& Value);

	FString ToText(const TSharedRef<FJsonObject>& Object);
	FString ToText(const TSharedPtr<FJsonValue>& Value);
	FString ToText(const FMixpanelProperties& Properties);

	TSharedPtr<FJsonObject> ParseObject(const FString& Text);
	bool SplitList(const FString& Text, TArray<FString>& OutObjects);
}
