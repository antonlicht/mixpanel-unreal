#include "MixpanelSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GeneralProjectSettings.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "MixpanelChannel.h"
#include "MixpanelFlagClient.h"
#include "MixpanelJson.h"
#include "MixpanelSettings.h"
#include "MixpanelThread.h"
#include "UnrealEngine.h"

DEFINE_LOG_CATEGORY(LogMixpanel);

static const TCHAR* GInstallIdKey = TEXT("InstallId");
static const TCHAR* GTrackingEnabledKey = TEXT("TrackingEnabled");
static const TCHAR* GFirstLaunchTrackedKey = TEXT("FirstLaunchTracked");

static const TCHAR* GLibraryName = TEXT("unreal");
static const FString GDevicePrefix = TEXT("$device:");

static TAutoConsoleVariable<int32> CVarMixpanelEnabled(
	TEXT("Mixpanel.Enabled"), -1,
	TEXT("Mixpanel analytics. -1=auto (on in packaged builds except dedicated servers, in the editor only when the plugin settings say so), 0=off, 1=on. The player's opt-out and Opt Out by Default always win."),
	ECVF_Default);

bool MixpanelThread::IsGameThread(const TCHAR* Function)
{
	if (IsInGameThread())
	{
		return true;
	}
	UE_LOG(LogMixpanel, Error, TEXT("%s was ignored because it was not called from the game thread."), Function);
	ensureMsgf(false, TEXT("Mixpanel was called from another thread than the game thread."));
	return false;
}

static FString GetReadableOsVersion()
{
#if PLATFORM_WINDOWS
	FString Label, SubLabel, Readable;
	FPlatformMisc::GetOSVersions(Label, SubLabel);
	return Label.Split(TEXT(" ["), &Readable, nullptr) ? Readable : Label;
#else
	return FPlatformMisc::GetOSVersion();
#endif
}

static FString GetLibraryVersion()
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("Mixpanel"));
	return Plugin.IsValid() ? Plugin->GetDescriptor().VersionName : FString();
}

static bool GetDeviceModel(FString& OutManufacturer, FString& OutModel)
{
#if PLATFORM_ANDROID
	OutManufacturer = FPlatformMisc::GetDeviceMake();
	OutModel = FPlatformMisc::GetDeviceModel();
#elif PLATFORM_IOS
	OutManufacturer = TEXT("Apple");
	OutModel = FPlatformMisc::GetCPUBrand();
#else
	if (FPlatformMisc::GetEnvironmentVariable(TEXT("SteamDeck")) == TEXT("1"))
	{
		OutManufacturer = TEXT("Valve");
		OutModel = TEXT("Steam Deck");
	}
#endif
	return !OutModel.IsEmpty();
}

static bool IsSameId(const FString& A, const FString& B)
{
	return A.Equals(B, ESearchCase::CaseSensitive);
}

UMixpanelSubsystem* UMixpanelSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UMixpanelSubsystem>() : nullptr;
}

void UMixpanelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UMixpanelSettings* Settings = GetDefault<UMixpanelSettings>();
	bDedicatedServer = GetGameInstance()->IsDedicatedServerInstance();
	bAutomaticEvents = Settings->bTrackAutomaticEvents;
	bTrackingEnabled = !Settings->bOptOutByDefault;
	bHasTrackingChoice = ReadTrackingChoice(bTrackingEnabled);
	ReadStoredValue(GInstallIdKey, InstallId);
	SuperProperties = MakeShared<FMixpanelProperties>();
	TimedEvents = MakeShared<FMixpanelProperties>();
	SetDefaultProperties();

	FString Host = Settings->ApiHost.TrimStartAndEnd();
	while (Host.RemoveFromEnd(TEXT("/")))
	{
	}
	const bool bHostUsable = Host.StartsWith(TEXT("https://")) || Host.StartsWith(TEXT("http://"));
	ProjectToken = Settings->ProjectToken.TrimStartAndEnd();
	bool bDevelopmentToken = false;
#if !UE_BUILD_SHIPPING
	if (const FString Token = Settings->DevelopmentProjectToken.TrimStartAndEnd(); !Token.IsEmpty())
	{
		ProjectToken = Token;
		bDevelopmentToken = true;
	}
#endif
	if (ProjectToken.IsEmpty())
	{
		UE_LOG(LogMixpanel, Warning, TEXT("No project token set (Project Settings > Plugins > Mixpanel); analytics are off."));
	}
	else if (!bHostUsable)
	{
		UE_LOG(LogMixpanel, Warning, TEXT("Api Host is \"%s\", not an address like https://api.mixpanel.com (an ini file needs quotes around it); analytics are off."), *Settings->ApiHost);
		ProjectToken.Empty();
	}
	CreateChannels(Host);
	if (bHasTrackingChoice && !bTrackingEnabled)
	{
		ForgetPlayer();
	}
	ResetSessionClock();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UMixpanelSubsystem::Tick), 1.f);

	UE_LOG(LogMixpanel, Display, TEXT("Mixpanel analytics %s (source %s, install id %s, host %s%s%s%s)."),
	       IsEnabled() ? TEXT("on") : TEXT("off"), *DetectSource(),
	       InstallId.IsEmpty() ? TEXT("not created yet") : *InstallId, *Host,
	       bDevelopmentToken ? TEXT(", development token") : TEXT(""),
	       bTrackingEnabled ? TEXT("") : bHasTrackingChoice ? TEXT(", player opted out") : TEXT(", opted out by default"),
	       bDedicatedServer ? TEXT(", dedicated server") : TEXT(""));
	UE_LOG(LogMixpanel, Verbose, TEXT("Settings store %s / %s, pending events file %s"), *StoreId(), *StoreSection(), *FilePath(TEXT("mixpanel-pending.json")));
}

void UMixpanelSubsystem::CreateChannels(const FString& Host)
{
	const UMixpanelSettings* Settings = GetDefault<UMixpanelSettings>();
	const MixpanelHttp::FTransport Transport = MixpanelHttp::FTransport::Engine();
	const FString Query = FString::Printf(TEXT("?ip=%d&verbose=1"), Settings->bGeolocateByIp ? 1 : 0);

	FMixpanelChannel::FConfig Config;
	Config.Noun = TEXT("events");
	Config.Url = Host + TEXT("/track") + Query;
	Config.FilePath = FilePath(TEXT("mixpanel-pending.json"));
	Config.bPostOnShutdown = true;
	Events = MakeShared<FMixpanelChannel>(Config, Transport);

	Config.bPostOnShutdown = false;
	Config.Noun = TEXT("profile updates");
	Config.Url = Host + TEXT("/engage") + Query;
	Config.FilePath = FilePath(TEXT("mixpanel-pending-profiles.json"));
	People = MakeShared<FMixpanelChannel>(Config, Transport);

	Config.Noun = TEXT("group updates");
	Config.Url = Host + TEXT("/groups") + Query;
	Config.FilePath = FilePath(TEXT("mixpanel-pending-groups.json"));
	Groups = MakeShared<FMixpanelChannel>(Config, Transport);

	FMixpanelFlagClient::FConfig FlagConfig;
	FlagConfig.bEnabled = Settings->bUseFeatureFlags;
	FlagConfig.Url = FString::Printf(TEXT("%s/flags/?token=%s&mp_lib=%s&$lib_version=%s"), *Host, *FGenericPlatformHttp::UrlEncode(ProjectToken), GLibraryName,
	                                 *FGenericPlatformHttp::UrlEncode(GetLibraryVersion()));
	FlagConfig.Token = ProjectToken;
	FlagConfig.FilePath = FilePath(TEXT("mixpanel-flags.json"));
	FlagConfig.Lookup = Settings->FlagLookup;
	FlagConfig.StoredLifetimeSeconds = Settings->StoredFlagsLifetimeHours * 3600.0;
	FMixpanelFlagClient::FHost FlagHost;
	FlagHost.GetIdentity = [WeakThis = MakeWeakObjectPtr(this)](FString& OutDistinctId, FString& OutDeviceId)
	{
		const UMixpanelSubsystem* This = WeakThis.Get();
		if (!This || This->bShuttingDown || !This->IsEnabled())
		{
			return FMixpanelFlagClient::EIdentity::None;
		}
		OutDistinctId = This->GetDistinctId();
		OutDeviceId = This->InstallId;
		return This->bSessionStarted ? FMixpanelFlagClient::EIdentity::Known : FMixpanelFlagClient::EIdentity::Pending;
	};
	FlagHost.TrackExposure = [WeakThis = MakeWeakObjectPtr(this)](const TSharedRef<FJsonObject>& Properties)
	{
		if (UMixpanelSubsystem* This = WeakThis.Get())
		{
			This->Track(TEXT("$experiment_started"), Properties);
		}
	};
	FlagHost.OnLoaded = [WeakThis = MakeWeakObjectPtr(this)](const bool bSuccess)
	{
		const UMixpanelSubsystem* This = WeakThis.Get();
		if (This && !This->bShuttingDown)
		{
			This->OnFlagsLoaded.Broadcast(bSuccess);
		}
	};
	Flags = MakeShared<FMixpanelFlagClient>(FlagConfig, Transport, FlagHost);
}

void UMixpanelSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);

	bShuttingDown = true;
	if (bSessionStarted || !bHadSession)
	{
		TrackSessionEnd();
	}
	for (const TSharedPtr<FMixpanelChannel>& Channel : {Events, People, Groups})
	{
		Channel->Shutdown(bTrackingEnabled);
	}

	Super::Deinitialize();
}

bool UMixpanelSubsystem::IsEnabled() const
{
	if (!bTrackingEnabled)
	{
		return false;
	}
	if (ProjectToken.IsEmpty() || IsRunningCommandlet())
	{
		return false;
	}
	const int32 Override = CVarMixpanelEnabled.GetValueOnGameThread();
	if (Override >= 0)
	{
		return Override != 0;
	}
	if (bDedicatedServer)
	{
		return false;
	}
#if WITH_EDITOR
	return GetDefault<UMixpanelSettings>()->bTrackInEditor;
#else
	return true;
#endif
}

FString UMixpanelSubsystem::DetectSource()
{
	FString Override;
	if (FParse::Value(FCommandLine::Get(), TEXT("MixpanelSource="), Override) && !Override.IsEmpty())
	{
		return Override;
	}
#if WITH_EDITOR
	return TEXT("editor");
#else
	const bool bSteam = !FPlatformMisc::GetEnvironmentVariable(TEXT("SteamAppId")).IsEmpty()
		|| !FPlatformMisc::GetEnvironmentVariable(TEXT("SteamGameId")).IsEmpty();
	return bSteam ? TEXT("steam") : TEXT("standalone");
#endif
}

void UMixpanelSubsystem::SetDefaultProperties()
{
	DefaultProperties = MakeShared<FMixpanelProperties>();
	DefaultProperties->Set(TEXT("source"), DetectSource());
	DefaultProperties->Set(TEXT("$os"), FString(FPlatformProperties::IniPlatformName()));
	DefaultProperties->Set(TEXT("$os_version"), GetReadableOsVersion());
	if (FString Manufacturer, Model; GetDeviceModel(Manufacturer, Model))
	{
		DefaultProperties->Set(TEXT("$manufacturer"), Manufacturer);
		DefaultProperties->Set(TEXT("$model"), Model);
	}
	if (GSystemResolution.ResX > 0 && GSystemResolution.ResY > 0)
	{
		DefaultProperties->Set(TEXT("$screen_width"), GSystemResolution.ResX);
		DefaultProperties->Set(TEXT("$screen_height"), GSystemResolution.ResY);
	}
	if (const FString& Version = GetDefault<UGeneralProjectSettings>()->ProjectVersion; !Version.IsEmpty())
	{
		DefaultProperties->Set(TEXT("$app_version_string"), Version);
	}
	DefaultProperties->Set(TEXT("mp_lib"), FString(GLibraryName));
	DefaultProperties->Set(TEXT("$lib_version"), GetLibraryVersion());
}

void UMixpanelSubsystem::Track(const FString& EventName, const TSharedPtr<FJsonObject>& Properties)
{
	if (!MixpanelThread::IsGameThread(TEXT("Track")) || EventName.IsEmpty() || !IsEnabled())
	{
		return;
	}
	if (!bSessionStarted)
	{
		StartSession();
	}
	QueueEvent(EventName, Properties, FDateTime::UtcNow());
}

void UMixpanelSubsystem::Track(const FString& EventName, const TCHAR* PropertyName, const FMixpanelValue& PropertyValue)
{
	const TSharedRef<FJsonObject> Properties = MakeShared<FJsonObject>();
	if (PropertyValue.IsSet())
	{
		Properties->SetField(PropertyName, PropertyValue.GetJson());
	}
	Track(EventName, Properties);
}

void UMixpanelSubsystem::QueueEvent(const FString& EventName, const TSharedPtr<FJsonObject>& Properties, const FDateTime& Time)
{
	FMixpanelProperties Props = Properties.IsValid() ? MixpanelJson::CopyProperties(*Properties) : FMixpanelProperties();
	if (const TSharedPtr<FJsonValue> TimerStart = TimedEvents->Find(EventName))
	{
		Props.Set(TEXT("$duration"), FMath::RoundToDouble((FPlatformTime::Seconds() - TimerStart->AsNumber()) * 100.0) / 100.0);
		TimedEvents->Remove(EventName);
	}
	Props.Fill(*SuperProperties);
	Props.Fill(*DefaultProperties);
	Props.Set(TEXT("token"), ProjectToken);
	Props.Set(TEXT("distinct_id"), GetDistinctId());
	Props.Set(TEXT("$device_id"), InstallId);
	if (!UserId.IsEmpty())
	{
		Props.Set(TEXT("$user_id"), UserId);
	}
	else
	{
		Props.Remove(TEXT("$user_id"));
	}
	Props.Set(TEXT("$insert_id"), FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower));
	Props.Set(TEXT("time"), static_cast<double>(Time.ToUnixTimestamp()));

	FMixpanelRecord Record;
	Record.Json = FString::Printf(TEXT("{\"event\":%s,\"properties\":%s}"), *MixpanelJson::ToText(MakeShared<FJsonValueString>(EventName)), *MixpanelJson::ToText(Props));
	Events->Add(MoveTemp(Record), EventName);
}

void UMixpanelSubsystem::UpdateProfile(const FString& GroupKey, const FString& GroupId, const TCHAR* Operator, const FMixpanelValue& Value)
{
	if (!MixpanelThread::IsGameThread(TEXT("GetPeople or GetGroup")) || !IsEnabled())
	{
		return;
	}
	const TSharedPtr<FJsonValue> Copy = MixpanelJson::Copy(Operator, Value.GetJson());
	if (!Copy.IsValid() || (Copy->Type == EJson::Object && Copy->AsObject()->Values.IsEmpty()))
	{
		return;
	}
	if (!bSessionStarted)
	{
		StartSession();
	}
	const bool bGroup = !GroupKey.IsEmpty();
	const TSharedRef<FJsonObject> Update = MakeShared<FJsonObject>();
	Update->SetStringField(TEXT("$token"), ProjectToken);
	if (bGroup)
	{
		Update->SetStringField(TEXT("$group_key"), GroupKey);
		Update->SetStringField(TEXT("$group_id"), GroupId);
	}
	else
	{
		Update->SetStringField(TEXT("$distinct_id"), GetDistinctId());
	}
	Update->SetField(Operator, Copy);
	(bGroup ? Groups : People)->Add(FMixpanelRecord::FromJson(MixpanelJson::ToText(Update)),
	                               FString::Printf(TEXT("%s of %s"), Operator, bGroup ? *GroupKey : TEXT("the player's profile")));
}

void UMixpanelSubsystem::Flush()
{
	if (MixpanelThread::IsGameThread(TEXT("Flush")))
	{
		for (const TSharedPtr<FMixpanelChannel>& Channel : {Events, People, Groups})
		{
			Channel->Flush();
		}
	}
}

void UMixpanelSubsystem::Identify(const FString& InUserId)
{
	if (!MixpanelThread::IsGameThread(TEXT("Identify")) || InUserId.IsEmpty() || IsSameId(InUserId, UserId))
	{
		return;
	}
	if (InUserId.StartsWith(GDevicePrefix, ESearchCase::CaseSensitive))
	{
		UE_LOG(LogMixpanel, Warning, TEXT("Identify is for user ids, not for the id of an anonymous player; ignored."));
		return;
	}
	UserId = InUserId;
	UE_LOG(LogMixpanel, Display, TEXT("Identified as user %s (install id %s)."), *UserId, InstallId.IsEmpty() ? TEXT("not created yet") : *InstallId);
	if (bSessionStarted)
	{
		Flags->OnPlayerChanged();
	}
}

void UMixpanelSubsystem::Reset()
{
	if (!MixpanelThread::IsGameThread(TEXT("Reset")))
	{
		return;
	}
	const bool bForgetId = IsEnabled() || bHadSession || !bTrackingEnabled;
	if (bShuttingDown)
	{
		if (bForgetId && !InstallId.IsEmpty())
		{
			DeleteStoredInstallId();
		}
		Flags->Clear();
		return;
	}
	if (bSessionStarted)
	{
		TrackSessionEnd();
	}
	UserId.Reset();
	SuperProperties->Fields.Reset();
	TimedEvents->Fields.Reset();
	if (bForgetId)
	{
		ForgetInstallId();
	}
	bSessionStarted = false;
	ResetSessionClock();
	UE_LOG(LogMixpanel, Display, TEXT("Reset: the next events belong to a new player."));
	Flags->Clear();
}

void UMixpanelSubsystem::SetSuperProperty(const FString& Name, const FMixpanelValue& Value)
{
	if (!MixpanelThread::IsGameThread(TEXT("SetSuperProperty")) || Name.IsEmpty() || !Value.IsSet())
	{
		return;
	}
	if (const TSharedPtr<FJsonValue> Copy = MixpanelJson::Copy(Name, Value.GetJson()))
	{
		SuperProperties->Set(Name, Copy);
	}
}

void UMixpanelSubsystem::ClearSuperProperty(const FString& Name)
{
	if (MixpanelThread::IsGameThread(TEXT("ClearSuperProperty")))
	{
		SuperProperties->Remove(Name);
	}
}

void UMixpanelSubsystem::ClearSuperProperties()
{
	if (MixpanelThread::IsGameThread(TEXT("ClearSuperProperties")))
	{
		SuperProperties->Fields.Reset();
	}
}

void UMixpanelSubsystem::TimeEvent(const FString& EventName)
{
	if (MixpanelThread::IsGameThread(TEXT("TimeEvent")) && !EventName.IsEmpty() && IsEnabled())
	{
		TimedEvents->Set(EventName, FPlatformTime::Seconds());
	}
}

void UMixpanelSubsystem::ClearTimedEvent(const FString& EventName)
{
	if (MixpanelThread::IsGameThread(TEXT("ClearTimedEvent")))
	{
		TimedEvents->Remove(EventName);
	}
}

FMixpanelPeople UMixpanelSubsystem::GetPeople()
{
	return FMixpanelPeople(this);
}

FMixpanelGroup UMixpanelSubsystem::GetGroup(const FString& GroupKey, const FString& GroupId)
{
	const bool bValid = !GroupKey.IsEmpty() && !GroupId.IsEmpty();
	if (!bValid)
	{
		UE_LOG(LogMixpanel, Warning, TEXT("A group needs a key and an id; the update of the group profile is ignored."));
	}
	return FMixpanelGroup(bValid ? this : nullptr, GroupKey, GroupId);
}

TArray<FString> UMixpanelSubsystem::GetGroupIds(const FString& GroupKey) const
{
	TArray<FString> GroupIds;
	const TSharedPtr<FJsonValue> Value = SuperProperties->Find(GroupKey);
	if (Value.IsValid() && Value->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& GroupId : Value->AsArray())
		{
			GroupIds.Add(GroupId->AsString());
		}
	}
	else if (Value.IsValid())
	{
		GroupIds.Add(Value->AsString());
	}
	return GroupIds;
}

void UMixpanelSubsystem::SetGroupIds(const FString& GroupKey, const TArray<FString>& GroupIds)
{
	if (GroupIds.IsEmpty())
	{
		ClearSuperProperty(GroupKey);
	}
	else
	{
		SetSuperProperty(GroupKey, GroupIds);
	}
}

void UMixpanelSubsystem::SetGroup(const FString& GroupKey, const FString& GroupId)
{
	if (!GroupId.IsEmpty())
	{
		SetGroupIds(GroupKey, {GroupId});
	}
}

void UMixpanelSubsystem::AddGroup(const FString& GroupKey, const FString& GroupId)
{
	if (!MixpanelThread::IsGameThread(TEXT("AddGroup")) || GroupId.IsEmpty())
	{
		return;
	}
	TArray<FString> GroupIds = GetGroupIds(GroupKey);
	if (!GroupIds.ContainsByPredicate([&GroupId](const FString& Other) { return IsSameId(Other, GroupId); }))
	{
		GroupIds.Add(GroupId);
	}
	SetGroupIds(GroupKey, GroupIds);
}

void UMixpanelSubsystem::RemoveGroup(const FString& GroupKey, const FString& GroupId)
{
	if (!MixpanelThread::IsGameThread(TEXT("RemoveGroup")))
	{
		return;
	}
	TArray<FString> GroupIds = GetGroupIds(GroupKey);
	if (GroupIds.RemoveAll([&GroupId](const FString& Other) { return IsSameId(Other, GroupId); }) > 0)
	{
		SetGroupIds(GroupKey, GroupIds);
	}
}

FMixpanelFlags& UMixpanelSubsystem::GetFlags()
{
	return *Flags;
}

void UMixpanelSubsystem::SetTrackingEnabled(const bool bEnabled)
{
	if (!MixpanelThread::IsGameThread(TEXT("SetTrackingEnabled")) || (bHasTrackingChoice && bEnabled == bTrackingEnabled))
	{
		return;
	}
	const bool bChanged = bEnabled != bTrackingEnabled;
	bTrackingEnabled = bEnabled;
	bHasTrackingChoice = true;
	WriteStoredValue(GTrackingEnabledKey, FString(bEnabled ? TEXT("1") : TEXT("0")));
	if (!bChanged && bEnabled)
	{
		return;
	}
	bSessionStarted = false;
	ResetSessionClock();
	if (bEnabled)
	{
		UE_LOG(LogMixpanel, Display, TEXT("Player opted in to analytics."));
		return;
	}
	UE_LOG(LogMixpanel, Display, TEXT("Player opted out of analytics; %d pending events discarded, install id forgotten."), Events->NumWaiting());
	ForgetPlayer();
}

void UMixpanelSubsystem::ForgetPlayer()
{
	for (const TSharedPtr<FMixpanelChannel>& Channel : {Events, People, Groups})
	{
		Channel->Discard();
	}
	TimedEvents->Fields.Reset();
	ForgetInstallId();
	Flags->Clear();
}

void UMixpanelSubsystem::ForgetInstallId()
{
	if (!InstallId.IsEmpty())
	{
		DeleteStoredInstallId();
		InstallId.Reset();
	}
}

void UMixpanelSubsystem::DeleteStoredInstallId()
{
	WriteStoredValue(GFirstLaunchTrackedKey, TEXT("1"));
	if (!FPlatformMisc::DeleteStoredValue(StoreId(), StoreSection(), GInstallIdKey))
	{
		UE_LOG(LogMixpanel, Warning, TEXT("Could not delete %s from the platform store (%s / %s)."), GInstallIdKey, *StoreId(), *StoreSection());
	}
}

FString UMixpanelSubsystem::GetDistinctId() const
{
	if (!UserId.IsEmpty())
	{
		return UserId;
	}
	return InstallId.IsEmpty() ? FString() : GDevicePrefix + InstallId;
}

void UMixpanelSubsystem::ResetSessionClock()
{
	SessionStartSeconds = FPlatformTime::Seconds();
	SessionStartTime = FDateTime::UtcNow();
}

void UMixpanelSubsystem::StartSession()
{
	bSessionStarted = true;
	bHadSession = true;
	for (const TSharedPtr<FMixpanelChannel>& Channel : {Events, People, Groups})
	{
		Channel->Load();
	}
	// Generate a unique id for this install if there is none.
	if (InstallId.IsEmpty() && !ReadStoredValue(GInstallIdKey, InstallId))
	{
		InstallId = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
		WriteStoredValue(GInstallIdKey, InstallId);
		FString Tracked;
		if (bAutomaticEvents && !ReadStoredValue(GFirstLaunchTrackedKey, Tracked))
		{
			QueueEvent(TEXT("first_launch"), nullptr, SessionStartTime);
		}
	}
	if (bAutomaticEvents)
	{
		QueueEvent(TEXT("session_start"), nullptr, SessionStartTime);
	}
	Flags->OnPlayerChanged();
}

void UMixpanelSubsystem::TrackSessionEnd()
{
	if (bAutomaticEvents)
	{
		const TSharedRef<FJsonObject> Properties = MakeShared<FJsonObject>();
		Properties->SetNumberField(TEXT("duration_seconds"), FMath::RoundToDouble(FPlatformTime::Seconds() - SessionStartSeconds));
		Track(TEXT("session_end"), Properties);
	}
}

bool UMixpanelSubsystem::Tick(float)
{
	if (!bSessionStarted)
	{
		if (IsEnabled())
		{
			StartSession();
		}
		else
		{
			ResetSessionClock();
		}
	}
	for (const TSharedPtr<FMixpanelChannel>& Channel : {Events, People, Groups})
	{
		Channel->Tick(bTrackingEnabled);
	}
	return true;
}

bool UMixpanelSubsystem::ReadTrackingChoice(bool& bOutEnabled)
{
	FString Choice;
	if (!ReadStoredValue(GTrackingEnabledKey, Choice))
	{
		return false;
	}
	bOutEnabled = Choice.ToBool();
	return true;
}

FString UMixpanelSubsystem::StoreId()
{
	FString Id = GetDefault<UMixpanelSettings>()->StoreId.TrimStartAndEnd();
	if (Id.IsEmpty())
	{
		Id = GetDefault<UGeneralProjectSettings>()->CompanyName.TrimStartAndEnd();
	}
	return Id.IsEmpty() ? FString(FApp::GetProjectName()) : Id;
}

FString UMixpanelSubsystem::StoreSection()
{
	return FString(FApp::GetProjectName()) / TEXT("Mixpanel");
}

FString UMixpanelSubsystem::FilePath(const TCHAR* FileName)
{
	return FPaths::Combine(FPlatformProcess::UserSettingsDir(), FPaths::MakeValidFileName(StoreId()), FApp::GetProjectName(), FileName);
}

bool UMixpanelSubsystem::ReadStoredValue(const TCHAR* Key, FString& OutValue)
{
	return FPlatformMisc::GetStoredValue(StoreId(), StoreSection(), Key, OutValue) && !OutValue.IsEmpty();
}

bool UMixpanelSubsystem::WriteStoredValue(const TCHAR* Key, const FString& Value)
{
	if (!FPlatformMisc::SetStoredValue(StoreId(), StoreSection(), Key, Value))
	{
		UE_LOG(LogMixpanel, Warning, TEXT("Could not store %s in the platform store (%s / %s)."), Key, *StoreId(), *StoreSection());
		return false;
	}
	return true;
}
