#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "MixpanelValue.h"
#include "MixpanelFlags.generated.h"

class FJsonObject;

/** Where feature flag variants come from. */
UENUM()
enum class EMixpanelFlagLookup : uint8
{
	/** Variants always come from Mixpanel. */
	NetworkOnly,
	/** Variants come from Mixpanel. If that fails, the plugin uses stored variants. */
	NetworkFirst,
	/** The plugin uses stored variants until Mixpanel answers. */
	StoredFirst
};

/** Where a feature flag variant came from. */
UENUM(BlueprintType)
enum class EMixpanelVariantSource : uint8
{
	/** The variant is the given fallback. */
	Fallback,
	/** The variant came from Mixpanel. */
	Network,
	/** The variant came from the device. */
	Stored
};

/** A feature flag variant with its metadata. */
USTRUCT(BlueprintType)
struct MIXPANEL_API FMixpanelFlagVariant
{
	GENERATED_BODY()

	/** The key of the variant. */
	UPROPERTY(BlueprintReadWrite, Category = "Mixpanel")
	FString Key;

	/** The value of the variant. */
	UPROPERTY(BlueprintReadWrite, Category = "Mixpanel")
	FMixpanelValue Value;

	/** Where the variant came from. */
	UPROPERTY(BlueprintReadOnly, Category = "Mixpanel")
	EMixpanelVariantSource Source = EMixpanelVariantSource::Fallback;

	/** The experiment ID if this flag is part of an experiment. */
	UPROPERTY(BlueprintReadOnly, Category = "Mixpanel")
	FString ExperimentId;

	/** Whether the experiment is currently active. */
	TOptional<bool> bExperimentActive;

	/** Whether the current player is a QA tester. */
	TOptional<bool> bQaTester;
};

/** Core class for using Mixpanel feature flags. */
class MIXPANEL_API FMixpanelFlags
{
public:
	virtual ~FMixpanelFlags() = default;

	/** Returns true if feature flags are loaded and ready to use. */
	virtual bool AreReady() const = 0;

	/**
	 * Returns true if a boolean feature flag is on.
	 * @param FlagKey The key of the feature flag
	 * @param bFallback The value to use if the flag is not found, not ready, or not a boolean
	 */
	virtual bool IsEnabled(const FString& FlagKey, bool bFallback = false) = 0;

	/**
	 * Gets the full variant of a feature flag, including its metadata.
	 * @param FlagKey The key of the feature flag
	 * @param Fallback The variant to use if the flag is not found or not ready
	 */
	virtual FMixpanelFlagVariant GetVariant(const FString& FlagKey, const FMixpanelFlagVariant& Fallback = FMixpanelFlagVariant()) = 0;

	/**
	 * Gets just the value of a feature flag.
	 * @param FlagKey The key of the feature flag
	 * @param Fallback The value to use if the flag is not found or not ready
	 */
	FMixpanelValue GetValue(const FString& FlagKey, const FMixpanelValue& Fallback);

	double GetNumber(const FString& FlagKey, double Fallback = 0.0);

	FString GetString(const FString& FlagKey, const FString& Fallback = FString());

	/** Gets all loaded feature flag variants. */
	virtual TMap<FString, FMixpanelFlagVariant> GetAllVariants() const = 0;

	/** Loads the feature flags from Mixpanel. */
	virtual void Load() = 0;

	/**
	 * Sets the context for evaluating feature flags and replaces the previous one.
	 * @param Context The context properties
	 */
	virtual void SetContext(const TSharedPtr<FJsonObject>& Context) = 0;
};
