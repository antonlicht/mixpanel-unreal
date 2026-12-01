#include "MixpanelFlagClient.h"

#include "HAL/FileManager.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "MixpanelJson.h"
#include "MixpanelSubsystem.h"
#include "MixpanelThread.h"

static int64 ToUnixMs(const FDateTime& Time)
{
	return Time.ToUnixTimestamp() * 1000 + Time.GetMillisecond();
}

static FString EncodeForUrl(const FString& Text)
{
	const FTCHARToUTF8 Utf8(*Text);
	const uint8* Bytes = reinterpret_cast<const uint8*>(Utf8.Get());
	FString Encoded;
	for (int32 Index = 0; Index < Utf8.Length(); ++Index)
	{
		const uint8 Byte = Bytes[Index];
		const bool bPlain = (Byte >= '0' && Byte <= '9') || (Byte >= 'A' && Byte <= 'Z') || (Byte >= 'a' && Byte <= 'z')
			|| Byte == '-' || Byte == '_' || Byte == '.' || Byte == '~';
		if (bPlain)
		{
			Encoded.AppendChar(static_cast<TCHAR>(Byte));
		}
		else
		{
			Encoded.Appendf(TEXT("%%%02X"), Byte);
		}
	}
	return Encoded;
}

bool FMixpanelFlagClient::ParseVariants(const TSharedPtr<FJsonObject>& Answer, const EMixpanelVariantSource Source, FVariants& OutVariants)
{
	const TSharedPtr<FJsonObject>* Flags = nullptr;
	if (!Answer.IsValid() || !Answer->TryGetObjectField(TEXT("flags"), Flags))
	{
		return false;
	}
	for (const auto& Field : (*Flags)->Values)
	{
		const TSharedPtr<FJsonObject>* Flag = nullptr;
		if (!Field.Value.IsValid() || !Field.Value->TryGetObject(Flag))
		{
			continue;
		}
		FMixpanelFlagVariant& Variant = OutVariants.Add(FString(*Field.Key));
		Variant.Source = Source;
		(*Flag)->TryGetStringField(TEXT("variant_key"), Variant.Key);
		Variant.Value = (*Flag)->TryGetField(TEXT("variant_value"));
		(*Flag)->TryGetStringField(TEXT("experiment_id"), Variant.ExperimentId);
		bool bValue = false;
		if ((*Flag)->TryGetBoolField(TEXT("is_experiment_active"), bValue))
		{
			Variant.bExperimentActive = bValue;
		}
		if ((*Flag)->TryGetBoolField(TEXT("is_qa_tester"), bValue))
		{
			Variant.bQaTester = bValue;
		}
	}
	return true;
}

FMixpanelValue FMixpanelFlags::GetValue(const FString& FlagKey, const FMixpanelValue& Fallback)
{
	FMixpanelFlagVariant FallbackVariant;
	FallbackVariant.Value = Fallback;
	return GetVariant(FlagKey, FallbackVariant).Value;
}

double FMixpanelFlags::GetNumber(const FString& FlagKey, const double Fallback)
{
	return GetValue(FlagKey, Fallback).ToNumber(Fallback);
}

FString FMixpanelFlags::GetString(const FString& FlagKey, const FString& Fallback)
{
	return GetValue(FlagKey, Fallback).ToString();
}

FMixpanelFlagClient::FMixpanelFlagClient(const FConfig& InConfig, const MixpanelHttp::FTransport& InTransport, const FHost& InHost)
	: Config(InConfig)
	, Transport(InTransport)
	, Host(InHost)
{
}

bool FMixpanelFlagClient::AreReady() const
{
	return MixpanelThread::IsGameThread(TEXT("a feature flag function")) && bReady && !IsStoredExpired();
}

bool FMixpanelFlagClient::IsStoredExpired() const
{
	return StoredAtMs != 0 && ToUnixMs(FDateTime::UtcNow()) - StoredAtMs >= Config.StoredLifetimeSeconds * 1000.0;
}

bool FMixpanelFlagClient::IsEnabled(const FString& FlagKey, const bool bFallback)
{
	return GetValue(FlagKey, bFallback).ToBool(bFallback);
}

FMixpanelFlagVariant FMixpanelFlagClient::GetVariant(const FString& FlagKey, const FMixpanelFlagVariant& Fallback)
{
	const FMixpanelFlagVariant* Found = AreReady() ? Variants.Find(FlagKey) : nullptr;
	if (!Found)
	{
		FMixpanelFlagVariant Result = Fallback;
		Result.Source = EMixpanelVariantSource::Fallback;
		return Result;
	}
	const FMixpanelFlagVariant Variant = *Found;
	bool bAlreadyExposed = false;
	Exposed.Add(FlagKey, &bAlreadyExposed);
	if (!bAlreadyExposed)
	{
		const TSharedRef<FJsonObject> Properties = MakeShared<FJsonObject>();
		Properties->SetStringField(TEXT("Experiment name"), FlagKey);
		Properties->SetStringField(TEXT("Variant name"), Variant.Key);
		Properties->SetStringField(TEXT("$experiment_type"), TEXT("feature_flag"));
		if (!Variant.ExperimentId.IsEmpty())
		{
			Properties->SetStringField(TEXT("$experiment_id"), Variant.ExperimentId);
		}
		if (Variant.bExperimentActive.IsSet())
		{
			Properties->SetBoolField(TEXT("$is_experiment_active"), Variant.bExperimentActive.GetValue());
		}
		if (Variant.bQaTester.IsSet())
		{
			Properties->SetBoolField(TEXT("$is_qa_tester"), Variant.bQaTester.GetValue());
		}
		if (Variant.Source == EMixpanelVariantSource::Stored)
		{
			Properties->SetStringField(TEXT("$variant_source"), TEXT("persistence"));
			Properties->SetNumberField(TEXT("$persisted_at_in_ms"), static_cast<double>(StoredAtMs));
			Properties->SetNumberField(TEXT("$ttl_in_ms"), Config.StoredLifetimeSeconds * 1000.0);
		}
		else
		{
			Properties->SetStringField(TEXT("$variant_source"), TEXT("network"));
			Properties->SetStringField(TEXT("Variant fetch start time"), FetchStartTime.ToIso8601());
			Properties->SetStringField(TEXT("Variant fetch complete time"), FetchCompleteTime.ToIso8601());
			Properties->SetNumberField(TEXT("Variant fetch latency (ms)"), FMath::RoundToDouble((FetchCompleteTime - FetchStartTime).GetTotalMilliseconds()));
		}
		Host.TrackExposure(Properties);
	}
	return Variant;
}

TMap<FString, FMixpanelFlagVariant> FMixpanelFlagClient::GetAllVariants() const
{
	TMap<FString, FMixpanelFlagVariant> Result;
	if (AreReady())
	{
		for (const TPair<FString, FMixpanelFlagVariant>& Variant : Variants)
		{
			Result.Add(Variant.Key, Variant.Value);
		}
	}
	return Result;
}

void FMixpanelFlagClient::Load()
{
	if (MixpanelThread::IsGameThread(TEXT("GetFlags().Load")) && !bFetching)
	{
		Fetch();
	}
}

void FMixpanelFlagClient::SetContext(const TSharedPtr<FJsonObject>& InContext)
{
	if (MixpanelThread::IsGameThread(TEXT("GetFlags().SetContext")))
	{
		Context = InContext.IsValid() ? MixpanelJson::Copy(*InContext).ToSharedPtr() : nullptr;
		Fetch();
	}
}

void FMixpanelFlagClient::OnPlayerChanged()
{
	if (!Config.bEnabled)
	{
		DeleteFile();
		return;
	}
	Forget();
	FString DistinctId, DeviceId;
	if (Host.GetIdentity(DistinctId, DeviceId) == EIdentity::Known)
	{
		LoadStored(DistinctId);
		Fetch();
	}
}

void FMixpanelFlagClient::Clear()
{
	Forget();
	DeleteFile();
	if (bReportDue)
	{
		ReportLoaded(false);
	}
}

void FMixpanelFlagClient::ReportLoaded(const bool bSuccess)
{
	bReportDue = false;
	Host.OnLoaded(bSuccess);
}

void FMixpanelFlagClient::Forget()
{
	++Generation;
	bFetching = false;
	bReady = false;
	Variants.Reset();
	StoredAtMs = 0;
	Standby.Reset();
	StandbyAtMs = 0;
	Exposed.Reset();
}

void FMixpanelFlagClient::Fetch()
{
	FString DistinctId, DeviceId;
	const EIdentity Identity = Config.bEnabled ? Host.GetIdentity(DistinctId, DeviceId) : EIdentity::None;
	if (Identity == EIdentity::None)
	{
		ReportLoaded(false);
		return;
	}
	bReportDue = true;
	if (Identity == EIdentity::Pending)
	{
		return;
	}
	const TSharedRef<FJsonObject> FullContext = Context.IsValid() ? MixpanelJson::Copy(*Context) : MakeShared<FJsonObject>();
	FullContext->SetStringField(TEXT("distinct_id"), DistinctId);
	FullContext->SetStringField(TEXT("device_id"), DeviceId);
	const FString Url = Config.Url + TEXT("&context=") + EncodeForUrl(MixpanelJson::ToText(FullContext));

	++Generation;
	bFetching = true;
	UE_LOG(LogMixpanel, Verbose, TEXT("Loading feature flags"));
	Transport.Get(Url, TEXT("Basic ") + FBase64::Encode(Config.Token + TEXT(":")),
		[WeakThis = AsWeak(), RequestGeneration = Generation, DistinctId, StartTime = FDateTime::UtcNow()](const int32 Code, const FString& Content)
		{
			const TSharedPtr<FMixpanelFlagClient> This = WeakThis.Pin();
			if (This.IsValid() && This->Generation == RequestGeneration)
			{
				This->OnReply(Code, Content, DistinctId, StartTime);
			}
		});
}

void FMixpanelFlagClient::OnReply(const int32 Code, const FString& Content, const FString& DistinctId, const FDateTime& StartTime)
{
	bFetching = false;
	FVariants Loaded;
	if (Code != 200 || !ParseVariants(MixpanelJson::ParseObject(Content), EMixpanelVariantSource::Network, Loaded))
	{
		if (!bReady && StandbyAtMs != 0)
		{
			Variants = MoveTemp(Standby);
			StoredAtMs = StandbyAtMs;
			StandbyAtMs = 0;
			bReady = true;
		}
		if (!bWarned)
		{
			bWarned = true;
			UE_LOG(LogMixpanel, Warning, TEXT("Could not load the feature flags (HTTP %d)%s. %s"), Code,
			       Code == 401 ? TEXT(": check the project token, that Api Host is the region of the project, and that the project has a feature flag") : TEXT(""), *Content.Left(200));
		}
		ReportLoaded(false);
		return;
	}
	FetchStartTime = StartTime;
	FetchCompleteTime = FDateTime::UtcNow();
	Variants = MoveTemp(Loaded);
	bReady = true;
	StoredAtMs = 0;
	Standby.Reset();
	StandbyAtMs = 0;
	Exposed.Reset();
	UE_LOG(LogMixpanel, Verbose, TEXT("Loaded %d feature flags."), Variants.Num());
	if (Config.Lookup != EMixpanelFlagLookup::NetworkOnly)
	{
		Store(Content, DistinctId);
	}
	ReportLoaded(true);
}

void FMixpanelFlagClient::LoadStored(const FString& DistinctId)
{
	if (Config.Lookup == EMixpanelFlagLookup::NetworkOnly)
	{
		DeleteFile();
		return;
	}
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Config.FilePath, FFileHelper::EHashOptions::None, FILEREAD_Silent))
	{
		return;
	}
	const TSharedPtr<FJsonObject> File = MixpanelJson::ParseObject(Text);
	const TSharedPtr<FJsonObject>* Answer = nullptr;
	FString FileDistinctId, FileToken;
	int64 FileTime = 0;
	if (!File.IsValid() || !File->TryGetStringField(TEXT("distinct_id"), FileDistinctId) || !FileDistinctId.Equals(DistinctId, ESearchCase::CaseSensitive)
		|| !File->TryGetStringField(TEXT("token"), FileToken) || FileToken != Config.Token
		|| !File->TryGetNumberField(TEXT("stored_at_ms"), FileTime) || !File->TryGetObjectField(TEXT("answer"), Answer))
	{
		return;
	}
	FVariants Stored;
	if (FileTime <= 0 || !ParseVariants(*Answer, EMixpanelVariantSource::Stored, Stored))
	{
		return;
	}
	if (Config.Lookup == EMixpanelFlagLookup::StoredFirst)
	{
		Variants = MoveTemp(Stored);
		StoredAtMs = FileTime;
		bReady = true;
	}
	else
	{
		Standby = MoveTemp(Stored);
		StandbyAtMs = FileTime;
	}
}

void FMixpanelFlagClient::DeleteFile() const
{
	IFileManager::Get().Delete(*Config.FilePath, false, true, true);
}

void FMixpanelFlagClient::Store(const FString& Content, const FString& DistinctId) const
{
	const TSharedRef<FJsonObject> File = MakeShared<FJsonObject>();
	File->SetStringField(TEXT("token"), Config.Token);
	File->SetStringField(TEXT("distinct_id"), DistinctId);
	File->SetNumberField(TEXT("stored_at_ms"), static_cast<double>(ToUnixMs(FDateTime::UtcNow())));
	File->SetObjectField(TEXT("answer"), MixpanelJson::ParseObject(Content));
	if (!FFileHelper::SaveStringToFile(MixpanelJson::ToText(File), *Config.FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogMixpanel, Log, TEXT("Could not write %s."), *Config.FilePath);
	}
}
