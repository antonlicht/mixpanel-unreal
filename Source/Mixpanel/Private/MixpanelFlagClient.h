#pragma once

#include "Internationalization/LocKeyFuncs.h"
#include "MixpanelChannel.h"
#include "MixpanelFlags.h"

class FMixpanelFlagClient : public FMixpanelFlags, public TSharedFromThis<FMixpanelFlagClient>
{
public:
	struct FConfig
	{
		bool bEnabled = false;
		FString Url;
		FString Token;
		FString FilePath;
		EMixpanelFlagLookup Lookup = EMixpanelFlagLookup::NetworkOnly;
		double StoredLifetimeSeconds = 0.0;
	};

	enum class EIdentity : uint8
	{
		None,
		Pending,
		Known
	};

	struct FHost
	{
		TFunction<EIdentity(FString& OutDistinctId, FString& OutDeviceId)> GetIdentity;
		TFunction<void(const TSharedRef<FJsonObject>& Properties)> TrackExposure;
		TFunction<void(bool bSuccess)> OnLoaded;
	};

	FMixpanelFlagClient(const FConfig& InConfig, const MixpanelHttp::FTransport& InTransport, const FHost& InHost);

	virtual bool AreReady() const override;
	virtual bool IsEnabled(const FString& FlagKey, bool bFallback) override;
	virtual FMixpanelFlagVariant GetVariant(const FString& FlagKey, const FMixpanelFlagVariant& Fallback) override;
	virtual TMap<FString, FMixpanelFlagVariant> GetAllVariants() const override;
	virtual void Load() override;
	virtual void SetContext(const TSharedPtr<FJsonObject>& InContext) override;

	void OnPlayerChanged();
	void Clear();

private:
	void Forget();
	void ReportLoaded(bool bSuccess);
	void Fetch();
	void OnReply(int32 Code, const FString& Content, const FString& DistinctId, const FDateTime& StartTime);
	void LoadStored(const FString& DistinctId);
	void Store(const FString& Content, const FString& DistinctId) const;
	void DeleteFile() const;
	bool IsStoredExpired() const;

	const FConfig Config;
	const MixpanelHttp::FTransport Transport;
	const FHost Host;
	TSharedPtr<FJsonObject> Context;

	using FVariants = TMap<FString, FMixpanelFlagVariant, FDefaultSetAllocator, FLocKeyMapFuncs<FMixpanelFlagVariant>>;
	static bool ParseVariants(const TSharedPtr<FJsonObject>& Answer, EMixpanelVariantSource Source, FVariants& OutVariants);

	FVariants Variants;
	bool bReady = false;
	int64 StoredAtMs = 0;
	FVariants Standby;
	int64 StandbyAtMs = 0;
	TSet<FString, FLocKeySetFuncs> Exposed;

	int32 Generation = 0;
	bool bFetching = false;
	bool bReportDue = false;
	bool bWarned = false;
	FDateTime FetchStartTime;
	FDateTime FetchCompleteTime;
};
