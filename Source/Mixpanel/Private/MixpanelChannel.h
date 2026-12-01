#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

struct FMixpanelRecord
{
	FString Json;
	bool bRepeatable = true;
	bool bDeletesProfile = false;
	FString Profile;

	static FMixpanelRecord FromJson(const FString& Json);
};

namespace MixpanelHttp
{
	using FReply = TFunction<void(int32 Code, const FString& Content)>;

	struct FTransport
	{
		TFunction<void(const FString& Url, const FString& Body, FReply Reply)> Post;
		TFunction<void(const FString& Url, const FString& Authorization, FReply Reply)> Get;
		TFunction<double()> Now;

		static FTransport Engine();
	};
}

class FMixpanelChannel : public TSharedFromThis<FMixpanelChannel>
{
public:
	struct FConfig
	{
		FString Url;
		FString FilePath;
		FString Noun;
		bool bPostOnShutdown = false;
	};

	FMixpanelChannel(const FConfig& InConfig, const MixpanelHttp::FTransport& InTransport);

	void Add(FMixpanelRecord Record, const FString& Label);
	void Tick(bool bMaySave);
	void Flush();
	void Load();
	void Discard();
	void Shutdown(bool bKeep);
	void Save();

	int32 NumWaiting() const { return Queue.Num(); }

private:
	void Post();
	void OnReply(int32 Code, const FString& Content);
	void DropOldest();
	void DeleteFiles() const;
	FString TempPath() const { return Config.FilePath + TEXT(".tmp"); }

	const FConfig Config;
	const MixpanelHttp::FTransport Transport;
	TArray<FMixpanelRecord> Queue;
	TArray<FMixpanelRecord> InFlight;
	double LastPostSeconds = 0.0;
	double NextAttemptSeconds = 0.0;
	FRandomStream RetryJitter;
	int32 ConsecutiveFailures = 0;
	int32 FlushRemaining = 0;
	int32 FailedBatchAnswers = 0;
	bool bRequestInFlight = false;
	bool bLoaded = false;
	bool bOwnsFile = false;
	bool bDirty = false;
	bool bWarnedFull = false;
	bool bShuttingDown = false;
};
