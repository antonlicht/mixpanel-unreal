#pragma once

#include "CoreMinimal.h"
#include "MixpanelValue.h"
#include "UObject/WeakObjectPtrTemplates.h"

class FJsonObject;
class UMixpanelSubsystem;

class MIXPANEL_API FMixpanelProfile
{
public:
	/**
	 * Sets a property and overwrites an existing one.
	 * @param Name The name of the property
	 * @param Value The value of the property
	 */
	void Set(const FString& Name, const FMixpanelValue& Value) const;

	/**
	 * Sets several properties at once.
	 * @param Properties The properties to set
	 */
	void Set(const TSharedPtr<FJsonObject>& Properties) const;

	/**
	 * Works like Set, but does not overwrite an existing property.
	 * @param Name The name of the property
	 * @param Value The value of the property
	 */
	void SetOnce(const FString& Name, const FMixpanelValue& Value) const;

	/**
	 * Works like Set, but does not overwrite existing properties.
	 * @param Properties The properties to set
	 */
	void SetOnce(const TSharedPtr<FJsonObject>& Properties) const;

	/**
	 * Adds missing values to a list property.
	 * @param Name The name of the list property
	 * @param Values The values to add
	 */
	void Union(const FString& Name, const FMixpanelValue& Values) const;

	/**
	 * Removes a value from a list property.
	 * @param Name The name of the list property
	 * @param Value The value to remove
	 */
	void Remove(const FString& Name, const FMixpanelValue& Value) const;

	/**
	 * Permanently removes a property from the profile.
	 * @param Name The name of the property to remove
	 */
	void Unset(const FString& Name) const;

	/** Permanently deletes the profile. */
	void Delete() const;

protected:
	FMixpanelProfile(UMixpanelSubsystem* InSubsystem, const FString& InGroupKey, const FString& InGroupId);

	void Update(const TCHAR* Operator, const FString& Name, const FMixpanelValue& Value) const;
	void Update(const TCHAR* Operator, const TSharedPtr<FJsonObject>& Properties) const;

private:
	TWeakObjectPtr<UMixpanelSubsystem> Subsystem;
	FString GroupKey;
	FString GroupId;
};

/** Core class for using Mixpanel user profiles. If your game identifies players, call Identify first. */
class MIXPANEL_API FMixpanelPeople : public FMixpanelProfile
{
public:
	/**
	 * Increments a number property by the given amount. Use a negative amount to decrement it.
	 * @param Name The name of the property
	 * @param By The amount to increment by
	 */
	void Increment(const FString& Name, double By = 1.0) const;

	/**
	 * Appends a value to a list property.
	 * @param Name The name of the list property
	 * @param Value The value to append
	 */
	void Append(const FString& Name, const FMixpanelValue& Value) const;

private:
	friend UMixpanelSubsystem;
	explicit FMixpanelPeople(UMixpanelSubsystem* InSubsystem);
};

/** Core class for using Mixpanel group profiles. */
class MIXPANEL_API FMixpanelGroup : public FMixpanelProfile
{
private:
	friend UMixpanelSubsystem;
	FMixpanelGroup(UMixpanelSubsystem* InSubsystem, const FString& InGroupKey, const FString& InGroupId);
};
