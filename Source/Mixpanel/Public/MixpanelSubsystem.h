#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Misc/DateTime.h"
#include "MixpanelFlags.h"
#include "MixpanelProfile.h"
#include "MixpanelValue.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MixpanelSubsystem.generated.h"

class FMixpanelChannel;
class FMixpanelFlagClient;
struct FMixpanelProperties;

DECLARE_LOG_CATEGORY_EXTERN(LogMixpanel, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMixpanelFlagsLoaded, bool, bSuccess);

/**
 * Core class for interacting with Mixpanel Analytics.
 *
 * Set your project token in Project Settings > Plugins > Mixpanel. Then track events with Track and update the
 * player's profile with GetPeople.
 *
 * 	if (UMixpanelSubsystem* Mixpanel = UMixpanelSubsystem::Get(this))
 * 	{
 * 		Mixpanel->Track(TEXT("level_started"));
 * 		Mixpanel->Identify(UserId);
 * 		Mixpanel->GetPeople().Set(TEXT("level"), 5);
 * 	}
 */
UCLASS(meta = (ShortToolTip = "Core class for interacting with Mixpanel Analytics."))
class MIXPANEL_API UMixpanelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UMixpanelSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * Tracks an event.
	 * @param EventName The name of the event to send
	 * @param Properties The properties to include in this event
	 */
	void Track(const FString& EventName, const TSharedPtr<FJsonObject>& Properties = nullptr);

	/**
	 * Tracks an event with a single property.
	 * @param EventName The name of the event to send
	 * @param PropertyName The name of the property
	 * @param PropertyValue The value of the property
	 */
	void Track(const FString& EventName, const TCHAR* PropertyName, const FMixpanelValue& PropertyValue);

	/** Flushes the queued data to Mixpanel. */
	void Flush();

	/**
	 * Links events to the given user. Call it on every launch, as early as possible.
	 * @param InUserId A string uniquely identifying this user
	 */
	void Identify(const FString& InUserId);

	/** Signs the player out. Clears the user ID, the install ID, super properties, timed events, and feature flags. */
	void Reset();

	/**
	 * Registers a super property and overwrites an existing one. The plugin sends it with every event until the game quits.
	 * @param Name The name of the property to register
	 * @param Value The value of the property to register
	 */
	void SetSuperProperty(const FString& Name, const FMixpanelValue& Value);

	/**
	 * Removes a single super property.
	 * @param Name The name of the property to remove
	 */
	void ClearSuperProperty(const FString& Name);

	/** Clears all super properties. */
	void ClearSuperProperties();

	/**
	 * Starts timing an event. The next Track of that event adds "$duration" in seconds.
	 * @param EventName The name of the event to time
	 */
	void TimeEvent(const FString& EventName);

	/**
	 * Clears the event timer for a single event.
	 * @param EventName The name of the event
	 */
	void ClearTimedEvent(const FString& EventName);

	/** Returns an object that updates the player's profile. */
	FMixpanelPeople GetPeople();

	/**
	 * Sets the group this player belongs to.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	void SetGroup(const FString& GroupKey, const FString& GroupId);

	/**
	 * Adds this player to a group.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	void AddGroup(const FString& GroupKey, const FString& GroupId);

	/**
	 * Removes this player from a group.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	void RemoveGroup(const FString& GroupKey, const FString& GroupId);

	/**
	 * Returns an object that updates a group's profile.
	 * @param GroupKey The group key from your Mixpanel project settings
	 * @param GroupId The ID of the group
	 */
	FMixpanelGroup GetGroup(const FString& GroupKey, const FString& GroupId);

	/** Returns an object that accesses feature flags. */
	FMixpanelFlags& GetFlags();

	/** Fires when feature flags load or fail to load. */
	UPROPERTY(BlueprintAssignable, Category = "Mixpanel")
	FMixpanelFlagsLoaded OnFlagsLoaded;

	/**
	 * Opts the player in or out. Opting out deletes unsent data and the install ID.
	 * @param bEnabled True to opt in, false to opt out
	 */
	void SetTrackingEnabled(bool bEnabled);

	/** Returns true if the player allows tracking. */
	bool IsTrackingEnabled() const { return bTrackingEnabled; }

	bool HasTrackingChoice() const { return bHasTrackingChoice; }
	static bool ReadTrackingChoice(bool& bOutEnabled);

	/** Returns the current distinct ID: the ID passed to Identify, or an anonymous ID. */
	FString GetDistinctId() const;

	const FString& GetInstallId() const { return InstallId; }
	const FString& GetUserId() const { return UserId; }

	static FString DetectSource();

private:
	friend FMixpanelProfile;

	bool IsEnabled() const;
	bool Tick(float DeltaSeconds);
	void ResetSessionClock();
	void StartSession();
	void TrackSessionEnd();
	void ForgetInstallId();
	void ForgetPlayer();
	static void DeleteStoredInstallId();
	void QueueEvent(const FString& EventName, const TSharedPtr<FJsonObject>& Properties, const FDateTime& Time);
	void UpdateProfile(const FString& GroupKey, const FString& GroupId, const TCHAR* Operator, const FMixpanelValue& Value);
	TArray<FString> GetGroupIds(const FString& GroupKey) const;
	void SetGroupIds(const FString& GroupKey, const TArray<FString>& GroupIds);
	void SetDefaultProperties();
	void CreateChannels(const FString& Host);
	static FString StoreId();
	static FString StoreSection();
	static FString FilePath(const TCHAR* FileName);
	static bool ReadStoredValue(const TCHAR* Key, FString& OutValue);
	static bool WriteStoredValue(const TCHAR* Key, const FString& Value);

	FString ProjectToken;
	FString InstallId;
	FString UserId;
	TSharedPtr<FMixpanelProperties> DefaultProperties;
	TSharedPtr<FMixpanelProperties> SuperProperties;
	TSharedPtr<FMixpanelProperties> TimedEvents;
	TSharedPtr<FMixpanelChannel> Events;
	TSharedPtr<FMixpanelChannel> People;
	TSharedPtr<FMixpanelChannel> Groups;
	TSharedPtr<FMixpanelFlagClient> Flags;
	double SessionStartSeconds = 0.0;
	FDateTime SessionStartTime;
	bool bTrackingEnabled = true;
	bool bHasTrackingChoice = false;
	bool bDedicatedServer = false;
	bool bAutomaticEvents = true;
	bool bSessionStarted = false;
	bool bHadSession = false;
	bool bShuttingDown = false;
	FTSTicker::FDelegateHandle TickHandle;
};
