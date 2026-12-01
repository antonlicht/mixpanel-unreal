#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MixpanelFlags.h"
#include "MixpanelValue.h"
#include "MixpanelBlueprintLibrary.generated.h"

UCLASS()
class MIXPANEL_API UMixpanelBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Tracks an event.
	 * @param EventName The name of the event to send
	 * @param Properties The string properties to include in this event
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "Properties", DisplayName = "Mixpanel Track Event"))
	static void TrackEvent(const UObject* WorldContextObject, const FString& EventName, const TMap<FString, FString>& Properties);

	/**
	 * Tracks an event with a single property.
	 * @param EventName The name of the event to send
	 * @param PropertyName The name of the property
	 * @param PropertyValue The value of the property
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Track Event With Property"))
	static void TrackEventWithProperty(const UObject* WorldContextObject, const FString& EventName, const FString& PropertyName, const FString& PropertyValue);

	/**
	 * Tracks an event with string, number, and boolean properties.
	 * @param EventName The name of the event to send
	 * @param StringProperties The string properties to include in this event
	 * @param NumberProperties The number properties to include in this event
	 * @param BoolProperties The boolean properties to include in this event
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "StringProperties,NumberProperties,BoolProperties", DisplayName = "Mixpanel Track Event (Typed)"))
	static void TrackEventTyped(const UObject* WorldContextObject, const FString& EventName, const TMap<FString, FString>& StringProperties, const TMap<FString, double>& NumberProperties, const TMap<FString, bool>& BoolProperties);

	/**
	 * Tracks an event with properties of any type, including lists.
	 * @param EventName The name of the event to send
	 * @param Properties The properties to include in this event
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "Properties", DisplayName = "Mixpanel Track Event (Values)"))
	static void TrackEventValues(const UObject* WorldContextObject, const FString& EventName, const TMap<FString, FMixpanelValue>& Properties);

	/** Flushes the queued data to Mixpanel. */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Flush"))
	static void Flush(const UObject* WorldContextObject);

	/**
	 * Links events to the given user. Call it on every launch, as early as possible.
	 * @param UserId A string uniquely identifying this user
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Identify"))
	static void Identify(const UObject* WorldContextObject, const FString& UserId);

	/** Signs the player out. Clears the user ID, the install ID, super properties, timed events, and feature flags. */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Reset"))
	static void Reset(const UObject* WorldContextObject);

	/** Returns the current distinct ID: the ID passed to Identify, or an anonymous ID. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Get Distinct Id"))
	static FString GetDistinctId(const UObject* WorldContextObject);

	/** Returns the anonymous ID of this install. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Get Install Id"))
	static FString GetInstallId(const UObject* WorldContextObject);

	/** Returns the ID passed to Identify. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Get User Id"))
	static FString GetUserId(const UObject* WorldContextObject);

	/**
	 * Registers a string as a super property and overwrites an existing one. The plugin sends it with every event until the game quits.
	 * @param Name The name of the property to register
	 * @param Value The value of the property to register
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Super Property"))
	static void SetSuperPropertyString(const UObject* WorldContextObject, const FString& Name, const FString& Value);

	/**
	 * Registers a number as a super property and overwrites an existing one. The plugin sends it with every event until the game quits.
	 * @param Name The name of the property to register
	 * @param Value The value of the property to register
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Super Property (Number)"))
	static void SetSuperPropertyNumber(const UObject* WorldContextObject, const FString& Name, double Value);

	/**
	 * Registers a boolean as a super property and overwrites an existing one. The plugin sends it with every event until the game quits.
	 * @param Name The name of the property to register
	 * @param bValue The value of the property to register
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Super Property (Bool)"))
	static void SetSuperPropertyBool(const UObject* WorldContextObject, const FString& Name, bool bValue);

	/**
	 * Registers a value of any type as a super property and overwrites an existing one. The plugin sends it with every event until the game quits.
	 * @param Name The name of the property to register
	 * @param Value The value of the property to register
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Super Property (Value)"))
	static void SetSuperPropertyValue(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Removes a single super property.
	 * @param Name The name of the property to remove
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Clear Super Property"))
	static void ClearSuperProperty(const UObject* WorldContextObject, const FString& Name);

	/** Clears all super properties. */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Clear Super Properties"))
	static void ClearSuperProperties(const UObject* WorldContextObject);

	/**
	 * Starts timing an event. The next Track of that event adds "$duration" in seconds.
	 * @param EventName The name of the event to time
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Time Event"))
	static void TimeEvent(const UObject* WorldContextObject, const FString& EventName);

	/**
	 * Clears the event timer for a single event.
	 * @param EventName The name of the event
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Clear Timed Event"))
	static void ClearTimedEvent(const UObject* WorldContextObject, const FString& EventName);

	/**
	 * Opts the player in or out. Opting out deletes unsent data and the install ID.
	 * @param bEnabled True to opt in, false to opt out
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Tracking Enabled"))
	static void SetTrackingEnabled(const UObject* WorldContextObject, bool bEnabled);

	/** Returns true if the player allows tracking. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Is Tracking Enabled"))
	static bool IsTrackingEnabled(const UObject* WorldContextObject);

	/** Returns true if the player has opted in or out before. Use it to ask for consent only once. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Has Tracking Choice"))
	static bool HasTrackingChoice(const UObject* WorldContextObject);

	/**
	 * Sets a property for this player and overwrites an existing one.
	 * @param Name The name of the property
	 * @param Value The value of the property
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Profile Property"))
	static void SetProfileProperty(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Works like Set Profile Property, but does not overwrite an existing property.
	 * @param Name The name of the property
	 * @param Value The value of the property
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Profile Property Once"))
	static void SetProfilePropertyOnce(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Increments a number property by the given amount. Use a negative amount to decrement it.
	 * @param Name The name of the property
	 * @param By The amount to increment by
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Increment Profile Property"))
	static void IncrementProfileProperty(const UObject* WorldContextObject, const FString& Name, double By = 1.0);

	/**
	 * Appends a value to a list property.
	 * @param Name The name of the list property
	 * @param Value The value to append
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Append to Profile List"))
	static void AppendToProfileList(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Adds missing values to a list property.
	 * @param Name The name of the list property
	 * @param Values The values to add
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Union Profile List"))
	static void UnionProfileList(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Values);

	/**
	 * Removes a value from a list property.
	 * @param Name The name of the list property
	 * @param Value The value to remove
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Remove from Profile List"))
	static void RemoveFromProfileList(const UObject* WorldContextObject, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Permanently removes a property from this player's profile.
	 * @param Name The name of the property to remove
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Unset Profile Property"))
	static void UnsetProfileProperty(const UObject* WorldContextObject, const FString& Name);

	/** Permanently deletes this player's profile. */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Profile", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Delete Profile"))
	static void DeleteProfile(const UObject* WorldContextObject);

	/**
	 * Sets the group this player belongs to.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Group"))
	static void SetGroup(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId);

	/**
	 * Adds this player to a group.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Add Group"))
	static void AddGroup(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId);

	/**
	 * Removes this player from a group.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Remove Group"))
	static void RemoveGroup(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId);

	/**
	 * Sets a property for a group and overwrites an existing one.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 * @param Name The name of the property
	 * @param Value The value of the property
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Group Property"))
	static void SetGroupProperty(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Works like Set Group Property, but does not overwrite an existing property.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 * @param Name The name of the property
	 * @param Value The value of the property
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Set Group Property Once"))
	static void SetGroupPropertyOnce(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Adds missing values to a list property of a group.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 * @param Name The name of the list property
	 * @param Values The values to add
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Union Group List"))
	static void UnionGroupList(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Values);

	/**
	 * Removes a value from a list property of a group.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 * @param Name The name of the list property
	 * @param Value The value to remove
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Remove from Group List"))
	static void RemoveFromGroupList(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name, const FMixpanelValue& Value);

	/**
	 * Permanently removes a property from a group's profile.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 * @param Name The name of the property to remove
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Unset Group Property"))
	static void UnsetGroupProperty(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId, const FString& Name);

	/**
	 * Permanently deletes a group's profile.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Groups", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Delete Group Profile"))
	static void DeleteGroupProfile(const UObject* WorldContextObject, const FString& GroupKey, const FString& GroupId);

	/** Returns true if feature flags are loaded and ready to use. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Are Flags Ready"))
	static bool AreFlagsReady(const UObject* WorldContextObject);

	/**
	 * Returns true if a boolean feature flag is on.
	 * @param FlagKey The key of the feature flag
	 * @param bFallback The value to use if the flag is not found, not ready, or not a boolean
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Is Flag Enabled"))
	static bool IsFlagEnabled(const UObject* WorldContextObject, const FString& FlagKey, bool bFallback = false);

	/**
	 * Gets the value of a feature flag as a string.
	 * @param FlagKey The key of the feature flag
	 * @param Fallback The value to use if the flag is not found or not ready
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Get Flag Value (String)"))
	static FString GetFlagValueString(const UObject* WorldContextObject, const FString& FlagKey, const FString& Fallback);

	/**
	 * Gets the value of a feature flag as a number.
	 * @param FlagKey The key of the feature flag
	 * @param Fallback The value to use if the flag is not found, not ready, or not a number
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Get Flag Value (Number)"))
	static double GetFlagValueNumber(const UObject* WorldContextObject, const FString& FlagKey, double Fallback = 0.0);

	/**
	 * Gets the full variant of a feature flag, including its metadata.
	 * @param FlagKey The key of the feature flag
	 * @param Fallback The variant to use if the flag is not found or not ready
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "Fallback", DisplayName = "Mixpanel Get Flag Variant"))
	static FMixpanelFlagVariant GetFlagVariant(const UObject* WorldContextObject, const FString& FlagKey, const FMixpanelFlagVariant& Fallback);

	/** Gets all loaded feature flag variants. */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Get All Flag Variants"))
	static TMap<FString, FMixpanelFlagVariant> GetAllFlagVariants(const UObject* WorldContextObject);

	/** Loads the feature flags from Mixpanel. */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", DisplayName = "Mixpanel Load Flags"))
	static void LoadFlags(const UObject* WorldContextObject);

	/**
	 * Sets the context for evaluating feature flags and replaces the previous one.
	 * @param AssignmentKeys The variant assignment keys, such as a group
	 * @param CustomProperties The custom properties that your flags target
	 */
	UFUNCTION(BlueprintCallable, Category = "Mixpanel|Feature Flags", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "AssignmentKeys,CustomProperties", DisplayName = "Mixpanel Set Flags Context"))
	static void SetFlagsContext(const UObject* WorldContextObject, const TMap<FString, FString>& AssignmentKeys, const TMap<FString, FMixpanelValue>& CustomProperties);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (String)"))
	static FMixpanelValue MakeValueFromString(const FString& Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Name)"))
	static FMixpanelValue MakeValueFromName(FName Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Float)"))
	static FMixpanelValue MakeValueFromFloat(double Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Integer)"))
	static FMixpanelValue MakeValueFromInt(int32 Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Integer64)"))
	static FMixpanelValue MakeValueFromInt64(int64 Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Byte)"))
	static FMixpanelValue MakeValueFromByte(uint8 Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Boolean)"))
	static FMixpanelValue MakeValueFromBool(bool Value);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (String Array)"))
	static FMixpanelValue MakeValueFromStrings(const TArray<FString>& Values);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Name Array)"))
	static FMixpanelValue MakeValueFromNames(const TArray<FName>& Values);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Float Array)"))
	static FMixpanelValue MakeValueFromFloats(const TArray<double>& Values);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Integer Array)"))
	static FMixpanelValue MakeValueFromInts(const TArray<int32>& Values);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Integer64 Array)"))
	static FMixpanelValue MakeValueFromInt64s(const TArray<int64>& Values);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Byte Array)"))
	static FMixpanelValue MakeValueFromBytes(const TArray<uint8>& Values);

	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (BlueprintAutocast, CompactNodeTitle = "->", DisplayName = "To Mixpanel Value (Boolean Array)"))
	static FMixpanelValue MakeValueFromBools(const TArray<bool>& Values);

	/** Converts a map to a Mixpanel Value. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (DisplayName = "To Mixpanel Value (Object)"))
	static FMixpanelValue MakeValueFromMap(const TMap<FString, FMixpanelValue>& Values);

	/** Converts a Mixpanel Value to a string. */
	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (DisplayName = "Mixpanel Value to String"))
	static FString ValueToString(const FMixpanelValue& Value);

	/**
	 * Converts a Mixpanel Value to a number.
	 * @param Fallback The value to use if it is not a number
	 */
	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (DisplayName = "Mixpanel Value to Number"))
	static double ValueToNumber(const FMixpanelValue& Value, double Fallback = 0.0);

	/**
	 * Converts a Mixpanel Value to a boolean.
	 * @param bFallback The value to use if it is not a boolean
	 */
	UFUNCTION(BlueprintPure, Category = "Mixpanel|Values", meta = (DisplayName = "Mixpanel Value to Boolean"))
	static bool ValueToBool(const FMixpanelValue& Value, bool bFallback = false);
};
