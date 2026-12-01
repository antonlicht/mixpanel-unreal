<div align="center">
  <img src="Resources/Icon128.png" width="96" height="96" alt="">
  <h1>Mixpanel for Unreal Engine</h1>
  <p>Unofficial Unreal Engine tracking SDK for Mixpanel Analytics developed and maintained by Anton Licht</p>
</div>

> [!IMPORTANT]
> This is a third-party plugin by **[Anton Licht](https://antonlicht.com)**. Mixpanel, Inc. and Epic Games, Inc. do not develop, endorse, or support it.

##### [v3.1.0](https://github.com/antonlicht/mixpanel-unreal/releases/tag/v3.1.0) - Unreal Engine 5.8 - [Documentation](https://antonlicht.com/docs/mixpanel-unreal) - [Changelog](CHANGELOG.md)

# Table of contents

- [Introduction](#introduction)
- [Compatibility](#compatibility)
- [Quick start guide](#quick-start-guide)
  - [Install the plugin](#1-install-the-plugin)
  - [Initialize Mixpanel](#2-initialize-mixpanel)
  - [Send data](#3-send-data)
  - [Check for success](#4-check-for-success)
- [Guides](#guides)
  - [Super properties](#super-properties)
  - [Timed events](#timed-events)
  - [Identify players](#identify-players)
  - [Sign players out](#sign-players-out)
  - [Player profiles](#player-profiles)
  - [Groups](#groups)
  - [Feature flags](#feature-flags)
  - [Opt players out](#opt-players-out)
- [What the plugin sends](#what-the-plugin-sends)
- [Offline behavior and storage](#offline-behavior-and-storage)
- [Reference](#reference)
  - [Project settings](#project-settings)
  - [Blueprint nodes](#blueprint-nodes)
  - [C++ API](#c-api)
  - [Console and command line](#console-and-command-line)
- [Tests](#tests)
- [Known limitations](#known-limitations)
- [FAQ](#faq)
- [Further reading](#further-reading)

# Introduction

Connect your Unreal Engine game to [Mixpanel](https://docs.mixpanel.com/docs/what-is-mixpanel). The plugin talks to Mixpanel's HTTP API, has no third-party dependencies, and works from C++ and Blueprint.

- Track events with properties, super properties, and timers.
- Identify players, update their profiles, and use groups and feature flags.
- Let players opt in or out.
- Keep tracking offline. The plugin saves unsent data and sends it later.

# Compatibility

| | |
| --- | --- |
| **Engine** | Built and tested with Unreal Engine 5.8. Other versions are untested. |
| **Platforms** | Built and tested on Windows (Win64). Other platforms may work, but are untested. |
| **Project types** | C++ and Blueprint-only projects. |

# Quick start guide

## 1. Install the plugin

### Prerequisites

- Unreal Engine 5.8
- A C++ toolchain, such as [Visual Studio](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine). Blueprint-only projects need it too, to build the plugin and to package the game.
- A Mixpanel project token from your [project settings](https://mixpanel.com/settings/project)

### Steps

1. Close the editor. Download the source code of [v3.1.0](https://github.com/antonlicht/mixpanel-unreal/releases/tag/v3.1.0) and unpack it so that your project contains `Plugins/Mixpanel/Mixpanel.uplugin`.

2. Enable the plugin in your `.uproject` file. If the file already has a `Plugins` list, add only the inner line. Separate entries with commas.

   ```json
   "Plugins": [
       { "Name": "Mixpanel", "Enabled": true }
   ]
   ```

3. Open your project. Unreal offers to rebuild Mixpanel. Choose **Yes**.

4. Check in `Plugins/Mixpanel`. In a C++ project, your team builds it with the game. In a Blueprint-only project, check in the built plugin too. Your team can then open the project without building it. Git usually ignores built files, so run this command in your project folder:

   ```
   git add -f "Plugins/Mixpanel/Binaries/*.dll" "Plugins/Mixpanel/Binaries/*.modules"
   ```

To update the plugin, delete `Plugins/Mixpanel` and repeat steps 1, 3, and 4. After an engine update, repeat steps 3 and 4.

### Use it from C++

Add the plugin to your game's `Build.cs`, regenerate your project files, and build. You need `Json` to track several properties at once.

```csharp
PrivateDependencyModuleNames.AddRange(new[] { "Mixpanel", "Json" });
```

## 2. Initialize Mixpanel

Open **Edit > Project Settings > Plugins > Mixpanel** and paste your token into **Project Token**. If your Mixpanel project is in the EU or India, also set [**Api Host**](#data-residency). The plugin starts with your game.

Before your first release, also set **Store Id**, for example to your company's name. It decides where the plugin stores a player's ID and opt-out, so never change it later.

### Data residency

Set **Api Host** to the region of your Mixpanel project:

| Region | Api Host |
| --- | --- |
| US (default) | `https://api.mixpanel.com` |
| EU | `https://api-eu.mixpanel.com` |
| India | `https://api-in.mixpanel.com` |

> [!WARNING]
> Mixpanel accepts events sent to the wrong region, but does not store them. If your events never arrive, check this first.

### Development token (optional)

Keep tests out of your live data. Set **Development Project Token** to the token of a second Mixpanel project in the same region. The editor and all builds except Shipping then use it.

### Config file (optional)

Unreal saves the settings in `Config/DefaultGame.ini`. Keep the quotes around the URL, or Unreal cuts it off at `//`.

```ini
[/Script/Mixpanel.MixpanelSettings]
ProjectToken=YOUR_PROJECT_TOKEN
ApiHost="https://api.mixpanel.com"
```

### Shutdown time (optional)

The plugin sends up to 50 waiting events when the game quits. Without a connection, this delays quitting by up to four seconds. To shorten that, lower the engine's limits in `Config/DefaultEngine.ini`:

```ini
[HTTP]
FlushSoftTimeLimitShutdown=1.0
FlushHardTimeLimitShutdown=2.0
```

## 3. Send data

### Blueprint

Call one of these nodes in **BeginPlay** or later:

- **Mixpanel Track Event** - string properties
- **Mixpanel Track Event With Property** - one string property
- **Mixpanel Track Event (Typed)** - string, number, and boolean properties
- **Mixpanel Track Event (Values)** - properties of any type, including lists

Send numbers as numbers. Mixpanel cannot average a string.

To fill a **Mixpanel Value** pin, drag a string, name, number, boolean, or an array of them onto it. To type a value in, use a **To Mixpanel Value** node.

### C++

```cpp
#include "MixpanelSubsystem.h"

if (UMixpanelSubsystem* Mixpanel = UMixpanelSubsystem::Get(this))
{
    // Track with event name
    Mixpanel->Track(TEXT("level_started"));

    // Track with event name and one property
    Mixpanel->Track(TEXT("plan_selected"), TEXT("plan"), TEXT("premium"));
    Mixpanel->Track(TEXT("loadout_changed"), TEXT("weapons"), TArray<FString>{TEXT("bow"), TEXT("axe")});

    // Track with event name and several properties
    const TSharedRef<FJsonObject> Properties = MakeShared<FJsonObject>();
    Properties->SetStringField(TEXT("weapon"), TEXT("bow"));
    Properties->SetNumberField(TEXT("damage"), 42.0);
    Properties->SetBoolField(TEXT("critical"), true);
    Mixpanel->Track(TEXT("enemy_hit"), Properties);
}
```

`Get` returns null before your game instance has initialized its subsystems. In your own game instance class, call it after `Super::Init()`. In a Blueprint game instance, **Event Init** is too early.

Call the plugin from the game thread. It ignores calls from other threads and logs an error.

### Name your events

Pick one style, such as `snake_case`. Keep event names fixed and put everything that varies into properties.

Do not name a property `ip`, `bucket`, or `$ignore`. Mixpanel [reserves them](https://docs.mixpanel.com/docs/data-structure/property-reference/reserved-properties). The plugin always sets `token`, `distinct_id`, `$device_id`, `$user_id`, `$insert_id`, and `time` itself.

## 4. Check for success

The plugin sends nothing from the editor unless you turn on **Track in Editor** in the plugin settings. Turn it off again afterwards, unless you use a [development token](#development-token-optional).

Open the console, turn on logging, and trigger an event:

```
Log LogMixpanel Verbose
```

The plugin sends events every 10 seconds. The Output Log then shows:

```
LogMixpanel: Verbose: Queued level_started (1 waiting)
LogMixpanel: Verbose: Posting 1 events
LogMixpanel: Verbose: Mixpanel received a batch of 1 events.
```

[Open Events in Mixpanel](https://mixpanel.com/report/events) to see them arrive. This takes about 60 seconds. Events from the editor have the property `source` set to `editor`.

Shipping builds have no console and write no log. Check Mixpanel instead.

# Guides

## Super properties

The plugin sends super properties with every event. If an event has a property of the same name, the event's value wins.

```cpp
Mixpanel->SetSuperProperty(TEXT("language"), TEXT("en"));
Mixpanel->SetSuperProperty(TEXT("difficulty"), 2);
Mixpanel->SetSuperProperty(TEXT("is_demo"), true);
Mixpanel->ClearSuperProperty(TEXT("difficulty"));
Mixpanel->ClearSuperProperties();
```

Super properties last until the game quits, so set them on every launch. To include them in `session_start`, set them in your game instance's `Init`, after `Super::Init()`.

## Timed events

`TimeEvent` starts a timer. The next `Track` of that event adds `$duration` in seconds.

```cpp
Mixpanel->TimeEvent(TEXT("dialogue_finished"));
// ...
Mixpanel->Track(TEXT("dialogue_finished"));
```

To cancel the timer, call `ClearTimedEvent`.

## Identify players

Every install starts with a random, anonymous ID. If you know the player's ID, for example from a platform account, call `Identify` on every launch:

```cpp
Mixpanel->Identify(UserId);
```

Call it as early as possible. Mixpanel links earlier events to this player.

- The plugin uses [Simplified ID Merge](https://docs.mixpanel.com/docs/tracking-methods/id-management/identifying-users-simplified). Check that your Mixpanel project uses it too.
- If you do not have an ID, do not call `Identify`. A placeholder such as `0` merges all players without an ID into one.
- `GetDistinctId` returns the player's ID in Mixpanel.

## Sign players out

Call `Reset` when a player signs out:

```cpp
Mixpanel->Reset();
```

The plugin ends the session and clears the user ID, the install ID, super properties, timed events, and feature flags. The next session starts within a second with a new install ID. The plugin still sends waiting data for the previous player.

If players can switch accounts between launches, call `Identify` in your game instance's `Init`, after `Super::Init()`.

## Player profiles

Events say what happened. A [profile](https://docs.mixpanel.com/docs/data-structure/user-profiles) says who the player is.

```cpp
const FMixpanelPeople Profile = Mixpanel->GetPeople();
Profile.Set(TEXT("level"), 12);
Profile.SetOnce(TEXT("first_version"), TEXT("1.0"));
Profile.Increment(TEXT("runs"));
Profile.Append(TEXT("last_bosses"), TEXT("golem"));
Profile.Union(TEXT("owned_dlc"), TEXT("winter_pack"));
Profile.Remove(TEXT("active_mods"), TEXT("hd_textures"));
Profile.Unset(TEXT("old_property"));
```

`Delete` removes the whole profile. Mixpanel uses `$name`, `$email`, and `$avatar` as the player's name, email, and picture.

If your game identifies players, call `Identify` first. **Mixpanel does not move an anonymous profile to the identified player.**

## Groups

Count guilds, teams, or matches instead of players. [Group Analytics](https://docs.mixpanel.com/docs/data-structure/group-analytics) is a paid Mixpanel add-on. Create the group key in your Mixpanel project settings first.

```cpp
Mixpanel->SetGroup(TEXT("guild"), TEXT("guild_1234"));
Mixpanel->AddGroup(TEXT("guild"), TEXT("guild_5678"));
Mixpanel->RemoveGroup(TEXT("guild"), TEXT("guild_1234"));
```

The plugin sends the group as a super property. Groups have profiles too. If you have a backend, update them there. Otherwise games overwrite each other's values.

```cpp
Mixpanel->GetGroup(TEXT("guild"), TEXT("guild_1234")).Set(TEXT("league"), TEXT("gold"));
```

## Feature flags

Turn features on for some players, run A/B tests, and change values without an update. [Create a flag](https://docs.mixpanel.com/docs/featureflags) in Mixpanel, then turn on **Use Feature Flags** in the plugin settings.

```cpp
FMixpanelFlags& Flags = Mixpanel->GetFlags();
if (Flags.IsEnabled(TEXT("new_menu"), false))
{
    // ...
}
const double Speed = Flags.GetNumber(TEXT("walk_speed"), 600.0);
const FString Layout = Flags.GetString(TEXT("hud_layout"), TEXT("classic"));
```

The second value is the fallback. You get it if the flags are not loaded or the player is not in the rollout. `IsEnabled` and `GetNumber` also return it if the type does not match.

The plugin loads flags when a session starts, after `Identify` or `Reset`, and when the context changes. It does not load them while tracking is off. To wait for flags, bind **On Flags Loaded** and call `Load`. The event always fires, with `false` if loading fails.

When you first use a flag after loading, the plugin tracks `$experiment_started`. Mixpanel's experiment reports need this event.

Some flags need more context, such as a group or custom properties:

```cpp
const TSharedRef<FJsonObject> Custom = MakeShared<FJsonObject>();
Custom->SetNumberField(TEXT("level"), 12);
const TSharedRef<FJsonObject> Context = MakeShared<FJsonObject>();
Context->SetStringField(TEXT("guild"), TEXT("guild_1234"));
Context->SetObjectField(TEXT("custom_properties"), Custom);
Mixpanel->GetFlags().SetContext(Context);
```

The context lasts until the game quits, even after `Reset`.

## Opt players out

Connect this to an option in your settings menu:

```cpp
Mixpanel->SetTrackingEnabled(false);
```

The plugin saves the choice. It then sends and stores nothing, deletes unsent data, and forgets the install ID. A player who opts in again gets a new one.

Mixpanel keeps the data it already has. To delete the player's profile too, call `Delete` first. This only works online.

```cpp
Mixpanel->GetPeople().Delete();
Mixpanel->SetTrackingEnabled(false);
```

### Ask for consent first

To track only players who agree, turn on **Opt Out by Default** in the plugin settings. Until a player agrees, the plugin sends and stores nothing.

```cpp
if (!Mixpanel->HasTrackingChoice())
{
    // Show your consent screen, then pass on the player's answer
    Mixpanel->SetTrackingEnabled(true);
}
```

# What the plugin sends

### Automatic events

| Event | When | Properties |
| --- | --- | --- |
| `first_launch` | The first session of an install | |
| `session_start` | The game starts, the player opts in, or you call `Reset` | |
| `session_end` | The game quits, or you call `Reset` | `duration_seconds` |
| `$experiment_started` | You first use a [feature flag](#feature-flags) | The flag and its variant |

To stop the first three, turn off **Track Automatic Events** in the plugin settings. To count sessions with them, see [Sessions](https://docs.mixpanel.com/docs/features/sessions).

### Properties on every event

| Property | Value |
| --- | --- |
| `source` | `editor`, `steam` for a packaged build launched by Steam, or `standalone` |
| `$os`, `$os_version` | Platform, such as `Windows` and `Windows 11 (25H2)` |
| `$manufacturer`, `$model` | Device on Android, iOS, and Steam Deck |
| `$screen_width`, `$screen_height` | The game's resolution at launch |
| `$app_version_string` | **Project Settings > Description > Project Version** |
| `mp_lib`, `$lib_version` | `unreal` and the version of this plugin |
| `$device_id` | The random install ID |
| `distinct_id` | `$device:<install ID>`, or the user ID after `Identify` |
| `$user_id` | The user ID, after `Identify` |
| `$insert_id`, `time` | Let Mixpanel drop duplicates and order events |
| `token` | The project token |

### Other data

Profile updates carry the token, the player's or group's ID, and what you set. Loading feature flags sends the token, the player's IDs, your context, and the plugin version.

The plugin reads no hardware or advertising IDs. Mixpanel derives no location unless you turn on **Geolocate by Ip** or track a property named `ip`.

# Offline behavior and storage

| What happens | What the plugin does |
| --- | --- |
| No connection, or Mixpanel is busy | Keeps the data and tries again, with a growing delay of up to five minutes |
| Mixpanel rejects the data | Drops the batch and logs a warning |
| More than 500 events, profile updates, or group updates wait | Drops the oldest |
| An event or update reaches 1 MB | Leaves it out and logs a warning |

The plugin saves waiting data once a second and sends it first on the next launch. A crash loses about the last second.

- **Events:** The plugin sends the last batch again on the next launch. Mixpanel drops the copy. If the computer's clock runs ahead, copies can remain.
- **Profile updates:** The plugin sends updates from the last 10 seconds on the next launch. If the connection breaks at the wrong moment, an `Increment` or `Append` can count twice.

Mixpanel does not store events that arrive more than five days late.

| Platform | Install ID and opt-out | Folder for files |
| --- | --- | --- |
| Windows | Registry: `HKEY_CURRENT_USER\Software\<Store Id>\<Project>\Mixpanel` | `%LOCALAPPDATA%` |
| macOS | `~/Library/Application Support/Epic/<Store Id>/KeyValueStore.ini` | `~/Library/Application Support/Epic` |
| Linux | `~/.config/Epic/<Store Id>/KeyValueStore.ini` | `~/.config/Epic` |
| iOS | User defaults | The app's `Library/Application Support/Epic` |
| Android | Shared preferences | The engine's root folder |

The files are `<Store Id>/<Project>/mixpanel-*.json` in that folder. `<Project>` is the name of your `.uproject` file.

# Reference

## Project settings

**Edit > Project Settings > Plugins > Mixpanel**

| Setting | Default | Description |
| --- | --- | --- |
| Project Token | empty | The token of your Mixpanel project. Without it, tracking is off. |
| Development Project Token | empty | The token for the editor and all builds except Shipping |
| Api Host | `https://api.mixpanel.com` | The API host of your project's region |
| Track in Editor | off | Track in the editor, too |
| Track Automatic Events | on | Track `first_launch`, `session_start`, and `session_end` |
| Opt Out by Default | off | Track only players who opt in |
| Geolocate by Ip | off | Let Mixpanel derive the location from the player's IP address |
| Use Feature Flags | off | Load [feature flags](#feature-flags) |
| Flag Lookup | Network Only | **Network Only** uses only variants from Mixpanel. **Network First** falls back to stored variants. **Stored First** uses stored variants until Mixpanel answers. |
| Stored Flags Lifetime Hours | 24 | How long stored variants stay valid |
| Store Id | empty | The name for data stored on the device. Defaults to the Company Name, then to the name of the `.uproject` file. If this name or the name of the `.uproject` file changes after release, players get a new ID and lose their opt-out. |

## Blueprint nodes

All nodes are in the **Mixpanel** category. If a node runs too early, it does nothing and logs a warning.

| Node | Description |
| --- | --- |
| Mixpanel Track Event | Tracks an event with string properties |
| Mixpanel Track Event With Property | Tracks an event with one string property |
| Mixpanel Track Event (Typed) | Tracks an event with string, number, and boolean properties |
| Mixpanel Track Event (Values) | Tracks an event with properties of any type |
| Mixpanel Flush | Sends all waiting data now |
| Mixpanel Identify | Links events to a user |
| Mixpanel Reset | Signs the player out |
| Mixpanel Get Distinct Id | The player's ID in Mixpanel |
| Mixpanel Get Install Id | The anonymous ID of this install |
| Mixpanel Get User Id | The ID passed to Identify |
| Mixpanel Set Super Property | Adds a string to every event |
| Mixpanel Set Super Property (Number) | Adds a number to every event |
| Mixpanel Set Super Property (Bool) | Adds a boolean to every event |
| Mixpanel Set Super Property (Value) | Adds a value of any type to every event |
| Mixpanel Clear Super Property | Removes a super property |
| Mixpanel Clear Super Properties | Removes all super properties |
| Mixpanel Time Event | Starts timing an event |
| Mixpanel Clear Timed Event | Stops timing an event |
| Mixpanel Set Tracking Enabled | Opts the player in or out |
| Mixpanel Is Tracking Enabled | Whether the player allows tracking |
| Mixpanel Has Tracking Choice | Whether the player has opted in or out before |

**Profile**

| Node | Description |
| --- | --- |
| Mixpanel Set Profile Property | Sets a property |
| Mixpanel Set Profile Property Once | Sets a property that does not exist yet |
| Mixpanel Increment Profile Property | Adds to a number |
| Mixpanel Append to Profile List | Adds a value to a list |
| Mixpanel Union Profile List | Adds new values to a list |
| Mixpanel Remove from Profile List | Removes a value from a list |
| Mixpanel Unset Profile Property | Removes a property |
| Mixpanel Delete Profile | Deletes the profile |

**Groups**

| Node | Description |
| --- | --- |
| Mixpanel Set Group | Sets the player's group |
| Mixpanel Add Group | Adds a group |
| Mixpanel Remove Group | Removes a group |
| Mixpanel Set Group Property | Sets a property |
| Mixpanel Set Group Property Once | Sets a property that does not exist yet |
| Mixpanel Union Group List | Adds new values to a list |
| Mixpanel Remove from Group List | Removes a value from a list |
| Mixpanel Unset Group Property | Removes a property |
| Mixpanel Delete Group Profile | Deletes the profile |

**Feature flags**

| Node | Description |
| --- | --- |
| Mixpanel Are Flags Ready | Whether feature flags are loaded |
| Mixpanel Is Flag Enabled | Whether a boolean flag is on |
| Mixpanel Get Flag Value (String) | A flag's value as a string |
| Mixpanel Get Flag Value (Number) | A flag's value as a number |
| Mixpanel Get Flag Variant | A flag's full variant |
| Mixpanel Get All Flag Variants | All variants of the player |
| Mixpanel Load Flags | Loads the flags again |
| Mixpanel Set Flags Context | Sets the context for evaluating flags |

To bind **On Flags Loaded**, use the **Get Mixpanel Subsystem** node.

**Values**

| Node | Description |
| --- | --- |
| To Mixpanel Value (String) | From a string |
| To Mixpanel Value (Name) | From a name |
| To Mixpanel Value (Float) | From a float |
| To Mixpanel Value (Integer) | From an integer |
| To Mixpanel Value (Integer64) | From a 64-bit integer |
| To Mixpanel Value (Byte) | From a byte |
| To Mixpanel Value (Boolean) | From a boolean |
| To Mixpanel Value (String Array) | From strings |
| To Mixpanel Value (Name Array) | From names |
| To Mixpanel Value (Float Array) | From floats |
| To Mixpanel Value (Integer Array) | From integers |
| To Mixpanel Value (Integer64 Array) | From 64-bit integers |
| To Mixpanel Value (Byte Array) | From bytes |
| To Mixpanel Value (Boolean Array) | From booleans |
| To Mixpanel Value (Object) | From a map |
| Mixpanel Value to String | To a string |
| Mixpanel Value to Number | To a number |
| Mixpanel Value to Boolean | To a boolean |

## C++ API

`UMixpanelSubsystem` is a game instance subsystem in `MixpanelSubsystem.h`.

| Function | Description |
| --- | --- |
| `Get(WorldContextObject)` | The subsystem, or null |
| `Track(EventName, Properties)` | Tracks an event |
| `Track(EventName, PropertyName, PropertyValue)` | Tracks an event with one property |
| `Flush()` | Sends all waiting data now |
| `Identify(UserId)` | Links events to a user |
| `Reset()` | Signs the player out |
| `SetSuperProperty(Name, Value)` | Adds a property to every event |
| `ClearSuperProperty(Name)` | Removes a super property |
| `ClearSuperProperties()` | Removes all super properties |
| `TimeEvent(EventName)` | Starts timing an event |
| `ClearTimedEvent(EventName)` | Stops timing an event |
| `GetPeople()` | The player's profile: `Set`, `SetOnce`, `Increment`, `Append`, `Union`, `Remove`, `Unset`, and `Delete` |
| `SetGroup(Key, Id)`, `AddGroup(Key, Id)`, `RemoveGroup(Key, Id)` | The player's groups |
| `GetGroup(Key, Id)` | A group's profile: `Set`, `SetOnce`, `Union`, `Remove`, `Unset`, and `Delete` |
| `GetFlags()` | Feature flags: `AreReady`, `IsEnabled`, `GetNumber`, `GetString`, `GetValue`, `GetVariant`, `GetAllVariants`, `Load`, and `SetContext` |
| `OnFlagsLoaded` | Fires when feature flags load or fail to load |
| `SetTrackingEnabled(bEnabled)` | Opts the player in or out |
| `IsTrackingEnabled()` | Whether the player allows tracking |
| `HasTrackingChoice()` | Whether the player has opted in or out before |
| `ReadTrackingChoice(bOutEnabled)` | Reads the saved choice, even before the subsystem exists |
| `GetDistinctId()` | The player's ID in Mixpanel |
| `GetInstallId()` | The anonymous ID of this install |
| `GetUserId()` | The ID passed to `Identify` |
| `DetectSource()` | The value of the `source` property |

Values can be strings, names, numbers, booleans, arrays of them, `FJsonValue`, or `FJsonObject`. Send long IDs as strings. Mixpanel may round long numbers.

## Console and command line

| Switch | Description |
| --- | --- |
| `Mixpanel.Enabled` | Console variable. `-1` automatic (default), `0` off, or `1` on, even in the editor and on dedicated servers. The player's choice always wins. |
| `Log LogMixpanel Verbose` | Logs every event and every request |
| `Log LogMixpanel VeryVerbose` | Also logs the JSON |
| `-MixpanelSource=<name>` | Command line. Replaces the `source` property. |

# Tests

Find the automation tests under **Mixpanel** in **Tools > Session Frontend > Automation**, or run:

```
UnrealEditor-Cmd.exe YourProject.uproject -ExecCmds="Automation RunTests Mixpanel;Quit" -unattended -nullrhi
```

# Known limitations

- Feature flags cannot target runtime events.
- Split-screen players count as one player.
- By default, the plugin does not track dedicated servers. To track them, set `Mixpanel.Enabled=1` under `[ConsoleVariables]` in `Config/DedicatedServerEngine.ini`.
- Blueprint-only projects need the plugin as source. A copy made with `RunUAT BuildPlugin` works in the editor, but not in the packaged game.
- Two running copies of the game share their files. Unsent data can get lost or count twice.
- Development builds write the player's IDs to the log.

# FAQ

**Is this an official Mixpanel SDK?**

No. Mixpanel maintains SDKs for other platforms, such as [Unity](https://github.com/mixpanel/mixpanel-unity) and [Flutter](https://github.com/mixpanel/mixpanel-flutter). Report problems with this plugin [on GitHub](https://github.com/antonlicht/mixpanel-unreal/issues), not to Mixpanel.

**Can I stop tracking an event or property?**

Yes. Hide or drop it in Mixpanel's [Lexicon](https://docs.mixpanel.com/docs/data-governance/lexicon). You do not need to update your game.

**How do I keep testers out of my data?**

Set a [development token](#development-token-optional) and give them a Development build, or call `SetTrackingEnabled(false)` on their machines. To turn tracking off for one run of a Development build, start it with `-dpcvars=Mixpanel.Enabled=0`.

**Why aren't my events showing up?**

Turn on `Log LogMixpanel Verbose` in the editor or a Development build. Then check:

1. The log says `Mixpanel analytics on` when the game starts. If it says `off`, check the token, **Api Host**, **Track in Editor**, and the player's choice.
2. You waited 10 seconds for the plugin to send and a minute for Mixpanel to process.
3. **Project Token** and **Api Host** are right. Mixpanel reports no error if they are wrong.
4. The log does not say `development token` while you look at your live project.
5. The computer's clock is right.
6. The event is within Mixpanel's limits: under 1 MB, fewer than 255 properties, fewer than 255 entries per list or object, and at most three levels deep.

**Why does the log say `HTTP 401` for feature flags?**

Check the token and **Api Host**. Mixpanel also returns it if an EU project has no flags yet.

**Is the project token a secret?**

No. It ships inside your game. Never ship your API secret or a service account.

**Do I need to ask players for permission?**

It depends on your platforms, your players' countries, and your data. Start with [What the plugin sends](#what-the-plugin-sends) and Mixpanel's guide on [protecting user data](https://docs.mixpanel.com/docs/privacy/protecting-user-data).

# Further reading

- [Plugin documentation](https://antonlicht.com/docs/mixpanel-unreal)
- [Changelog](CHANGELOG.md)
- [Mixpanel documentation](https://docs.mixpanel.com/docs/what-is-mixpanel)
- [Events and properties](https://docs.mixpanel.com/docs/data-structure/events-and-properties)
- [Mixpanel ingestion API](https://docs.mixpanel.com/reference/track-event)
- [Plugins in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/plugins-in-unreal-engine)

If you find a bug, open an [issue](https://github.com/antonlicht/mixpanel-unreal/issues) or a pull request.

## License

Copyright (c) 2026 Anton Licht. Released under the [MIT License](LICENSE), which does not cover the Mixpanel logo in `Resources`.

Mixpanel and the Mixpanel logo are trademarks of Mixpanel, Inc. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. This plugin uses the names and the logo only to show what it works with.
