#include "MixpanelBlueprintLibrary.h"

#include "Dom/JsonObject.h"
#include "MixpanelSettings.h"
#include "MixpanelSubsystem.h"

static UMixpanelSubsystem* GetSubsystemForNode(const UObject* WorldContextObject, const TCHAR* Node)
{
	UMixpanelSubsystem* Mixpanel = UMixpanelSubsystem::Get(WorldContextObject);
	if (!Mixpanel)
	{
		static TSet<FString> WarnedNodes;
		bool bAlreadyWarned = false;
		WarnedNodes.Add(Node, &bAlreadyWarned);
		if (!bAlreadyWarned)
		{
			UE_LOG(LogMixpanel, Warning, TEXT("%s has no effect here, the Mixpanel subsystem is not available. Event Init of a Game Instance is too early; BeginPlay is the first place that works."), Node);
		}
	}
	return Mixpanel;
}

static TSharedRef<FJsonObject> ToJson(const TMap<FString, FMixpanelValue>& Values)
{
	const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	for (const TPair<FString, FMixpanelValue>& Value : Values)
	{
		if (Value.Value.IsSet())
		{
			Json->SetField(Value.Key, Value.Value.GetJson());
		}
	}
	return Json;
}

void UMixpanelBlueprintLibrary::TrackEvent(const UObject* WorldContextObject, const FString& EventName, const TMap<FString, FString>& Properties)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Track Event")))
	{
		const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		for (const TPair<FString, FString>& Property : Properties)
		{
			Json->SetStringField(Property.Key, Property.Value);
		}
		Mixpanel->Track(EventName, Json);
	}
}

void UMixpanelBlueprintLibrary::TrackEventWithProperty(const UObject* WorldContextObject, const FString& EventName, const FString& PropertyName, const FString& PropertyValue)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Track Event With Property")))
	{
		Mixpanel->Track(EventName, *PropertyName, PropertyValue);
	}
}

void UMixpanelBlueprintLibrary::TrackEventTyped(const UObject* WorldContextObject, const FString& EventName, const TMap<FString, FString>& StringProperties, const TMap<FString, double>& NumberProperties, const TMap<FString, bool>& BoolProperties)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Track Event (Typed)")))
	{
		const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
		for (const TPair<FString, FString>& Property : StringProperties)
		{
			Json->SetStringField(Property.Key, Property.Value);
		}
		for (const TPair<FString, double>& Property : NumberProperties)
		{
			Json->SetNumberField(Property.Key, Property.Value);
		}
		for (const TPair<FString, bool>& Property : BoolProperties)
		{
			Json->SetBoolField(Property.Key, Property.Value);
		}
		Mixpanel->Track(EventName, Json);
	}
}

void UMixpanelBlueprintLibrary::TrackEventValues(const UObject* WorldContextObject, const FString& EventName, const TMap<FString, FMixpanelValue>& Properties)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Track Event (Values)")))
	{
		Mixpanel->Track(EventName, ToJson(Properties));
	}
}

void UMixpanelBlueprintLibrary::Flush(const UObject* WorldContextObject)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Flush")))
	{
		Mixpanel->Flush();
	}
}

void UMixpanelBlueprintLibrary::Identify(const UObject* WorldContextObject, const FString& UserId)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Identify")))
	{
		Mixpanel->Identify(UserId);
	}
}

void UMixpanelBlueprintLibrary::Reset(const UObject* WorldContextObject)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Reset")))
	{
		Mixpanel->Reset();
	}
}

FString UMixpanelBlueprintLibrary::GetDistinctId(const UObject* WorldContextObject)
{
	const UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get Distinct Id"));
	return Mixpanel ? Mixpanel->GetDistinctId() : FString();
}

FString UMixpanelBlueprintLibrary::GetInstallId(const UObject* WorldContextObject)
{
	const UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get Install Id"));
	return Mixpanel ? Mixpanel->GetInstallId() : FString();
}

FString UMixpanelBlueprintLibrary::GetUserId(const UObject* WorldContextObject)
{
	const UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get User Id"));
	return Mixpanel ? Mixpanel->GetUserId() : FString();
}

void UMixpanelBlueprintLibrary::SetSuperPropertyString(const UObject* WorldContextObject, const FString& Name, const FString& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Super Property")))
	{
		Mixpanel->SetSuperProperty(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::SetSuperPropertyNumber(const UObject* WorldContextObject, const FString& Name, const double Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Super Property (Number)")))
	{
		Mixpanel->SetSuperProperty(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::SetSuperPropertyBool(const UObject* WorldContextObject, const FString& Name, const bool bValue)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Super Property (Bool)")))
	{
		Mixpanel->SetSuperProperty(Name, bValue);
	}
}

void UMixpanelBlueprintLibrary::SetSuperPropertyValue(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Super Property (Value)")))
	{
		Mixpanel->SetSuperProperty(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::ClearSuperProperty(const UObject* WorldContextObject, const FString& Name)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Clear Super Property")))
	{
		Mixpanel->ClearSuperProperty(Name);
	}
}

void UMixpanelBlueprintLibrary::ClearSuperProperties(const UObject* WorldContextObject)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Clear Super Properties")))
	{
		Mixpanel->ClearSuperProperties();
	}
}

void UMixpanelBlueprintLibrary::TimeEvent(const UObject* WorldContextObject, const FString& EventName)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Time Event")))
	{
		Mixpanel->TimeEvent(EventName);
	}
}

void UMixpanelBlueprintLibrary::ClearTimedEvent(const UObject* WorldContextObject, const FString& EventName)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Clear Timed Event")))
	{
		Mixpanel->ClearTimedEvent(EventName);
	}
}

void UMixpanelBlueprintLibrary::SetTrackingEnabled(const UObject* WorldContextObject, const bool bEnabled)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Tracking Enabled")))
	{
		Mixpanel->SetTrackingEnabled(bEnabled);
	}
}

bool UMixpanelBlueprintLibrary::IsTrackingEnabled(const UObject* WorldContextObject)
{
	if (const UMixpanelSubsystem* Mixpanel = UMixpanelSubsystem::Get(WorldContextObject))
	{
		return Mixpanel->IsTrackingEnabled();
	}
	bool bEnabled = !GetDefault<UMixpanelSettings>()->bOptOutByDefault;
	UMixpanelSubsystem::ReadTrackingChoice(bEnabled);
	return bEnabled;
}

bool UMixpanelBlueprintLibrary::HasTrackingChoice(const UObject* WorldContextObject)
{
	bool bEnabled = false;
	const UMixpanelSubsystem* Mixpanel = UMixpanelSubsystem::Get(WorldContextObject);
	return Mixpanel ? Mixpanel->HasTrackingChoice() : UMixpanelSubsystem::ReadTrackingChoice(bEnabled);
}

void UMixpanelBlueprintLibrary::SetProfileProperty(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Profile Property")))
	{
		Mixpanel->GetPeople().Set(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::SetProfilePropertyOnce(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Profile Property Once")))
	{
		Mixpanel->GetPeople().SetOnce(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::IncrementProfileProperty(const UObject* WorldContextObject, const FString& Name, const double By)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Increment Profile Property")))
	{
		Mixpanel->GetPeople().Increment(Name, By);
	}
}

void UMixpanelBlueprintLibrary::AppendToProfileList(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Append to Profile List")))
	{
		Mixpanel->GetPeople().Append(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::UnionProfileList(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Values)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Union Profile List")))
	{
		Mixpanel->GetPeople().Union(Name, Values);
	}
}

void UMixpanelBlueprintLibrary::RemoveFromProfileList(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Remove from Profile List")))
	{
		Mixpanel->GetPeople().Remove(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::UnsetProfileProperty(const UObject* WorldContextObject, const FString& Name)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Unset Profile Property")))
	{
		Mixpanel->GetPeople().Unset(Name);
	}
}

void UMixpanelBlueprintLibrary::DeleteProfile(const UObject* WorldContextObject)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Delete Profile")))
	{
		Mixpanel->GetPeople().Delete();
	}
}

void UMixpanelBlueprintLibrary::SetGroup(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Group")))
	{
		Mixpanel->SetGroup(GroupKey, GroupId);
	}
}

void UMixpanelBlueprintLibrary::AddGroup(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Add Group")))
	{
		Mixpanel->AddGroup(GroupKey, GroupId);
	}
}

void UMixpanelBlueprintLibrary::RemoveGroup(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Remove Group")))
	{
		Mixpanel->RemoveGroup(GroupKey, GroupId);
	}
}

void UMixpanelBlueprintLibrary::SetGroupProperty(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Group Property")))
	{
		Mixpanel->GetGroup(GroupKey, GroupId).Set(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::SetGroupPropertyOnce(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Group Property Once")))
	{
		Mixpanel->GetGroup(GroupKey, GroupId).SetOnce(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::UnionGroupList(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Values)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Union Group List")))
	{
		Mixpanel->GetGroup(GroupKey, GroupId).Union(Name, Values);
	}
}

void UMixpanelBlueprintLibrary::RemoveFromGroupList(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Value)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Remove from Group List")))
	{
		Mixpanel->GetGroup(GroupKey, GroupId).Remove(Name, Value);
	}
}

void UMixpanelBlueprintLibrary::UnsetGroupProperty(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Unset Group Property")))
	{
		Mixpanel->GetGroup(GroupKey, GroupId).Unset(Name);
	}
}

void UMixpanelBlueprintLibrary::DeleteGroupProfile(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Delete Group Profile")))
	{
		Mixpanel->GetGroup(GroupKey, GroupId).Delete();
	}
}

bool UMixpanelBlueprintLibrary::AreFlagsReady(const UObject* WorldContextObject)
{
	UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Are Flags Ready"));
	return Mixpanel && Mixpanel->GetFlags().AreReady();
}

bool UMixpanelBlueprintLibrary::IsFlagEnabled(const UObject* WorldContextObject, const FString& FlagKey, const bool bFallback)
{
	UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Is Flag Enabled"));
	return Mixpanel ? Mixpanel->GetFlags().IsEnabled(FlagKey, bFallback) : bFallback;
}

FString UMixpanelBlueprintLibrary::GetFlagValueString(const UObject* WorldContextObject, const FString& FlagKey, const FString& Fallback)
{
	UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get Flag Value (String)"));
	return Mixpanel ? Mixpanel->GetFlags().GetString(FlagKey, Fallback) : Fallback;
}

double UMixpanelBlueprintLibrary::GetFlagValueNumber(const UObject* WorldContextObject, const FString& FlagKey, const double Fallback)
{
	UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get Flag Value (Number)"));
	return Mixpanel ? Mixpanel->GetFlags().GetNumber(FlagKey, Fallback) : Fallback;
}

FMixpanelFlagVariant UMixpanelBlueprintLibrary::GetFlagVariant(const UObject* WorldContextObject, const FString& FlagKey, const FMixpanelFlagVariant& Fallback)
{
	UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get Flag Variant"));
	return Mixpanel ? Mixpanel->GetFlags().GetVariant(FlagKey, Fallback) : Fallback;
}

TMap<FString, FMixpanelFlagVariant> UMixpanelBlueprintLibrary::GetAllFlagVariants(const UObject* WorldContextObject)
{
	UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Get All Flag Variants"));
	return Mixpanel ? Mixpanel->GetFlags().GetAllVariants() : TMap<FString, FMixpanelFlagVariant>();
}

void UMixpanelBlueprintLibrary::LoadFlags(const UObject* WorldContextObject)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Load Flags")))
	{
		Mixpanel->GetFlags().Load();
	}
}

void UMixpanelBlueprintLibrary::SetFlagsContext(const UObject* WorldContextObject, const TMap<FString, FString>& AssignmentKeys, const TMap<FString, FMixpanelValue>& CustomProperties)
{
	if (UMixpanelSubsystem* Mixpanel = GetSubsystemForNode(WorldContextObject, TEXT("Mixpanel Set Flags Context")))
	{
		const TSharedRef<FJsonObject> Context = MakeShared<FJsonObject>();
		for (const TPair<FString, FString>& Key : AssignmentKeys)
		{
			Context->SetStringField(Key.Key, Key.Value);
		}
		if (!CustomProperties.IsEmpty())
		{
			Context->SetObjectField(TEXT("custom_properties"), ToJson(CustomProperties));
		}
		Mixpanel->GetFlags().SetContext(Context);
	}
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromString(const FString& Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromName(const FName Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromFloat(const double Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromInt(const int32 Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromInt64(const int64 Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromByte(const uint8 Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromBool(const bool Value)
{
	return Value;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromStrings(const TArray<FString>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromNames(const TArray<FName>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromFloats(const TArray<double>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromInts(const TArray<int32>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromInt64s(const TArray<int64>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromBytes(const TArray<uint8>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromBools(const TArray<bool>& Values)
{
	return Values;
}

FMixpanelValue UMixpanelBlueprintLibrary::MakeValueFromMap(const TMap<FString, FMixpanelValue>& Values)
{
	return ToJson(Values);
}

FString UMixpanelBlueprintLibrary::ValueToString(const FMixpanelValue& Value)
{
	return Value.ToString();
}

double UMixpanelBlueprintLibrary::ValueToNumber(const FMixpanelValue& Value, const double Fallback)
{
	return Value.ToNumber(Fallback);
}

bool UMixpanelBlueprintLibrary::ValueToBool(const FMixpanelValue& Value, const bool bFallback)
{
	return Value.ToBool(bFallback);
}
