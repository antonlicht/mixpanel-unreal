#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MixpanelFlags.h"
#include "MixpanelSettings.generated.h"

UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Mixpanel"))
class MIXPANEL_API UMixpanelSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	/** The token of the Mixpanel project. */
	UPROPERTY(config, EditAnywhere, Category = "Project")
	FString ProjectToken;

	/** The token for the editor and all builds except Shipping. Use it to keep test data separate. */
	UPROPERTY(config, EditAnywhere, Category = "Project")
	FString DevelopmentProjectToken;

	/**
	 * The API host. It must match the data residency of your project:
	 * https://api.mixpanel.com (US), https://api-eu.mixpanel.com (EU), or https://api-in.mixpanel.com (India).
	 */
	UPROPERTY(config, EditAnywhere, Category = "Project")
	FString ApiHost = TEXT("https://api.mixpanel.com");

	/** If true, the plugin also tracks in the editor. */
	UPROPERTY(config, EditAnywhere, Category = "Tracking")
	bool bTrackInEditor = false;

	/** If true, the plugin tracks first_launch, session_start, and session_end. */
	UPROPERTY(config, EditAnywhere, Category = "Tracking")
	bool bTrackAutomaticEvents = true;

	/** If true, the plugin tracks only players who opt in. */
	UPROPERTY(config, EditAnywhere, Category = "Tracking")
	bool bOptOutByDefault = false;

	/** If true, Mixpanel uses the player's IP address for geolocation. */
	UPROPERTY(config, EditAnywhere, Category = "Tracking")
	bool bGeolocateByIp = false;

	/** If true, the plugin loads feature flags. */
	UPROPERTY(config, EditAnywhere, Category = "Feature Flags")
	bool bUseFeatureFlags = false;

	/** Where feature flag variants come from. */
	UPROPERTY(config, EditAnywhere, Category = "Feature Flags", meta = (EditCondition = "bUseFeatureFlags"))
	EMixpanelFlagLookup FlagLookup = EMixpanelFlagLookup::NetworkOnly;

	/** How long stored feature flag variants stay valid. */
	UPROPERTY(config, EditAnywhere, Category = "Feature Flags", meta = (EditCondition = "bUseFeatureFlags && FlagLookup != EMixpanelFlagLookup::NetworkOnly", ClampMin = "0", Units = "Hours"))
	float StoredFlagsLifetimeHours = 24.f;

	/** The name for data stored on the device. Defaults to the Company Name. Do not change it after release. */
	UPROPERTY(config, EditAnywhere, Category = "Storage")
	FString StoreId;
};
