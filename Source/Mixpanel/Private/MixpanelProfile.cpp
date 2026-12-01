#include "MixpanelProfile.h"

#include "MixpanelSubsystem.h"

FMixpanelProfile::FMixpanelProfile(UMixpanelSubsystem* InSubsystem, const FString& InGroupKey, const FString& InGroupId)
	: Subsystem(InSubsystem)
	, GroupKey(InGroupKey)
	, GroupId(InGroupId)
{
}

void FMixpanelProfile::Set(const FString& Name, const FMixpanelValue& Value) const
{
	Update(TEXT("$set"), Name, Value);
}

void FMixpanelProfile::Set(const TSharedPtr<FJsonObject>& Properties) const
{
	Update(TEXT("$set"), Properties);
}

void FMixpanelProfile::SetOnce(const FString& Name, const FMixpanelValue& Value) const
{
	Update(TEXT("$set_once"), Name, Value);
}

void FMixpanelProfile::SetOnce(const TSharedPtr<FJsonObject>& Properties) const
{
	Update(TEXT("$set_once"), Properties);
}

void FMixpanelProfile::Union(const FString& Name, const FMixpanelValue& Values) const
{
	if (!Values.IsSet() || Values.GetJson()->Type == EJson::Array)
	{
		Update(TEXT("$union"), Name, Values);
	}
	else
	{
		Update(TEXT("$union"), Name, TArray<FMixpanelValue>{Values});
	}
}

void FMixpanelProfile::Remove(const FString& Name, const FMixpanelValue& Value) const
{
	Update(TEXT("$remove"), Name, Value);
}

void FMixpanelProfile::Unset(const FString& Name) const
{
	UMixpanelSubsystem* Mixpanel = Subsystem.Get();
	if (Mixpanel && !Name.IsEmpty())
	{
		Mixpanel->UpdateProfile(GroupKey, GroupId, TEXT("$unset"), TArray<FString>{Name});
	}
}

void FMixpanelProfile::Delete() const
{
	if (UMixpanelSubsystem* Mixpanel = Subsystem.Get())
	{
		Mixpanel->UpdateProfile(GroupKey, GroupId, TEXT("$delete"), TEXT(""));
	}
}

void FMixpanelProfile::Update(const TCHAR* Operator, const FString& Name, const FMixpanelValue& Value) const
{
	if (Name.IsEmpty() || !Value.IsSet())
	{
		return;
	}
	const TSharedRef<FJsonObject> Properties = MakeShared<FJsonObject>();
	Properties->SetField(Name, Value.GetJson());
	Update(Operator, Properties);
}

void FMixpanelProfile::Update(const TCHAR* Operator, const TSharedPtr<FJsonObject>& Properties) const
{
	UMixpanelSubsystem* Mixpanel = Subsystem.Get();
	if (Mixpanel && Properties.IsValid())
	{
		Mixpanel->UpdateProfile(GroupKey, GroupId, Operator, Properties);
	}
}

FMixpanelPeople::FMixpanelPeople(UMixpanelSubsystem* InSubsystem)
	: FMixpanelProfile(InSubsystem, FString(), FString())
{
}

FMixpanelGroup::FMixpanelGroup(UMixpanelSubsystem* InSubsystem, const FString& InGroupKey, const FString& InGroupId)
	: FMixpanelProfile(InSubsystem, InGroupKey, InGroupId)
{
}

void FMixpanelPeople::Increment(const FString& Name, const double By) const
{
	Update(TEXT("$add"), Name, By);
}

void FMixpanelPeople::Append(const FString& Name, const FMixpanelValue& Value) const
{
	Update(TEXT("$append"), Name, Value);
}
