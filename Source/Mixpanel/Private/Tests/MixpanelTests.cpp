#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "MixpanelChannel.h"
#include "MixpanelFlagClient.h"
#include "MixpanelJson.h"
#include "MixpanelValue.h"

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	const TCHAR* Ok = TEXT("{\"status\": 1, \"error\": null}");

	/** Stand-in for the Mixpanel endpoints. Each request is held until the test answers it. */
	struct FFakeServer
	{
		struct FRequest
		{
			FString Url;
			FString Body;
			FString Authorization;
			MixpanelHttp::FReply Reply;

			int32 NumRecords() const
			{
				TArray<FString> Records;
				MixpanelJson::SplitList(Body, Records);
				return Records.Num();
			}
		};

		TArray<FRequest> Requests;
		int32 Answered = 0;
		double Now = 1000.0;

		MixpanelHttp::FTransport Transport()
		{
			MixpanelHttp::FTransport Result;
			Result.Post = [this](const FString& Url, const FString& Body, MixpanelHttp::FReply Reply) { Requests.Add({Url, Body, FString(), MoveTemp(Reply)}); };
			Result.Get = [this](const FString& Url, const FString& Authorization, MixpanelHttp::FReply Reply) { Requests.Add({Url, FString(), Authorization, MoveTemp(Reply)}); };
			Result.Now = [this]() { return Now; };
			return Result;
		}

		/** Answers the oldest held request. */
		void Answer(const int32 Code, const FString& Content = FString())
		{
			const MixpanelHttp::FReply Reply = Requests[Answered++].Reply;
			Reply(Code, Content);
		}

		const FRequest& Last() const { return Requests.Last(); }
	};

	struct FTestFolder
	{
		FString Path = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("Mixpanel"), FGuid::NewGuid().ToString());

		~FTestFolder() { IFileManager::Get().DeleteDirectory(*Path, false, true); }
		FString File() const { return FPaths::Combine(Path, TEXT("pending.json")); }
		bool Exists() const { return FPaths::FileExists(File()); }

		FString Read() const
		{
			FString Text;
			FFileHelper::LoadFileToString(Text, *File());
			return Text;
		}
	};

	TSharedRef<FMixpanelChannel> MakeChannel(FFakeServer& Server, const FTestFolder& Folder, const bool bPostOnShutdown = true)
	{
		FMixpanelChannel::FConfig Config;
		Config.Url = TEXT("http://test/track");
		Config.FilePath = Folder.File();
		Config.Noun = TEXT("records");
		Config.bPostOnShutdown = bPostOnShutdown;
		const TSharedRef<FMixpanelChannel> Channel = MakeShared<FMixpanelChannel>(Config, Server.Transport());
		Channel->Load();
		return Channel;
	}

	void AddRecords(const TSharedRef<FMixpanelChannel>& Channel, const int32 Count, const TCHAR* Prefix = TEXT("r"))
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Channel->Add(FMixpanelRecord::FromJson(FString::Printf(TEXT("{\"event\":\"%s%d\"}"), Prefix, Index)), TEXT("record"));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelValueTest, "Mixpanel.Value", TestFlags)
bool FMixpanelValueTest::RunTest(const FString&)
{
	TestEqual(TEXT("text"), FMixpanelValue(TEXT("a")).ToString(), FString(TEXT("a")));
	TestEqual(TEXT("name"), FMixpanelValue(FName(TEXT("b"))).ToString(), FString(TEXT("b")));
	TestEqual(TEXT("int"), FMixpanelValue(5).ToString(), FString(TEXT("5")));
	TestEqual(TEXT("64 bit keeps every digit"), FMixpanelValue(static_cast<uint64>(76561198012345678)).ToString(), FString(TEXT("76561198012345678")));
	TestEqual(TEXT("64 bit is a number"), FMixpanelValue(static_cast<int64>(-7)).ToNumber(), -7.0);
	TestEqual(TEXT("float"), FMixpanelValue(0.5f).ToNumber(), 0.5);
	TestEqual(TEXT("bool is not a number"), FMixpanelValue(true).ToString(), FString(TEXT("true")));
	TestTrue(TEXT("bool"), FMixpanelValue(true).ToBool());
	TestTrue(TEXT("a number is no bool"), FMixpanelValue(0).ToBool(true));
	TestEqual(TEXT("list"), FMixpanelValue(TArray<FString>{TEXT("x"), TEXT("y")}).ToString(), FString(TEXT("[\"x\",\"y\"]")));
	TestEqual(TEXT("list of lists"), FMixpanelValue(TArray<TArray<int32>>{{1}, {2, 3}}).ToString(), FString(TEXT("[[1],[2,3]]")));
	TestEqual(TEXT("empty list"), FMixpanelValue(TArray<int32>()).ToString(), FString(TEXT("[]")));
	TestEqual(TEXT("text as number"), FMixpanelValue(TEXT("1.5")).ToNumber(), 1.5);
	TestEqual(TEXT("no number"), FMixpanelValue(TEXT("many")).ToNumber(3.0), 3.0);

	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetNumberField(TEXT("n"), 1.0);
	TestEqual(TEXT("object"), FMixpanelValue(Object).ToString(), FString(TEXT("{\"n\":1}")));
	TestEqual(TEXT("value"), FMixpanelValue(MakeShared<FJsonValueNumber>(2.0)).ToString(), FString(TEXT("2")));
	TestEqual(TEXT("null"), FMixpanelValue(MakeShared<FJsonValueNull>()).ToString(), FString(TEXT("null")));
	TestEqual(TEXT("a list leaves out what is not set"), FMixpanelValue(TArray<FMixpanelValue>{FMixpanelValue(), 1}).ToString(), FString(TEXT("[1]")));
	Object->SetField(TEXT("missing"), TSharedPtr<FJsonValue>());
	TestEqual(TEXT("object with a missing value"), FMixpanelValue(Object).ToString(), FString(TEXT("{\"n\":1,\"missing\":null}")));
	const FMixpanelValue A = TEXT("a"), SameA = TEXT("a"), B = TEXT("b"), One = 1, Unset;
	TestTrue(TEXT("identical"), A.Identical(&SameA, 0) && Unset.Identical(&Unset, 0) && One.Identical(&One, 0));
	TestFalse(TEXT("not identical"), A.Identical(&B, 0) || A.Identical(&One, 0) || A.Identical(&Unset, 0) || Unset.Identical(&A, 0));
	const FMixpanelValue UpperA = TEXT("A"), OneText = TEXT("1"), True = true, Long = static_cast<int64>(76561198012345678), NextLong = static_cast<int64>(76561198012345679);
	TestFalse(TEXT("nor are these"), A.Identical(&UpperA, 0) || One.Identical(&OneText, 0) || One.Identical(&True, 0) || Long.Identical(&NextLong, 0));
	TestFalse(TEXT("nothing"), FMixpanelValue().IsSet());
	TestFalse(TEXT("no object"), FMixpanelValue(TSharedPtr<FJsonObject>()).IsSet());
	TestFalse(TEXT("no value"), FMixpanelValue(TSharedPtr<FJsonValue>()).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelJsonTest, "Mixpanel.Json", TestFlags)
bool FMixpanelJsonTest::RunTest(const FString&)
{
	AddExpectedMessagePlain(TEXT("not a valid number"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 5);
	const double Infinity = std::numeric_limits<double>::infinity();
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	const TSharedRef<FJsonObject> Nested = MakeShared<FJsonObject>();
	Nested->SetNumberField(TEXT("bad"), NaN);
	Nested->SetBoolField(TEXT("good"), true);
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetNumberField(TEXT("nan"), NaN);
	Object->SetField(TEXT("text"), MakeShared<FJsonValueNumberString>(FString(TEXT("1,234"))));
	Object->SetField(TEXT("exact"), MakeShared<FJsonValueNumberString>(FString(TEXT("12345678901234567890"))));
	Object->SetField(TEXT("missing"), TSharedPtr<FJsonValue>());
	Object->SetStringField(FString(), TEXT("nameless"));
	Object->SetObjectField(TEXT("nested"), Nested);
	Object->SetArrayField(TEXT("list"), {MakeShared<FJsonValueNumber>(Infinity), MakeShared<FJsonValueNumber>(1.0), nullptr});

	const FString Text = MixpanelJson::ToText(MixpanelJson::Copy(*Object));
	TestEqual(TEXT("copy"), Text, FString(TEXT("{\"exact\":12345678901234567890,\"missing\":null,\"nested\":{\"good\":true},\"list\":[1,null]}")));

	FMixpanelProperties Properties = MixpanelJson::CopyProperties(*Nested);
	Properties.Set(TEXT("Good"), TEXT("other"));
	Properties.Set(TEXT("good"), 1.0);
	FMixpanelProperties More;
	More.Set(TEXT("good"), 2.0);
	More.Set(TEXT("GOOD"), TEXT("more"));
	Properties.Fill(More);
	TestEqual(TEXT("names differ by case, what is there stays"), MixpanelJson::ToText(Properties), FString(TEXT("{\"good\":1,\"Good\":\"other\",\"GOOD\":\"more\"}")));
	Properties.Remove(TEXT("Good"));
	TestTrue(TEXT("removed by its exact name"), !Properties.Find(TEXT("Good")).IsValid() && Properties.Find(TEXT("GOOD")).IsValid());

	TArray<FString> Objects;
	TestTrue(TEXT("list is split"), MixpanelJson::SplitList(TEXT("[{\"a\":76561198012345678},7,{\"b\":0.5}]"), Objects));
	TestEqual(TEXT("objects only"), Objects.Num(), 2);
	TestEqual(TEXT("numbers keep their text"), Objects[0], FString(TEXT("{\"a\":76561198012345678}")));
	Objects.Reset();
	TestTrue(TEXT("list with everything that could confuse the cut"), MixpanelJson::SplitList(TEXT("[ {\"Time\":1,\"time\":[{\"x\":2}]},\n[{\"no\":1}], \"{\", {\"q\":\"\\\"}]\\\\\"}]"), Objects));
	TestTrue(TEXT("every object as it is"), Objects == TArray<FString>{TEXT("{\"Time\":1,\"time\":[{\"x\":2}]}"), TEXT("{\"q\":\"\\\"}]\\\\\"}")});
	Objects.Reset();
	TestFalse(TEXT("cut off list"), MixpanelJson::SplitList(TEXT("[{\"a\":1},{\"b"), Objects));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelBatchTest, "Mixpanel.Channel.Batches", TestFlags)
bool FMixpanelBatchTest::RunTest(const FString&)
{
	FFakeServer Server;
	const FTestFolder Folder;
	const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
	AddRecords(Channel, 3);
	Channel->Tick(true);
	TestEqual(TEXT("nothing is posted at once"), Server.Requests.Num(), 0);
	Server.Now += 10.0;
	Channel->Tick(true);
	TestEqual(TEXT("posted after 10 seconds"), Server.Requests.Num(), 1);
	TestEqual(TEXT("body"), Server.Last().Body, FString(TEXT("[{\"event\":\"r0\"},{\"event\":\"r1\"},{\"event\":\"r2\"}]")));
	Server.Answer(200, Ok);

	AddRecords(Channel, 120);
	TestEqual(TEXT("50 waiting are posted at once"), Server.Requests.Num(), 2);
	TestEqual(TEXT("in batches of 50"), Server.Last().NumRecords(), 50);
	Server.Answer(200, Ok);
	TestEqual(TEXT("the rest of the backlog follows"), Server.Requests.Num(), 3);
	Server.Answer(200, TEXT("1"));
	TestEqual(TEXT("a small rest waits for the interval"), Server.Requests.Num(), 3);
	Channel->Flush();
	TestEqual(TEXT("flush"), Server.Last().NumRecords(), 20);
	Server.Answer(200, Ok);

	AddRecords(Channel, 60);
	Channel->Flush();
	Server.Answer(200, Ok);
	TestEqual(TEXT("flush goes on until all is sent"), Server.Last().NumRecords(), 10);
	AddRecords(Channel, 1);
	Server.Answer(200, Ok);
	const int32 NumRequests = Server.Requests.Num();
	TestEqual(TEXT("but not with what came later"), Channel->NumWaiting(), 1);
	Server.Now += 10.0;
	Channel->Tick(true);
	TestEqual(TEXT("which waits for the interval"), Server.Requests.Num(), NumRequests + 1);
	Server.Answer(200, Ok);
	Channel->Save();
	TestFalse(TEXT("no file when nothing waits"), Folder.Exists());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelRetryTest, "Mixpanel.Channel.Retries", TestFlags)
bool FMixpanelRetryTest::RunTest(const FString&)
{
	AddExpectedMessagePlain(TEXT("Mixpanel rejected 1 records"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 4);
	AddExpectedMessagePlain(TEXT("could not be delivered in 10 attempts"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	struct FCase
	{
		int32 Code;
		const TCHAR* Content;
		bool bKept;
	};
	for (const FCase& Case : TArray<FCase>{
		     {0, TEXT(""), true}, {408, TEXT(""), true}, {429, TEXT(""), true}, {500, TEXT(""), true}, {503, TEXT(""), true},
		     {200, TEXT("<html>sign in</html>"), true}, {200, TEXT("{\"status\":200}"), true}, {200, TEXT("{\"status\":\"error\"}"), true},
		     {400, TEXT(""), false}, {413, TEXT(""), false}, {200, TEXT("{\"status\":0}"), false}, {200, TEXT("0"), false}})
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
		AddRecords(Channel, 1);
		Channel->Flush();
		Server.Answer(Case.Code, Case.Content);
		TestEqual(FString::Printf(TEXT("kept after %d %s"), Case.Code, Case.Content), Channel->NumWaiting(), Case.bKept ? 1 : 0);
	}

	FFakeServer Server;
	const FTestFolder Folder;
	const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
	AddRecords(Channel, 1);
	Channel->Flush();
	Server.Answer(503);
	double Delay = 10.0;
	for (int32 Attempt = 1; Attempt <= 6; ++Attempt)
	{
		Server.Now += Delay - 0.1;
		Channel->Flush();
		TestEqual(FString::Printf(TEXT("no retry %d within %.0f seconds, also not by Flush"), Attempt, Delay), Server.Requests.Num(), Attempt);
		Server.Now += FMath::Min(Delay, 300.0 - Delay) + 0.2;
		Channel->Flush();
		TestEqual(FString::Printf(TEXT("but within %.0f"), FMath::Min(2.0 * Delay, 300.0)), Server.Requests.Num(), Attempt + 1);
		Server.Answer(503);
		Delay = FMath::Min(2.0 * Delay, 150.0);
	}
	Server.Now += 301.0;
	Channel->Tick(false);
	const int32 NumBefore = Server.Requests.Num();
	for (int32 Attempt = 0; Attempt < 10; ++Attempt)
	{
		TestEqual(TEXT("still kept"), Channel->NumWaiting(), 0);
		Server.Answer(500);
		Server.Now += 301.0;
		Channel->Tick(false);
	}
	TestEqual(TEXT("dropped after ten answers with 500"), Server.Requests.Num(), NumBefore + 9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelLimitTest, "Mixpanel.Channel.Limits", TestFlags)
bool FMixpanelLimitTest::RunTest(const FString&)
{
	AddExpectedMessagePlain(TEXT("larger than 1 MB"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
	AddExpectedMessagePlain(TEXT("500 records are waiting"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	FFakeServer Server;
	const FTestFolder Folder;
	const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
	const auto AddText = [&Channel](const FString& Text) { Channel->Add(FMixpanelRecord::FromJson(FString::Printf(TEXT("{\"t\":\"%s\"}"), *Text)), TEXT("big")); };
	AddText(FString::ChrN(1000000, TEXT('x')));
	TestEqual(TEXT("1 MB is left out"), Channel->NumWaiting(), 0);
	AddText(FString::ChrN(400000, TEXT('\x4E2D')));
	TestEqual(TEXT("bytes count, not characters"), Channel->NumWaiting(), 0);
	AddText(FString::ChrN(900000, TEXT('x')));
	AddText(FString::ChrN(900000, TEXT('x')));
	AddText(FString::ChrN(900000, TEXT('x')));
	TestEqual(TEXT("just below is not"), Channel->NumWaiting(), 3);
	Channel->Flush();
	TestEqual(TEXT("a request stays below 2 MB"), Server.Last().NumRecords(), 2);
	Server.Answer(200, Ok);
	TestEqual(TEXT("the rest follows"), Server.Last().NumRecords(), 1);
	Server.Answer(200, Ok);

	Channel->Flush();
	AddRecords(Channel, 50);
	Server.Answer(0);
	AddRecords(Channel, 600, TEXT("n"));
	TestEqual(TEXT("500 wait at most"), Channel->NumWaiting(), 500);
	Channel->Save();
	TestTrue(TEXT("the newest are kept"), Folder.Read().Contains(TEXT("\"n599\"")) && Folder.Read().Contains(TEXT("\"n100\"")) && !Folder.Read().Contains(TEXT("\"n99\"")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelFileTest, "Mixpanel.Channel.Files", TestFlags)
bool FMixpanelFileTest::RunTest(const FString&)
{
	const FTestFolder Folder;
	{
		FFakeServer Server;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
		Channel->Add(FMixpanelRecord::FromJson(TEXT("{\"event\":\"\x00FC\x4E2D\",\"id\":76561198012345678,\"Id\":1}")), TEXT("record"));
		Channel->Tick(false);
		TestFalse(TEXT("not saved while that is off"), Folder.Exists());
		Channel->Tick(true);
		TestEqual(TEXT("saved"), Folder.Read(), FString(TEXT("[{\"event\":\"\x00FC\x4E2D\",\"id\":76561198012345678,\"Id\":1}]")));
		TestFalse(TEXT("no temporary file is left"), FPaths::FileExists(Folder.File() + TEXT(".tmp")));
	}
	{
		FFakeServer Server;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
		AddRecords(Channel, 1);
		Channel->Load();
		Channel->Flush();
		TestEqual(TEXT("the next run sends it first, once and unchanged"), Server.Last().Body, FString(TEXT("[{\"event\":\"\x00FC\x4E2D\",\"id\":76561198012345678,\"Id\":1},{\"event\":\"r0\"}]")));
		Server.Answer(200, Ok);
		Channel->Tick(true);
		TestFalse(TEXT("deleted once delivered"), Folder.Exists());
	}
	const auto LoadWith = [&Folder](const TCHAR* File, const TCHAR* Temp)
	{
		IFileManager::Get().Delete(*Folder.File());
		if (File)
		{
			FFileHelper::SaveStringToFile(File, *Folder.File());
		}
		if (Temp)
		{
			FFileHelper::SaveStringToFile(Temp, *(Folder.File() + TEXT(".tmp")));
		}
		FFakeServer Server;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
		Channel->Flush();
		return Server.Requests.IsEmpty() ? FString() : Server.Last().Body;
	};
	TestEqual(TEXT("died before the new file was renamed"), LoadWith(nullptr, TEXT("[{\"a\":1}]")), FString(TEXT("[{\"a\":1}]")));
	TestEqual(TEXT("died while the new file was written"), LoadWith(TEXT("[{\"a\":1}]"), TEXT("[{\"a\":1},{\"b")), FString(TEXT("[{\"a\":1}]")));
	TestEqual(TEXT("unreadable"), LoadWith(TEXT("[{\"a\":1},{\"b"), nullptr), FString());
	TestFalse(TEXT("an unreadable file is deleted"), Folder.Exists());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelShutdownTest, "Mixpanel.Channel.Shutdown", TestFlags)
bool FMixpanelShutdownTest::RunTest(const FString&)
{
	const TCHAR* Set = TEXT("{\"$distinct_id\":\"p\",\"$set\":{\"a\":1}}");
	const TCHAR* Add = TEXT("{\"$distinct_id\":\"p\",\"$add\":{\"a\":1}}");
	const TCHAR* Append = TEXT("{\"$distinct_id\":\"p\",\"$append\":{\"a\":1}}");
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder);
		AddRecords(Channel, 2);
		Channel->Shutdown(true);
		TestEqual(TEXT("events are posted"), Server.Requests.Num(), 1);
		TestEqual(TEXT("and kept"), Folder.Read(), Server.Last().Body);
		Channel->Add(FMixpanelRecord::FromJson(TEXT("{\"event\":\"late\"}")), TEXT("late"));
		TestTrue(TEXT("a late one is kept as well"), Folder.Read().Contains(TEXT("late")));
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
		Channel->Add(FMixpanelRecord::FromJson(Set), TEXT("set"));
		Channel->Add(FMixpanelRecord::FromJson(Add), TEXT("add"));
		Channel->Shutdown(true);
		TestEqual(TEXT("profile updates are not posted"), Server.Requests.Num(), 0);
		TestEqual(TEXT("only kept"), Folder.Read(), FString::Printf(TEXT("[%s,%s]"), Set, Add));
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
		for (const TCHAR* Json : {Set, Add, Append})
		{
			Channel->Add(FMixpanelRecord::FromJson(Json), TEXT("update"));
		}
		Channel->Flush();
		Channel->Shutdown(true);
		TestFalse(TEXT("what is on its way and would count twice is not kept, nor what it would be undone by"), Folder.Exists());
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
		for (const TCHAR* Json : {Set, Add, Set})
		{
			Channel->Add(FMixpanelRecord::FromJson(Json), TEXT("update"));
		}
		Channel->Flush();
		Channel->Add(FMixpanelRecord::FromJson(Append), TEXT("update"));
		Channel->Shutdown(true);
		TestEqual(TEXT("what follows is kept"), Folder.Read(), FString::Printf(TEXT("[%s,%s]"), Set, Append));
	}
	{
		const TCHAR* DeleteOther = TEXT("{\"$distinct_id\":\"P\",\"$delete\":\"\"}");
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
		for (const TCHAR* Json : {DeleteOther, Set, Add})
		{
			Channel->Add(FMixpanelRecord::FromJson(Json), TEXT("update"));
		}
		Channel->Flush();
		Channel->Shutdown(true);
		TestEqual(TEXT("and what is about another profile"), Folder.Read(), FString::Printf(TEXT("[%s]"), DeleteOther));
		Channel->Discard();
		TestTrue(TEXT("when the player opts out even later, the deletion goes out again"), Server.Requests.Num() == 2 && Server.Last().Body == FString::Printf(TEXT("[%s]"), DeleteOther));
		TestFalse(TEXT("and leaves the disk"), Folder.Exists());
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
		Channel->Shutdown(true);
		Channel->Add(FMixpanelRecord::FromJson(Add), TEXT("late"));
		Channel->Flush();
		TestEqual(TEXT("a late flush posts nothing"), Server.Requests.Num(), 0);
		TestEqual(TEXT("as it is kept"), Folder.Read(), FString::Printf(TEXT("[%s]"), Add));
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
		Channel->Add(FMixpanelRecord::FromJson(Add), TEXT("add"));
		Channel->Flush();
		Server.Answer(0);
		Server.Now += 100.0;
		Channel->Tick(false);
		Channel->Shutdown(true);
		TestEqual(TEXT("unless the last attempt failed"), Folder.Read(), FString::Printf(TEXT("[%s]"), Add));
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		FFileHelper::SaveStringToFile(TEXT("[{\"event\":\"old\"}]"), *Folder.File());
		FMixpanelChannel::FConfig Config;
		Config.FilePath = Folder.File();
		MakeShared<FMixpanelChannel>(Config, Server.Transport())->Shutdown(true);
		TestTrue(TEXT("a run that queued nothing leaves the file alone"), Folder.Read().Contains(TEXT("old")));
	}
	{
		FFakeServer Server;
		const FTestFolder Folder;
		const TSharedRef<FMixpanelChannel> Idle = MakeChannel(Server, Folder, false);
		const TSharedRef<FMixpanelChannel> Other = MakeChannel(Server, Folder, false);
		Other->Add(FMixpanelRecord::FromJson(Add), TEXT("add"));
		Other->Shutdown(true);
		Idle->Shutdown(true);
		TestEqual(TEXT("and so does an idle second copy of the game"), Folder.Read(), FString::Printf(TEXT("[%s]"), Add));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelDiscardTest, "Mixpanel.Channel.Discard", TestFlags)
bool FMixpanelDiscardTest::RunTest(const FString&)
{
	const TCHAR* Delete = TEXT("{\"$distinct_id\":\"p\",\"$delete\":\"\"}");
	FFakeServer Server;
	const FTestFolder Folder;
	const TSharedRef<FMixpanelChannel> Channel = MakeChannel(Server, Folder, false);
	AddRecords(Channel, 1, TEXT("sent"));
	Channel->Flush();
	AddRecords(Channel, 2);
	Channel->Add(FMixpanelRecord::FromJson(Delete), TEXT("delete"));
	Channel->Save();
	Channel->Discard();
	TestFalse(TEXT("the file is deleted"), Folder.Exists());
	TestEqual(TEXT("only the deletion waits"), Channel->NumWaiting(), 1);
	Server.Answer(0);
	Channel->Tick(false);
	TestEqual(TEXT("what was on its way is not sent again"), Channel->NumWaiting(), 1);
	Server.Now += 100.0;
	Channel->Tick(false);
	TestEqual(TEXT("the deletion is sent"), Server.Last().Body, FString::Printf(TEXT("[%s]"), Delete));
	Server.Answer(0);
	Channel->Tick(false);
	Server.Now += 100.0;
	Channel->Tick(false);
	TestEqual(TEXT("and retried"), Server.Requests.Num(), 3);
	Server.Answer(0);
	Channel->Shutdown(false);
	TestEqual(TEXT("once more on quit, without waiting"), Server.Requests.Num(), 4);
	TestFalse(TEXT("but not stored"), Folder.Exists());

	FFileHelper::SaveStringToFile(FString::Printf(TEXT("[{\"$distinct_id\":\"p\",\"$set\":{\"a\":1}},%s]"), Delete), *Folder.File());
	FFakeServer NextServer;
	FMixpanelChannel::FConfig Config;
	Config.FilePath = Folder.File();
	const TSharedRef<FMixpanelChannel> Next = MakeShared<FMixpanelChannel>(Config, NextServer.Transport());
	Next->Discard();
	TestTrue(TEXT("a deletion of an earlier run goes out, and only that"), NextServer.Requests.Num() == 1 && NextServer.Last().Body == FString::Printf(TEXT("[%s]"), Delete));
	TestFalse(TEXT("and leaves the disk"), Folder.Exists());
	return true;
}

namespace
{
	const TCHAR* FlagsAnswer = TEXT("{\"code\":200,\"status\":\"OK\",\"flags\":{")
		TEXT("\"new_menu\":{\"variant_key\":\"on\",\"variant_value\":true,\"experiment_id\":\"e1\",\"is_experiment_active\":true,\"is_qa_tester\":false},")
		TEXT("\"speed\":{\"variant_key\":\"fast\",\"variant_value\":1.5},")
		TEXT("\"layout\":{\"variant_key\":\"b\",\"variant_value\":{\"columns\":3},\"experiment_id\":null}}}");

	struct FFlagHarness
	{
		FFakeServer Server;
		FMixpanelFlagClient::EIdentity Identity = FMixpanelFlagClient::EIdentity::Known;
		FString DistinctId = TEXT("$device:d1");
		TArray<FString> Exposures;
		TArray<bool> Loads;

		TSharedRef<FMixpanelFlagClient> Make(const FTestFolder& Folder, const EMixpanelFlagLookup Lookup = EMixpanelFlagLookup::NetworkOnly, const bool bEnabled = true, const double Lifetime = 3600.0)
		{
			FMixpanelFlagClient::FConfig Config;
			Config.bEnabled = bEnabled;
			Config.Url = TEXT("http://test/flags/?token=tok");
			Config.Token = TEXT("tok");
			Config.FilePath = Folder.File();
			Config.Lookup = Lookup;
			Config.StoredLifetimeSeconds = Lifetime;
			FMixpanelFlagClient::FHost Host;
			Host.GetIdentity = [this](FString& OutDistinctId, FString& OutDeviceId)
			{
				OutDistinctId = DistinctId;
				OutDeviceId = TEXT("d1");
				return Identity;
			};
			Host.TrackExposure = [this](const TSharedRef<FJsonObject>& Properties) { Exposures.Add(MixpanelJson::ToText(Properties)); };
			Host.OnLoaded = [this](const bool bSuccess) { Loads.Add(bSuccess); };
			return MakeShared<FMixpanelFlagClient>(Config, Server.Transport(), Host);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelFlagsTest, "Mixpanel.Flags.Values", TestFlags)
bool FMixpanelFlagsTest::RunTest(const FString&)
{
	AddExpectedMessagePlain(TEXT("Could not load the feature flags (HTTP 500)"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const FTestFolder Folder;
	FFlagHarness Harness;
	const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder);
	TestFalse(TEXT("not ready"), Flags->AreReady());
	Flags->OnPlayerChanged();
	TestEqual(TEXT("loaded with the session"), Harness.Server.Requests.Num(), 1);
	TestEqual(TEXT("token as user name"), Harness.Server.Last().Authorization, TEXT("Basic ") + FBase64::Encode(TEXT("tok:")));
	TestEqual(TEXT("context"), Harness.Server.Last().Url, FString(TEXT("http://test/flags/?token=tok&context=%7B%22distinct_id%22%3A%22%24device%3Ad1%22%2C%22device_id%22%3A%22d1%22%7D")));
	TestFalse(TEXT("fallback until then"), Flags->IsEnabled(TEXT("new_menu"), false));
	TestTrue(TEXT("no exposure for a fallback"), Harness.Exposures.IsEmpty());
	Flags->Load();
	TestEqual(TEXT("no second request at the same time"), Harness.Server.Requests.Num(), 1);

	Harness.Server.Answer(200, FlagsAnswer);
	TestTrue(TEXT("ready"), Flags->AreReady());
	TestTrue(TEXT("event"), Harness.Loads == TArray<bool>{true});
	TestEqual(TEXT("all"), Flags->GetAllVariants().Num(), 3);
	TestTrue(TEXT("no exposure for all"), Harness.Exposures.IsEmpty());
	TestTrue(TEXT("on/off flag"), Flags->IsEnabled(TEXT("new_menu"), false));
	TestEqual(TEXT("exposure"), Harness.Exposures.Num(), 1);
	for (const TCHAR* Part : {TEXT("\"Experiment name\":\"new_menu\""), TEXT("\"Variant name\":\"on\""), TEXT("\"$experiment_type\":\"feature_flag\""), TEXT("\"$experiment_id\":\"e1\""),
	                          TEXT("\"$is_experiment_active\":true"), TEXT("\"$is_qa_tester\":false"), TEXT("\"$variant_source\":\"network\""), TEXT("\"Variant fetch latency (ms)\"")})
	{
		TestTrue(FString(TEXT("exposure has ")) + Part, Harness.Exposures[0].Contains(Part));
	}
	Flags->IsEnabled(TEXT("new_menu"), false);
	TestEqual(TEXT("one exposure per load"), Harness.Exposures.Num(), 1);
	TestEqual(TEXT("number"), Flags->GetNumber(TEXT("speed"), 1.0), 1.5);
	TestEqual(TEXT("no number"), Flags->GetNumber(TEXT("new_menu"), 600.0), 600.0);
	TestEqual(TEXT("string"), Flags->GetString(TEXT("speed")), FString(TEXT("1.5")));
	TestEqual(TEXT("keys are exact"), Flags->GetString(TEXT("Speed"), TEXT("mine")), FString(TEXT("mine")));
	TestTrue(TEXT("a number is no on/off flag"), Flags->IsEnabled(TEXT("speed"), true));
	const FMixpanelFlagVariant Layout = Flags->GetVariant(TEXT("layout"), FMixpanelFlagVariant());
	TestEqual(TEXT("object"), Layout.Value.ToString(), FString(TEXT("{\"columns\":3}")));
	TestEqual(TEXT("variant"), Layout.Key, FString(TEXT("b")));
	TestTrue(TEXT("source"), Layout.Source == EMixpanelVariantSource::Network);
	TestEqual(TEXT("not assigned"), Flags->GetValue(TEXT("other"), TEXT("mine")).ToString(), FString(TEXT("mine")));

	Flags->Load();
	Harness.Server.Answer(500);
	TestTrue(TEXT("a failed load keeps the variants"), Flags->IsEnabled(TEXT("new_menu"), false) && Harness.Loads.Last() == false);
	TestEqual(TEXT("and the exposures"), Harness.Exposures.Num(), 3);
	Flags->Load();
	Harness.Server.Answer(200, FlagsAnswer);
	FPlatformProcess::Sleep(0.01f);
	Flags->Load();
	Harness.Server.Answer(500);
	Flags->GetNumber(TEXT("speed"));
	TestFalse(TEXT("times are those of the load the variants came with"), Harness.Exposures.Last().Contains(TEXT("latency (ms)\":-")));
	Harness.Exposures.SetNum(3);
	Flags->Load();
	Harness.Server.Answer(200, FlagsAnswer);
	Flags->IsEnabled(TEXT("new_menu"), false);
	TestEqual(TEXT("a new load exposes again"), Harness.Exposures.Num(), 4);
	TestFalse(TEXT("nothing is stored"), Folder.Exists());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelFlagPlayerTest, "Mixpanel.Flags.Players", TestFlags)
bool FMixpanelFlagPlayerTest::RunTest(const FString&)
{
	AddExpectedMessagePlain(TEXT("Could not load the feature flags (HTTP 401): check"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const FTestFolder Folder;
	FFlagHarness Harness;
	const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder);
	Harness.Identity = FMixpanelFlagClient::EIdentity::Pending;
	const TSharedRef<FJsonObject> Context = MakeShared<FJsonObject>();
	Context->SetStringField(TEXT("guild"), TEXT("g1"));
	Context->SetStringField(TEXT("name"), TEXT("\xD83D\xDE00"));
	Context->SetStringField(TEXT("distinct_id"), TEXT("forged"));
	Flags->SetContext(Context);
	TestTrue(TEXT("before the session nothing happens yet"), Harness.Server.Requests.IsEmpty() && Harness.Loads.IsEmpty());
	Harness.Identity = FMixpanelFlagClient::EIdentity::Known;
	Flags->OnPlayerChanged();
	TestTrue(TEXT("the context is used"), Harness.Server.Last().Url.Contains(TEXT("%22guild%22%3A%22g1%22")) && Harness.Server.Last().Url.Contains(TEXT("%F0%9F%98%80")) && !Harness.Server.Last().Url.Contains(TEXT("forged")));

	Harness.DistinctId = TEXT("user");
	Flags->OnPlayerChanged();
	TestEqual(TEXT("another player loads again"), Harness.Server.Requests.Num(), 2);
	Harness.Server.Answer(200, FlagsAnswer);
	TestFalse(TEXT("the answer for the player before is ignored"), Flags->AreReady());
	Harness.Server.Answer(200, FlagsAnswer);
	TestTrue(TEXT("the answer for this one is not"), Flags->AreReady());
	Flags->Clear();
	TestFalse(TEXT("cleared"), Flags->AreReady());
	Harness.Loads.Reset();
	Flags->Load();
	Flags->Clear();
	TestTrue(TEXT("whoever waits hears of it"), Harness.Loads == TArray<bool>{false});
	Harness.Server.Answer(200, FlagsAnswer);
	TestFalse(TEXT("an answer from before is ignored"), Flags->AreReady());

	Harness.Identity = FMixpanelFlagClient::EIdentity::None;
	Harness.Loads.Reset();
	Flags->Load();
	TestTrue(TEXT("tracking off: no request, but the event"), Harness.Server.Requests.Num() == 3 && Harness.Loads == TArray<bool>{false});
	Harness.Identity = FMixpanelFlagClient::EIdentity::Known;
	Flags->Load();
	Harness.Server.Answer(401, TEXT("{\"code\":401,\"error\":\"unauthorized\",\"status\":0}"));
	Flags->Load();
	Harness.Server.Answer(401);
	TestTrue(TEXT("refused: fallback, one warning"), Harness.Loads.Last() == false && !Flags->AreReady());

	FFlagHarness Off;
	const TSharedRef<FMixpanelFlagClient> OffFlags = Off.Make(Folder, EMixpanelFlagLookup::StoredFirst, false);
	OffFlags->OnPlayerChanged();
	OffFlags->Load();
	TestTrue(TEXT("setting off: no request"), Off.Server.Requests.IsEmpty() && Off.Loads == TArray<bool>{false} && OffFlags->IsEnabled(TEXT("new_menu"), true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMixpanelFlagStoreTest, "Mixpanel.Flags.Stored", TestFlags)
bool FMixpanelFlagStoreTest::RunTest(const FString&)
{
	AddExpectedMessagePlain(TEXT("Could not load the feature flags (HTTP 0)"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const FTestFolder Folder;
	{
		FFlagHarness Harness;
		const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder, EMixpanelFlagLookup::NetworkFirst);
		Flags->OnPlayerChanged();
		Harness.Server.Answer(200, FlagsAnswer);
		TestTrue(TEXT("stored"), Folder.Exists());
	}
	{
		FFlagHarness Harness;
		const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder, EMixpanelFlagLookup::NetworkFirst);
		Flags->OnPlayerChanged();
		TestFalse(TEXT("network first waits for the answer"), Flags->AreReady());
		Harness.Server.Answer(0);
		TestTrue(TEXT("and takes the stored ones when there is none"), Flags->AreReady() && Flags->GetVariant(TEXT("speed"), FMixpanelFlagVariant()).Source == EMixpanelVariantSource::Stored);
		TestTrue(TEXT("the exposure says so"), Harness.Exposures[0].Contains(TEXT("\"$variant_source\":\"persistence\"")) && Harness.Exposures[0].Contains(TEXT("\"$persisted_at_in_ms\"")));
		Flags->Load();
		Harness.Server.Answer(200, FlagsAnswer);
		TestTrue(TEXT("an answer replaces them"), Flags->GetVariant(TEXT("speed"), FMixpanelFlagVariant()).Source == EMixpanelVariantSource::Network);
	}
	{
		FFlagHarness Harness;
		const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder, EMixpanelFlagLookup::StoredFirst);
		Flags->OnPlayerChanged();
		TestTrue(TEXT("stored first does not wait"), Flags->IsEnabled(TEXT("new_menu"), false));
		TestEqual(TEXT("but asks"), Harness.Server.Requests.Num(), 1);
	}
	{
		FFlagHarness Harness;
		Harness.DistinctId = TEXT("somebody else");
		const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder, EMixpanelFlagLookup::StoredFirst);
		Flags->OnPlayerChanged();
		TestFalse(TEXT("not for another player"), Flags->AreReady());
	}
	{
		FFlagHarness Harness;
		const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder, EMixpanelFlagLookup::StoredFirst, true, 0.0);
		Flags->OnPlayerChanged();
		TestFalse(TEXT("not when they are too old"), Flags->AreReady());
	}
	{
		FFlagHarness Harness;
		const TSharedRef<FMixpanelFlagClient> Flags = Harness.Make(Folder, EMixpanelFlagLookup::StoredFirst);
		Flags->Clear();
		TestFalse(TEXT("deleted with the player"), Folder.Exists());
		FFileHelper::SaveStringToFile(TEXT("{"), *Folder.File());
		Flags->OnPlayerChanged();
		TestFalse(TEXT("unreadable"), Flags->AreReady());
	}
	for (const bool bEnabled : {true, false})
	{
		FFlagHarness Harness;
		FFileHelper::SaveStringToFile(TEXT("{}"), *Folder.File());
		Harness.Make(Folder, EMixpanelFlagLookup::NetworkOnly, bEnabled)->OnPlayerChanged();
		TestFalse(TEXT("a session removes what another setting stored"), Folder.Exists());
		FFileHelper::SaveStringToFile(TEXT("{}"), *Folder.File());
		Harness.Make(Folder, EMixpanelFlagLookup::StoredFirst, bEnabled)->Clear();
		TestFalse(TEXT("and so does an opt-out"), Folder.Exists());
	}
	return true;
}

#endif
