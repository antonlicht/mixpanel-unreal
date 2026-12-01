<div align="center">
  <img src="Resources/Icon128.png" width="96" height="96" alt="">
  <h1>Mixpanel for Unreal Engine</h1>
  <p>Unofficial Unreal Engine tracking SDK for Mixpanel Analytics developed and maintained by Anton Licht</p>
</div>

> [!IMPORTANT]
> This is a third-party plugin by **[Anton Licht](https://antonlicht.com)**. Mixpanel, Inc. and Epic Games, Inc. do not develop, endorse, or support it.

##### [v3.1.0](https://github.com/antonlicht/mixpanel-unreal/releases/tag/v3.1.0) - Unreal Engine 5.8 - [Documentation](https://antonlicht.com/docs/mixpanel-unreal) - [Changelog](CHANGELOG.md)

# Introduction

Connect your Unreal Engine game to [Mixpanel](https://docs.mixpanel.com/docs/what-is-mixpanel). The plugin talks to Mixpanel's HTTP API, has no third-party dependencies, and works from C++ and Blueprint. It supports:

- Events with properties, super properties, and timers
- Player identification and profiles
- Groups
- Feature flags
- Opt-in and opt-out
- Offline storage of unsent data

# Compatibility

| | |
| --- | --- |
| **Engine** | Built and tested with Unreal Engine 5.8. Other versions are untested. |
| **Platforms** | Built and tested on Windows (Win64). Other platforms are untested. |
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

Open **Edit > Project Settings > Plugins > Mixpanel** and paste your token into **Project Token**. The plugin starts with your game.

Set **Api Host** to the region of your Mixpanel project:

| Region | Api Host |
| --- | --- |
| US (default) | `https://api.mixpanel.com` |
| EU | `https://api-eu.mixpanel.com` |
| India | `https://api-in.mixpanel.com` |

> [!WARNING]
> If the region is wrong, Mixpanel does not store your events and reports no error.

Before your first release, set a [store ID](https://antonlicht.com/docs/mixpanel-unreal/project-setup#choose-a-store-id). To keep tests out of your live data, set a [development token](https://antonlicht.com/docs/mixpanel-unreal/project-setup#keep-test-data-separate).

## 3. Send data

In Blueprint, call **Mixpanel Track Event** in **BeginPlay** or later. In C++:

```cpp
#include "MixpanelSubsystem.h"

if (UMixpanelSubsystem* Mixpanel = UMixpanelSubsystem::Get(this))
{
    // Track with event name
    Mixpanel->Track(TEXT("level_started"));

    // Track with event name and one property
    Mixpanel->Track(TEXT("plan_selected"), TEXT("plan"), TEXT("premium"));
}
```

For all nodes and functions, see [Events](https://antonlicht.com/docs/mixpanel-unreal/events) and the [reference](https://antonlicht.com/docs/mixpanel-unreal/reference).

## 4. Check for success

The plugin sends nothing from the editor unless you turn on **Track in Editor** in the plugin settings. Turn it off again afterwards, unless you use a development token.

Open the console, run `Log LogMixpanel Verbose`, and trigger an event. The plugin sends events every 10 seconds. The Output Log then shows:

```
LogMixpanel: Verbose: Queued level_started (1 waiting)
LogMixpanel: Verbose: Posting 1 events
LogMixpanel: Verbose: Mixpanel received a batch of 1 events.
```

[Open Events in Mixpanel](https://mixpanel.com/report/events) to see them arrive. This takes about 60 seconds. If nothing arrives, see [Debugging](https://antonlicht.com/docs/mixpanel-unreal/debugging).

# Documentation

| Topic | Content |
| --- | --- |
| [Project setup](https://antonlicht.com/docs/mixpanel-unreal/project-setup) | Store ID, development token, config file, and shutdown time |
| [Events](https://antonlicht.com/docs/mixpanel-unreal/events) | Events, timers, and super properties |
| [Players](https://antonlicht.com/docs/mixpanel-unreal/players) | Identification, sign-out, and profiles |
| [Groups](https://antonlicht.com/docs/mixpanel-unreal/groups) | Groups and group profiles |
| [Feature flags](https://antonlicht.com/docs/mixpanel-unreal/feature-flags) | Flags, loading, and context |
| [Privacy](https://antonlicht.com/docs/mixpanel-unreal/privacy) | Opt-out, consent, and location |
| [What the plugin sends](https://antonlicht.com/docs/mixpanel-unreal/data) | Automatic events and properties |
| [Offline and storage](https://antonlicht.com/docs/mixpanel-unreal/offline) | Retries, limits, and where data is stored |
| [Debugging](https://antonlicht.com/docs/mixpanel-unreal/debugging) | Logging, tests, and known limitations |
| [Reference](https://antonlicht.com/docs/mixpanel-unreal/reference) | Settings, C++ API, and Blueprint nodes |

Report problems with this plugin as an [issue](https://github.com/antonlicht/mixpanel-unreal/issues) here, not to Mixpanel.

# License

Copyright (c) 2026 Anton Licht. Released under the [MIT License](LICENSE), which does not cover the Mixpanel logo in `Resources`.

Mixpanel and the Mixpanel logo are trademarks of Mixpanel, Inc. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. This plugin uses the names and the logo only to show what it works with.
