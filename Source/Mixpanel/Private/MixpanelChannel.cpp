#include "MixpanelChannel.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Internationalization/LocKeyFuncs.h"
#include "Misc/FileHelper.h"
#include "MixpanelJson.h"
#include "MixpanelSubsystem.h"

static constexpr int32 GMaxRecordsPerRequest = 50;
static constexpr int32 GMaxRequestLength = 2000000;
static constexpr int32 GMaxRecordBytes = 1000000;
static constexpr int32 GMaxQueued = 500;
static constexpr double GFlushIntervalSeconds = 10.0;
static constexpr double GMaxRetryIntervalSeconds = 300.0;
static constexpr int32 GMaxFailedBatchAnswers = 10;
static constexpr float GRequestTimeoutSeconds = 15.f;

enum class EPostResult : uint8
{
	Accepted,
	Rejected,
	Undelivered
};

static EPostResult ClassifyReply(const int32 Code, const FString& Content)
{
	if (Code >= 400 && Code < 500 && Code != 408 && Code != 429)
	{
		return EPostResult::Rejected;
	}
	if (Code == 200)
	{
		const TSharedPtr<FJsonObject> Reply = MixpanelJson::ParseObject(Content);
		if (Reply.IsValid() && Reply->HasTypedField<EJson::Number>(TEXT("status")))
		{
			const double Status = Reply->GetNumberField(TEXT("status"));
			if (Status == 1.0 || Status == 0.0)
			{
				return Status == 1.0 ? EPostResult::Accepted : EPostResult::Rejected;
			}
		}
		const FString Plain = Content.TrimStartAndEnd();
		if (Plain == TEXT("1") || Plain == TEXT("0"))
		{
			return Plain == TEXT("1") ? EPostResult::Accepted : EPostResult::Rejected;
		}
	}
	return EPostResult::Undelivered;
}

static FString JoinRecords(const TArray<FMixpanelRecord>& Records)
{
	FString Body = TEXT("[");
	for (int32 Index = 0; Index < Records.Num(); ++Index)
	{
		if (Index > 0)
		{
			Body += TEXT(",");
		}
		Body += Records[Index].Json;
	}
	Body += TEXT("]");
	return Body;
}

FMixpanelRecord FMixpanelRecord::FromJson(const FString& Json)
{
	FMixpanelRecord Record;
	Record.Json = Json;
	if (const TSharedPtr<FJsonObject> Object = MixpanelJson::ParseObject(Json))
	{
		Record.bRepeatable = !Object->HasField(TEXT("$add")) && !Object->HasField(TEXT("$append"));
		Record.bDeletesProfile = Object->HasField(TEXT("$delete"));
		for (const TCHAR* Field : {TEXT("$distinct_id"), TEXT("$group_key"), TEXT("$group_id")})
		{
			FString Value;
			Object->TryGetStringField(Field, Value);
			Record.Profile += Value + TEXT("\n");
		}
	}
	return Record;
}

MixpanelHttp::FTransport MixpanelHttp::FTransport::Engine()
{
	const auto Send = [](const FString& Verb, const FString& Url, const FString& Body, const FString& Authorization, FReply Reply)
	{
		const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
		Request->SetURL(Url);
		Request->SetVerb(Verb);
		Request->SetHeader(TEXT("Accept"), TEXT("text/plain, application/json"));
		if (!Body.IsEmpty())
		{
			Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			Request->SetContentAsString(Body);
		}
		if (!Authorization.IsEmpty())
		{
			Request->SetHeader(TEXT("Authorization"), Authorization);
		}
		Request->SetTimeout(GRequestTimeoutSeconds);
		Request->OnProcessRequestComplete().BindLambda(
			[Reply = MoveTemp(Reply)](FHttpRequestPtr, const FHttpResponsePtr Response, const bool bConnectedSuccessfully)
			{
				const bool bAnswered = bConnectedSuccessfully && Response.IsValid();
				Reply(bAnswered ? Response->GetResponseCode() : 0, bAnswered ? Response->GetContentAsString() : FString());
			});
		Request->ProcessRequest();
	};

	FTransport Transport;
	Transport.Post = [Send](const FString& Url, const FString& Body, FReply Reply)
	{
		Send(TEXT("POST"), Url, Body, FString(), MoveTemp(Reply));
	};
	Transport.Get = [Send](const FString& Url, const FString& Authorization, FReply Reply)
	{
		Send(TEXT("GET"), Url, FString(), Authorization, MoveTemp(Reply));
	};
	Transport.Now = []() { return FPlatformTime::Seconds(); };
	return Transport;
}

FMixpanelChannel::FMixpanelChannel(const FConfig& InConfig, const MixpanelHttp::FTransport& InTransport)
	: Config(InConfig)
	, Transport(InTransport)
	, LastPostSeconds(InTransport.Now())
	, RetryJitter(static_cast<int32>(FPlatformTime::Cycles()))
{
}

void FMixpanelChannel::Add(FMixpanelRecord Record, const FString& Label)
{
	if (Record.Json.Len() >= GMaxRecordBytes / 3 && FTCHARToUTF8(*Record.Json).Length() >= GMaxRecordBytes)
	{
		UE_LOG(LogMixpanel, Warning, TEXT("Left out %s: larger than 1 MB, which Mixpanel does not accept."), *Label);
		return;
	}
	Queue.Add(MoveTemp(Record));
	DropOldest();
	bDirty = true;
	UE_LOG(LogMixpanel, Verbose, TEXT("Queued %s (%d waiting)"), *Label, Queue.Num());
	if (bShuttingDown)
	{
		Save();
	}
	else if (Queue.Num() >= GMaxRecordsPerRequest)
	{
		Post();
	}
}

void FMixpanelChannel::DropOldest()
{
	const int32 Excess = FMath::Min(Queue.Num() + InFlight.Num() - GMaxQueued, Queue.Num());
	if (Excess <= 0)
	{
		return;
	}
	Queue.RemoveAt(0, Excess);
	if (!bWarnedFull)
	{
		bWarnedFull = true;
		UE_LOG(LogMixpanel, Warning, TEXT("%d %s are waiting; from now on the oldest are dropped."), GMaxQueued, *Config.Noun);
	}
}

void FMixpanelChannel::Tick(const bool bMaySave)
{
	if (Transport.Now() - LastPostSeconds >= GFlushIntervalSeconds)
	{
		Post();
	}
	if (bDirty && bMaySave)
	{
		Save();
	}
}

void FMixpanelChannel::Flush()
{
	if (!bShuttingDown)
	{
		FlushRemaining = Queue.Num();
		Post();
	}
}

void FMixpanelChannel::Post()
{
	if (bRequestInFlight || Queue.IsEmpty() || (!bShuttingDown && Transport.Now() < NextAttemptSeconds))
	{
		return;
	}
	int32 Count = 1;
	int32 Length = Queue[0].Json.Len();
	while (Count < FMath::Min(Queue.Num(), GMaxRecordsPerRequest) && Length + Queue[Count].Json.Len() <= GMaxRequestLength)
	{
		Length += Queue[Count++].Json.Len();
	}
	InFlight = TArray<FMixpanelRecord>(Queue.GetData(), Count);
	Queue.RemoveAt(0, Count);
	FlushRemaining -= FMath::Min(FlushRemaining, Count);
	const FString Body = JoinRecords(InFlight);

	bRequestInFlight = true;
	LastPostSeconds = Transport.Now();
	UE_LOG(LogMixpanel, Verbose, TEXT("Posting %d %s"), Count, *Config.Noun);
	UE_LOG(LogMixpanel, VeryVerbose, TEXT("%s"), *Body);
	Transport.Post(Config.Url, Body, [WeakThis = AsWeak()](const int32 Code, const FString& Content)
	{
		if (const TSharedPtr<FMixpanelChannel> This = WeakThis.Pin())
		{
			This->OnReply(Code, Content);
		}
	});
}

void FMixpanelChannel::OnReply(const int32 Code, const FString& Content)
{
	bRequestInFlight = false;
	if (bShuttingDown)
	{
		UE_LOG(LogMixpanel, Verbose, TEXT("Shutdown post %s."), Code != 0 ? TEXT("completed") : TEXT("did not complete"));
		return;
	}
	const TArray<FMixpanelRecord> Batch = MoveTemp(InFlight);
	InFlight.Reset();
	bDirty = true;

	const EPostResult Result = ClassifyReply(Code, Content);
	if (Result != EPostResult::Accepted)
	{
		FlushRemaining = 0;
	}
	// Network error, server error or timeout: keep the batch and back off.
	if (Result == EPostResult::Undelivered)
	{
		++ConsecutiveFailures;
		const double Delay = FMath::Min(GFlushIntervalSeconds * static_cast<double>(1 << FMath::Min(ConsecutiveFailures, 5)), GMaxRetryIntervalSeconds);
		NextAttemptSeconds = Transport.Now() + Delay * RetryJitter.FRandRange(0.5f, 1.f);

		FailedBatchAnswers = Code == 500 || Code == 200 ? FailedBatchAnswers + 1 : 0;
		if (FailedBatchAnswers >= GMaxFailedBatchAnswers)
		{
			FailedBatchAnswers = 0;
			UE_LOG(LogMixpanel, Warning, TEXT("Dropped %d %s that could not be delivered in %d attempts (HTTP %d)."), Batch.Num(), *Config.Noun, GMaxFailedBatchAnswers, Code);
			return;
		}
		Queue.Insert(Batch, 0);
		DropOldest();
		if (Code == 0)
		{
			UE_LOG(LogMixpanel, Log, TEXT("Mixpanel not reachable, keeping %d %s for retry."), Queue.Num(), *Config.Noun);
		}
		else
		{
			UE_LOG(LogMixpanel, Log, TEXT("Mixpanel did not take the %s (HTTP %d), keeping %d for retry."), *Config.Noun, Code, Queue.Num());
		}
		return;
	}

	ConsecutiveFailures = 0;
	FailedBatchAnswers = 0;
	NextAttemptSeconds = 0.0;
	if (Result == EPostResult::Rejected)
	{
		UE_LOG(LogMixpanel, Warning, TEXT("Mixpanel rejected %d %s (HTTP %d): %s"), Batch.Num(), *Config.Noun, Code, *Content);
		return;
	}
	// Delivered: move on to the next batch.
	UE_LOG(LogMixpanel, Verbose, TEXT("Mixpanel received a batch of %d %s."), Batch.Num(), *Config.Noun);
	if (FlushRemaining > 0 || Queue.Num() >= GMaxRecordsPerRequest)
	{
		Post();
	}
}

void FMixpanelChannel::Discard()
{
	Load();
	const auto IsNoDeletion = [](const FMixpanelRecord& Record) { return !Record.bDeletesProfile; };
	Queue.RemoveAll(IsNoDeletion);
	InFlight.RemoveAll(IsNoDeletion);
	FailedBatchAnswers = 0;
	bDirty = false;
	bOwnsFile = false;
	DeleteFiles();
	if (bShuttingDown)
	{
		Queue.Insert(InFlight, 0);
		InFlight.Reset();
		bRequestInFlight = false;
	}
	FlushRemaining = Queue.Num();
	Post();
}

void FMixpanelChannel::Shutdown(const bool bKeep)
{
	bShuttingDown = true;
	if (Config.bPostOnShutdown || !bKeep)
	{
		TArray<FMixpanelRecord> Stale = MoveTemp(InFlight);
		InFlight.Reset();
		bRequestInFlight = false;
		Post();
		InFlight.Append(Stale);
	}
	else if (bRequestInFlight && ConsecutiveFailures == 0)
	{
		TSet<FString, FLocKeySetFuncs> Incremented;
		for (int32 Index = InFlight.Num() - 1; Index >= 0; --Index)
		{
			if (!InFlight[Index].bRepeatable)
			{
				Incremented.Add(InFlight[Index].Profile);
			}
			if (Incremented.Contains(InFlight[Index].Profile))
			{
				InFlight.RemoveAt(Index);
			}
		}
	}
	if (bKeep)
	{
		Save();
	}
}

void FMixpanelChannel::Load()
{
	if (bLoaded)
	{
		return;
	}
	bLoaded = true;
	TArray<FString> Objects;
	for (const FString& Path : {Config.FilePath, TempPath()})
	{
		FString Text;
		if (FFileHelper::LoadFileToString(Text, *Path, FFileHelper::EHashOptions::None, FILEREAD_Silent) && MixpanelJson::SplitList(Text, Objects))
		{
			break;
		}
	}
	if (Objects.IsEmpty())
	{
		DeleteFiles();
		return;
	}
	if (Objects.Num() > GMaxQueued)
	{
		Objects.RemoveAt(0, Objects.Num() - GMaxQueued);
	}
	TArray<FMixpanelRecord> Records;
	for (const FString& Object : Objects)
	{
		Records.Add(FMixpanelRecord::FromJson(Object));
	}
	Queue.Insert(Records, 0);
	bOwnsFile = true;
	bDirty = true;
	UE_LOG(LogMixpanel, Display, TEXT("Restored %d %s left over from the previous run."), Records.Num(), *Config.Noun);
}

void FMixpanelChannel::Save()
{
	bDirty = false;
	TArray<FMixpanelRecord> Pending = InFlight;
	Pending.Append(Queue);
	if (Pending.IsEmpty())
	{
		if (bOwnsFile)
		{
			bOwnsFile = false;
			DeleteFiles();
		}
		return;
	}
	bOwnsFile = true;
	if (!FFileHelper::SaveStringToFile(JoinRecords(Pending), *TempPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
		|| !IFileManager::Get().Move(*Config.FilePath, *TempPath(), true, true, false, true))
	{
		UE_LOG(LogMixpanel, Log, TEXT("Could not write %s; %d waiting %s stay in memory only."), *Config.FilePath, Pending.Num(), *Config.Noun);
	}
}

void FMixpanelChannel::DeleteFiles() const
{
	for (const FString& Path : {Config.FilePath, TempPath()})
	{
		IFileManager::Get().Delete(*Path, false, true, true);
	}
}
