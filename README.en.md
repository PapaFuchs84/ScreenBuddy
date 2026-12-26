<div align="center">

Store edition “ScreenBuddy by FuchsLabs”: [Microsoft Store](https://apps.microsoft.com/detail/9P03461RLGG0) · [notes on the Store edition](docs/STORE-DISTRIBUTION.en.md). [App privacy](https://fuchslabs.duckdns.org/screenbuddy/privacy/) · [Support](https://fuchslabs.duckdns.org/screenbuddy/support/).

**Companion 1.2.0 (release `companion-v1.2.0`):** page transitions are animated on the device (HUD scan, slide, fade; in sync with the display and robust against Wi-Fi jitter); on TVs and large displays hardware bitmaps mean hardly any long draw stalls. Older Companion versions keep working (the PC then renders the intermediate frames). 1.1.2 brought smooth display at up to 60 frames/s; 1.1.1 brought fixes for automatic mode; since 1.1.0 a dark default design and optional automatic mode for the paired PC. Setup, permissions and device-validation limits: [Companion guide](docs/COMPANION.en.md#automatic-mode-companion-110).


<img src="docs/logo/fuchslabs-logo.png" alt="FuchsLabs" width="96"><br>

# ScreenBuddy

New in 2.10.0: [AI Status for Claude Code and Codex](cpp/AI-STATUS.en.md), local hooks with preview/backup and an `ai.*` tile source. Missing measurements remain `n/a`; see [validation and outstanding work](cpp/ai-status-report.md).

AI usage: separate confirmed real-account opt-ins default to off. Claude and Codex read limits using access tokens from Windows login files through unofficial HTTPS endpoints (subject to change, provider tolerance unclear). Configurable receiver port with fallback. See the linked AI Status guide.


[Deutsch](README.md) · **English**

**Your second screen shows what matters to you: system stats, friends, game rankings and news.**

![Version](https://img.shields.io/badge/version-2.20.0-F77F00)
![Platform](https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-14213D)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Status](https://img.shields.io/badge/status-testing-F77F00)
![Languages](https://img.shields.io/badge/languages-Deutsch%20%7C%20English-14213D)
![Licence](https://img.shields.io/badge/licence-MIT-green)

[![Buy me a coffee](https://img.shields.io/badge/☕_Buy_me_a_coffee-PayPal-00457C?style=for-the-badge&logo=paypal&logoColor=white)](https://www.paypal.me/SHerbst84)

<img src="docs/screenshots/en/display-system.png" width="360" alt="System page, light theme">&nbsp;
<img src="docs/screenshots/en/display-friends.png" width="360" alt="Friends list, light theme">

</div>

A Windows app for 3.5-inch USB displays (480 × 320) and HDMI/USB-C secondary screens, including touch. It runs in the background and provides native Windows settings. The C++20 app and installer are one EXE; no Python, WebView2 or Visual C++ redistributable is required.

**New in 2.18.0 – several output devices at the same time:** ScreenBuddy now runs any combination of **serial USB displays** (several are possible), **local monitors** (HDMI/USB, touch per monitor, several are possible) and one **network output** for Companion devices (several phones/TVs, at most 4 clients). Devices are managed as a list under **Display → Output devices** (at most 8 entries; with several USB displays pick fixed COM ports). By default additional local outputs follow the page of the first device (`display.sync`), and each device keeps its own layout. If one device fails, the others keep running; ScreenBuddy retries it every 10 seconds. Old configurations are migrated automatically. [Setup and limits](docs/FEATURES.en.md#several-output-devices-at-the-same-time) · [Changelog](CHANGELOG.en.md)

**New in 2.13.0 (18 November 2026):** Companion 1.2.0 animates **page transitions on the device**; the PC transfers 1 instead of 13–18 frames per transition. On a Redmi 8 frame time p99 drops from 23–24 to 18–21 ms, and stutter under Wi-Fi jitter from up to 21 % to 2–5 %. On a BeyondTV set p99 drops from about 60 to 25–35 ms, frames over 33 ms from almost all to 0–6 per 30 s; live content there stays at about 15 frames/s (1080p decoding). Default animation rate for new installations is 60 frames/s. Store edition: settings from the standalone install are imported on first launch if it has none of its own yet. Measurements (German): [animation rounds](docs/ANIMATION-RUNDEN.md#2130--companion-120) · [Changelog](CHANGELOG.en.md)

**New in 2.12.1 (15 November 2026):** much **smoother animations** and new **page transitions** (default: an HUD scan in the style of the Hardware HUD; alternatively fade, slide or off, **Settings → Display → Animations**). The PC now delivers a steady up to 60 frames/s; on a Redmi 8 with Companion 1.1.2 the displayed rate rises from about 18/23/15 in 2.12.0 to 59/59/58 frames/s (Hardware HUD/AI status/custom view). Game Mode: intro and cockpit in the HUD style, a transition into the game and back; the target-display list tells same-named (re-paired) devices apart and shows connected/offline. Measurement log of all 50 rounds (German): [animation rounds](docs/ANIMATION-RUNDEN.md) · [Changelog](CHANGELOG.en.md)

**New in 2.12.0 (14 November 2026):** an optional **Hardware HUD** for the System page (neon vector graphics, automatically rotating Overview/GPU/CPU pages, layouts for wide, regular and portrait displays), CPU package power in watts from HWiNFO, and a global animation rate under **Settings → Display → Animations**, 5 to 60, default 30 (`display.animation_fps`). It covers visible animation including the Hardware HUD, AI status, Spotify and transitions; static pages retain their own cadence and sensors are not polled more often. The serial USB display transfers in its own thread and no longer slows the Companion. Companion 1.1.1 ships alongside with bug fixes. [Hardware HUD: usage, limits and test status](HARDWARE-HUD-TEST.en.md) · [historical frame-rate analysis](HARDWARE-HUD-FPS-ANALYSE.en.md) · [Changelog](CHANGELOG.en.md)

**New in 2.10.0 (07.11.2026):** plugin pages with a zone layout (manifest v2), density levels, conditional display, cycling zones, tap targets with link consent (off by default), keepout per device, built-in pages on the shared frame, a page editor and a touch target per tile under **Pages → Custom views**. Also the default theme `material-orange`, Spotify “last played” and BF6 entries by ID. The Companion app stays 1.0.3. Hardware and device acceptance only partly live; see the release notes for details. [Release notes 2.10.0](docs/RELEASE-NOTES-2.10.0.md) · [Changelog](CHANGELOG.en.md)

**Game Mode (new in 2.10.0):** game detection, optional logo intro (2.5 s) and a custom view on the selected display, or a permanent page with live data. [Setup, measurement limits and validation](docs/GAME-MODE.en.md).

**P8-4 (local development):** Custom views now offer Claude, Codex and limits tiles using the existing AI renderer. Unknown limits remain `n/a`; AI must be enabled separately. [Usage and port collision](docs/PHASE8-EIGENE-ANSICHTEN.md).

**Custom views (since 2.10.0):** **Pages → Custom views** combines source tiles into saved views with layouts per active display. Offline devices are hidden from editor tabs while their layouts remain stored. [Usage, limits and validation](docs/PHASE8-EIGENE-ANSICHTEN.md).

**New in 2.9.5:** View, Pages and App navigation; **Colors & design under View**, including signed store-theme installation. [Menu and theme guide](docs/NAVIGATION.en.md).

**New in 2.9.4:** tap a streaming movie or series to open its TMDB details in the PC browser; tap Spotify cover art to open the Spotify desktop app. TMDB key application explained with field examples. [Release notes 2.9.4](docs/RELEASE-NOTES-2.9.4.md). New tabs follow browser settings; verified with Chrome on the Windows test PC.

**New in 2.9.3:** PlayStation friends in the combined friends list (badge “P”, online status and current game). Sony offers no official interface for this: the feature uses the NPSSO code of your PlayStation sign-in, is **unofficial**, **optional**, **off by default** and **at your own risk** (Sony may change it at any time or restrict the account). The code is stored DPAPI-encrypted and sent only to Sony; an authorisation code with a dot (`v3.…`) is accepted. [Release notes 2.9.3](docs/RELEASE-NOTES-2.9.3.md).

**New in 2.9.2:** Cupertino: collapsible sidebar and optional inspector; Fluent: page search and Back history; Material: five destinations, subpages and floating save actions for pending changes. System displays also use distinct compositions. Cupertino, Fluent and Material design profiles control shapes, typography, spacing and native interaction feedback as well as colors. [Details and limits](docs/THEMES.md#design-systems-since-292).

All three design systems have paired light/dark palettes, six examples and a native appearance switch that keeps the selected profile.

**In 2.9.1:** three installable store themes, status-dot tooltips, key help with official links, audio device change detection, simulated amplifier for remote playback and selectable bar colors; contrast and brush-cache fixes. [Release notes 2.9.1](docs/RELEASE-NOTES-2.9.1.md).

**New in 2.9.0:** colors & design (match Windows, custom themes with editor, import/export and three example themes), uniform status dots with legend in the navigation, a fair mix of all chosen providers on the streaming page, spectrum amplifier on the Spotify page, Android TV entry for the Companion app and the official TMDB logo; see [Release notes 2.9](docs/RELEASE-NOTES-2.9.md) (German/English).

**New in 2.8.0:** Spotify page (track, cover, touch buttons; [guide](docs/SPOTIFY.en.md)) and a “New on streaming” page with TMDB data; fix for the uninstall guard in test instances. [Release notes 2.8](docs/RELEASE-NOTES-2.8.md) (German/English).

**New in 2.7.0:** several Companion devices at once (synchronised or independent), sortable and hideable plugin pages, signed store preview images, interactive Plugin Workshop; store installations stay disabled until you enable them. [Release notes 2.7](docs/RELEASE-NOTES-2.7.md) (German/English).

## Contents

- [Features](#features)
- [Pictures](#pictures)
- [Quick start](#quick-start)
- [Configuration](#configuration)
- [Supported hardware](#supported-hardware)
- [Building and development](#building-and-development)
- [Project layout](#project-layout)
- [Security and privacy](#security-and-privacy)
- [Testing and feedback](#testing-and-feedback)
- [Documents](#documents)
- [Licence](#licence)

## Features

| Page | Content | Source | Refresh |
|---|---|---|---|
| **System** | CPU (load, clock, temperature, fan), GPU (load, temperature, fan, VRAM), RAM, drive, network with history | Windows APIs, GPU readings via NVIDIA NVML or AMD ADL (available readings depend on the GPU and driver), HWiNFO shared memory | depends on the source: CPU, RAM and network about every second, GPU/HWiNFO about every 2 s |
| **Friends** | Discord, Steam, Xbox and (new in 2.9.3, optional) PlayStation in one list; accounts can be linked manually, matching names are merged automatically (can be switched off); each friend can get your own display name | your own Discord bot, Steam Web API, [OpenXBL](https://xbl.io), PlayStation only via Sony’s unofficial interface (NPSSO code, default: off) | instant / 1 min / 3 min / 2 min |
| **Discord friends** | status, activity, avatar | your own Discord bot | instant |
| **Battlefield 6 · Leaderboard** | the EA friends you add, ranked, with badge, K/D and win rate | [gametools.network](https://api.gametools.network) | 15 min |
| **Football** (new in 2.16.0) | next match with live score and scorers, upcoming matches, table and expected broadcaster for up to five favourite clubs (German leagues 1-3 and Premier League); no club crests | [OpenLigaDB](https://www.openligadb.de) (ODbL 1.0), no login | 1 h, 1 min during matches |
| **FuchsDeck** (new in 2.17.0) | your own key pages: programs, web pages, hotkeys, text, media, Home Assistant, macros, folders, your own PNG/GIF; triggered by touch or an approved Companion app | [description](docs/FEATURES.en.md) | instant |
| **Blog updates** | newest post per blog; the app finds the feed itself | RSS/Atom | 30 min |
| **New on streaming** (new in 2.8.0) | new movies and series of the last 30 days on your chosen streaming services (title, date, movie/series, service) | [TMDB](https://www.themoviedb.org) API, provider data from JustWatch; your own key | 1 h |
| **Home Assistant** | up to 4 sensors (value, unit) or switches (flippable by touch) | Home Assistant REST API | 15 s |
| **Spotify** (new in 2.8.0) | current track with cover and progress, amplifier bars in landscape; with touch previous/pause/next (Premium) | Spotify Web API, [guide](docs/SPOTIFY.en.md) | 4 s |
| **Plugins** | your own pages from reviewed, declarative plugins | plugin store or local manifest | per plugin |

Battlefield 6: EA offers no public stats API; gametools.network is a community service and at times cannot find accounts. The last loaded values then stay, marked with their date. If an account never appears, check data sharing in BF6.

<img src="docs/logo/tmdb.svg" height="14" alt="TMDB logo"> *New on streaming uses the TMDB API: This product uses the TMDB API but is not endorsed or certified by TMDB. Provider data: JustWatch.*

Plus:

- **Native Windows settings window** (Direct2D/DirectWrite, no WebView2) with live preview, page order, connection status per platform and fold-out help next to every key field. The local service at `http://127.0.0.1:8765/` provides the local API, the guide at `/anleitung` and the Plugin Workshop at `/plugin-werkstatt`; the Companion connection runs separately on port 8777.
- **First-run setup without prior knowledge**: detects the display, closes the vendor app if you want, autostart without admin rights. Only the standalone edition disables the vendor app's autostart; in the Store edition you manage it outside the app (Windows Task Scheduler)
- **Plugin store** (from 2.6.0, can be switched off): signed store with checks before installation; plugins stay off until you enable them. More: [Plugin store and plugins](docs/FEATURES.en.md#plugin-store-and-plugins-from-260)
- **Android Companion** (from 2.3.0, several devices from 2.7.0): phone or tablet as an additional display, pairing via QR code or PIN. More: [Companion](docs/FEATURES.en.md#android-companion-app-from-230-multiple-devices-from-270)
- **Design**: six themes (FuchsLabs, Material, Cupertino, Fluent, Vice Sunset, Tactical HUD) each in light or dark, **match Windows** (live), colors adjustable per theme and mode (contrast warning), see [docs/THEMES.md](docs/THEMES.md)
- **Any resolution**: pages are rendered sharply at the real size; wide bars show several pages side by side
- **HDMI/USB-C screens** as borderless fullscreen above the taskbar, optionally with **touch** (swipe or tap to change pages; taps on posts, friends, players and system cards open matching targets); Windows touch assignment checks and setup under **Display**. Details: [touch and update notice](docs/FEATURES.en.md#system-page-touch-and-update-notice-from-220), [touch targets](docs/FEATURES.en.md#touch-targets-and-playtime-from-208)
- **Home Assistant** with sensors and switches: [setup and security notes](docs/FEATURES.en.md#home-assistant-from-210)
- **German or English**: the settings page, display and tray menu can be switched; on first start the language follows Windows
- **Illustrated guide** to click through, easy enough for kids, embedded in the EXE in English and German
- **Step through pages** with a button (Companion page of the settings): [description](docs/FEATURES.en.md#browse-views-from-204)
- **Update notice** (standalone edition, can be turned off): reports a new GitHub version at most once a day, but never installs by itself
- **Single EXE** (standalone edition) for installation, updates and uninstallation
- **Store edition**: updates and uninstallation through Windows/Microsoft Store, data in the package's `LocalState`; no GitHub update check

## Pictures

| Display | |
|---|---|
| <img src="docs/screenshots/en/display-bf6-dark.png" width="380" alt="Battlefield 6 leaderboard, dark theme"> | <img src="docs/screenshots/en/display-blogs-dark.png" width="380" alt="Blog updates, dark theme"> |
| Battlefield 6 leaderboard (dark) | Blog updates (dark) |

| Settings window (2.10.0, default Material Orange design) | |
|---|---|
| <img src="docs/screenshots/2.10/en/01-uebersicht.png" width="380" alt="Settings window, overview with live preview"> | <img src="docs/screenshots/2.10/en/12-zonen-editor.png" width="380" alt="Zone editor for plugin pages"> |
| Overview with live preview | Zone editor (plugin pages, new in 2.10.0) |
| <img src="docs/screenshots/2.10/en/10-eigene-ansichten.png" width="380" alt="Custom views: combine tiles into your own pages"> | <img src="docs/screenshots/2.10/en/07-game-mode.png" width="380" alt="Game Mode settings"> |
| Custom views (tiles, grid, touch targets) | Game Mode: game detection, intro, target display |
| <img src="docs/screenshots/2.10/en/06-ki-status.png" width="380" alt="AI status with Claude and Codex cards"> | <img src="docs/screenshots/2.10/en/09-spotify.png" width="380" alt="Spotify settings with last played track"> |
| AI status (Claude Code, Codex) | Spotify, with “last played” and cover tap |

<p align="center"><img src="docs/screenshots/2.10/game-mode-intro.gif" width="480" alt="Game Mode intro: logo animation when a game starts"><br>Game Mode intro when a game starts (2.5 s)</p>

All pictures show sample data from a test instance. The display pictures above are partly from earlier versions.

## Quick start

1. Install the Store edition from the [Microsoft Store](https://apps.microsoft.com/detail/9P03461RLGG0). Alternatively download the standalone edition **ScreenBuddy.exe** from the [latest release](https://github.com/PapaFuchs84/ScreenBuddy/releases/latest): use it only as a trusted, signed and timestamped delivery (file properties → Digital Signatures) and additionally verify it against `SHA256SUMS.txt`. Some earlier standalone releases were unsigned (historical). Steps 3 to 5 describe the standalone edition. The Companion app for Android is a separate download (see the release page for its version).
2. Use Windows 10/11 x64. From version 2.5 onwards **no** Microsoft Edge WebView2 runtime is required; the earlier version 2.3.0 still needs it.
3. Connect the display, run the EXE and complete the installer. Default location: `%LOCALAPPDATA%\FuchsLabs\USB-Display`, without administrator rights.
4. On first setup, settings open in their own Windows window. Choose **EN** with the **DE | EN** switch at the top right of the settings window, then **Save & apply**.
5. Configure pages and data sources. Reopen settings by double-clicking the fox tray icon, via its **Open settings** menu entry, or by starting the installed app again. Closing the settings window leaves the display running; use **Quit** in the tray to stop it.

The installer can import Version 1.x settings and retains the old folder with a `-1.x-alt` suffix. Updates keep an existing destination configuration. Back up the EXE, `config.toml` and `companion.json` before every upgrade. The illustrated guide opens in your default browser via **Open guide** in the ScreenBuddy icon menu and is embedded in the EXE.

For an HDMI/USB-C touchscreen, choose the intended monitor under **Display**. If taps appear on another screen, select **Assign touchscreen**, press Enter to skip other screens, and touch the intended touchscreen. Then select **Check again**. A USB touch connection is required. See [HDMI/USB-C and touch](cpp/README.md#hdmiusb-c-and-touch).

### Logins for the data sources

| Source | What you need | Cost |
|---|---|---|
| Discord | your own bot in the [Developer Portal](https://discord.com/developers/applications) with *Presence Intent* and *Server Members Intent*, invited to your server | free |
| Steam | a [Steam Web API key](https://steamcommunity.com/dev/apikey) and your profile link; friends list set to “Public” | free |
| Xbox | a key from [OpenXBL](https://xbl.io) | free tier |
| PlayStation (optional, unofficial) | the NPSSO code of your PlayStation sign-in; expires after about two months, works like a password, use at your own risk | free |
| Battlefield 6 | just your friends' EA IDs | free |
| CPU temperature, fan and CPU watts | [HWiNFO64](https://www.hwinfo.com/) with shared-memory output enabled and suitable sensors, set up with `hwinfo-einrichten.bat` | free; in the free edition shared memory is limited to 12 hours according to the [HWiNFO licence overview](https://www.hwinfo.com/licenses/) |

An automatic EA friend list is deliberately not included (no official API). PlayStation friends are only available through Sony’s unofficial interface (NPSSO code, at your own risk; Sony may change it at any time or restrict the account). It is optional and off by default.

## Configuration

Everything can be set on the settings page. The regular installation of the standalone edition stores `config.toml` and `usb-display.log` in `%LOCALAPPDATA%\FuchsLabs\USB-Display`; the Store edition uses the package's `LocalState` folder. Custom `-c` and `--log` paths override this. An excerpt:

```toml
[display]
output = "serial"          # "serial" = 3.5" USB display, "monitor" = HDMI/USB-C screen
orientation = "landscape"  # also reverse_landscape, portrait, reverse_portrait
brightness = 90
page_seconds = 15
pages = ["system", "friends", "discord", "bf6", "rss", "streaming", "homeassistant", "spotify"]   # order
theme = "dunkel"           # "dunkel" (FuchsLabs), "hell", "material-dunkel", "cupertino-hell", ... or "windows"
touch = true               # only with output = "monitor"

[bf6]
enabled = true
players = ["FuchsKumpel", "Lena_Sniper@psn"]

[rss]
enabled = true
feeds = ["https://www.theverge.com/"]

[streaming]
enabled = true
region = ""                # empty = German: DE, English: US
providers = ["8|Netflix", "337|Disney+"]   # TMDB provider IDs; the key is stored encrypted in api_key

[spotify]
enabled = true
client_id = ""             # client ID of your Spotify developer app

[homeassistant]
enabled = true
url = "http://homeassistant.local:8123"
entities = ["sensor.living_room_temperature", "light.floor_lamp"]

[ui]
language = "en"            # "de" or "en"
```

Tokens and keys are only stored encrypted (`dpapi:…`). All keys with their defaults are described in [`DOKUMENTATION.md`](DOKUMENTATION.md#4-konfigurationsdatei) (German).

### Command line

| Option | Effect |
|---|---|
| `-c FILE` | use a different configuration file |
| `--demo` | show all pages with sample data |
| `--no-lcd` | start without a display (for testing the settings page) |
| `--preview FOLDER` | also save every frame as PNG |
| `--log FILE`, `-v` | log to a file, verbose |

## Supported hardware

| Device | Connection | Note |
|---|---|---|
| 3.5" USB display 480 × 320 (“revision A”) | USB (serial, 115200 baud) | found automatically; COM port can be set by hand |
| Second screen of any size (example in the tests: 1920 × 720) | HDMI or USB-C (DisplayPort) | borderless full screen on the chosen screen, optional touch |
| Android phone or tablet (Android 8+) | Wi-Fi/USB tethering, Companion app | several devices possible |
| GPU stats | NVIDIA (NVML) or AMD (ADL), each with its driver | available readings depend on the GPU and driver; missing values show “–” |

## Building and development

Requirements: Windows x64, Visual Studio Build Tools 2022 with C++/Windows SDK and CMake/Ninja, plus a bootstrapped vcpkg checkout at `%USERPROFILE%\FuchsLabs\vcpkg`.

```bat
git clone https://github.com/PapaFuchs84/ScreenBuddy.git
cd ScreenBuddy\cpp
build.bat nopause
```

The C++ build installs dependencies from the pinned vcpkg manifest/overlay, builds Release, runs core, plugin, monitor, Companion and isolated installer checks, and writes `cpp\dist\ScreenBuddy.exe` locally. The root `build.bat` belongs to the historical Python 1.x version. See [C++ build notes](cpp/README.md#build), [architecture](docs/ARCHITEKTUR.md) (German) and the [contribution guide](CONTRIBUTING.en.md).

App translations are in `cpp/src/i18n.cpp`, native page text under `cpp/src/ui_page_*.cpp`. WebView2 files remain only under `cpp/third_party/webview2` and are not linked; `/` no longer serves HTML settings.

## Design

ScreenBuddy follows the FuchsLabs brand guideline "Rute": mark, colours, Commissioner typeface and app icon live in [`branding/`](branding/) (SVG sources, generator `branding/tools/build_assets.py`). ScreenBuddy's app colour is petrol teal `#0092AB`; light and dark follow the Windows setting. The Android app is called **ScreenBuddy Companion** (package id `de.fuchslabs.display` stays so updates keep working). Details: [docs/BRANDING.md](docs/BRANDING.md).

## Project layout

| Path | Purpose |
|---|---|
| `cpp/src/` | C++ application, display output, data sources, native settings host and installer |
| `cpp/res/` | Embedded guides, icon and version resources |
| `cpp/tests/` | C++ checks |
| `cpp/overlay-ports/`, `cpp/vcpkg.json` | Dependency versions and D++ build settings |
| `cpp/TESTPROTOKOLL.md` | Local Windows/display validation record |
| `android/` | Android companion app ("ScreenBuddy Companion") |
| `branding/` | Brand guideline "Rute": logo, icons, typeface, generators |
| `docs/` | Technical documentation, see the [overview](docs/README.md) (German) |
| Root `*.py`, root `build.bat`, `anleitung/` | Historical Python 1.x sources and generation of the current DE/EN guide |

## Security and privacy

- Runs **without admin rights**, no telemetry, no account. Besides the data sources you set up, the plugin/theme catalogue (can be switched off) can cause network access. The standalone edition queries the public GitHub releases for the update notice (can be turned off; at most once a day, no key); updates of the Store edition are managed by Microsoft.
- Credentials are stored encrypted with **Windows DPAPI**, never logged and never sent to the browser.
- The local service is **only reachable on `127.0.0.1`** and protected against DNS rebinding, CSRF and framing by other sites.
- HTTPS connections verify certificates. Home Assistant and RSS can use configured HTTP addresses (Home Assistant assumes HTTP when no scheme is given); the Companion uses TLS with certificate pinning. Packages are pinned to exact versions.

Historical Python 1.x review: [`SICHERHEITSREVIEW.md`](SICHERHEITSREVIEW.md) (German); it is not a complete C++ audit. Current test status for 2.12.0: [Hardware HUD test page](HARDWARE-HUD-TEST.en.md#limits-and-test-status) and [changelog](CHANGELOG.en.md). Earlier validation: the [test record](cpp/TESTPROTOKOLL.md) (German) has the entry “Release 2.9.4” (31 October 2026); the 2.9.x release notes are listed under [Documents](#documents). Report a vulnerability as described in [`SECURITY.en.md`](SECURITY.en.md), please not as a public issue.

## Testing and feedback

The app is in testing. Please report bugs and ideas via **Issues → New issue** using the “Bug report” or “Idea or feedback” forms. Where to find the log `usb-display.log` and what must never be sent: [`TESTPHASE.en.md`](TESTPHASE.en.md).

**Validation of 2.9.4:** release build and automated suites green (3327 core checks), two installer checks, 39 app integration and 17 multiple-device checks. After upgrading the Windows test PC, real Redmi ADB taps opened correct new Chrome tabs for a movie/series and restored Spotify via cover art. TMDB help visually checked in DE/EN. Original configuration restored byte-identically. Physical finger input, Pixel/TV and other browsers not tested. [Details](docs/RELEASE-NOTES-2.9.4.md).

**Validation of 2.9.3:** release build green with all built-in suites (among them 1357 core, 119 TMDB, 251 plugin, 127 store, 140 transport, 135 settings and 361 Companion checks, plus two installer checks); the EXE reports 2.9.3; on the real system COM7 was connected and the Companion server started, Redmi and Android TV showed pages (adb screenshots). PlayStation live returned one account with a fresh code. **Not verified:** PlayStation status/game on the devices, store install/update through the UI, and physical acceptance. Details and limits: [test record](cpp/TESTPROTOKOLL.md) (German). Previous state: [release notes 2.8](docs/RELEASE-NOTES-2.8.md) (1,507 checks). Earlier results: [history](docs/PRUEFSTAND-HISTORIE.md) (German).

## Documents

All documents by audience (German): [`docs/README.md`](docs/README.md). The most important ones:

| File | Content |
|---|---|
| [`README.md`](README.md) | this README in German |
| [`docs/FEATURES.en.md`](docs/FEATURES.en.md) | features in detail ([Deutsch](docs/FUNKTIONEN.md)) |
| [`docs/PLUGIN-SYSTEM.en.md`](docs/PLUGIN-SYSTEM.en.md) | plugin guide ([Deutsch](docs/PLUGIN-SYSTEM.md)), [tutorial](docs/PLUGIN-TUTORIAL.en.md), [store terms](docs/PLUGIN-STORE-TERMS.md) |
| [`docs/GAME-MODE.en.md`](docs/GAME-MODE.en.md) | Development Game Mode: setup and measurement limits ([Deutsch](docs/GAME-MODE.md)) |
| [`HARDWARE-HUD-TEST.en.md`](HARDWARE-HUD-TEST.en.md) | Hardware HUD and animation rate (new in 2.12.0; [Deutsch](HARDWARE-HUD-TEST.md)) |
| [`docs/COMPANION.en.md`](docs/COMPANION.en.md) | Companion setup ([Deutsch](docs/COMPANION.md)) |
| [`docs/RELEASE-NOTES-2.10.0.md`](docs/RELEASE-NOTES-2.10.0.md) | release notes for the earlier version 2.10.0 (German/English) |
| [`docs/RELEASE-NOTES-2.9.5.md`](docs/RELEASE-NOTES-2.9.5.md) | release notes 2.9.5 (German/English; earlier: [2.9.4](docs/RELEASE-NOTES-2.9.4.md), [2.9.2](docs/RELEASE-NOTES-2.9.2.md), [2.9.1](docs/RELEASE-NOTES-2.9.1.md), [2.9](docs/RELEASE-NOTES-2.9.md)) |
| [`CHANGELOG.en.md`](CHANGELOG.en.md) | changes per version ([Deutsch](CHANGELOG.md)) |
| [`CONTRIBUTING.en.md`](CONTRIBUTING.en.md) | contributing ([Deutsch](CONTRIBUTING.md)) |
| [`SECURITY.en.md`](SECURITY.en.md) | reporting vulnerabilities ([Deutsch](SECURITY.md)) |
| [`TESTPHASE.en.md`](TESTPHASE.en.md) | feedback during testing ([Deutsch](TESTPHASE.md)) |
| [`DOKUMENTATION.md`](DOKUMENTATION.md) | full reference (German) |
| [`ANLEITUNG.md`](ANLEITUNG.md) | quick start for users (German) |
| [`docs/ARCHITEKTUR.md`](docs/ARCHITEKTUR.md) | architecture for developers (German) |

## Support

Like the app? FuchsLabs appreciates a coffee: [☕ paypal.me/SHerbst84](https://www.paypal.me/SHerbst84)

## Licence

The code is released under the [MIT License](LICENSE), © 2026 FuchsLabs. The name and fox-head logo are excluded ([TRADEMARKS.md](TRADEMARKS.md)). Third-party components retain their own licences ([THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)).

Battlefield, Discord, Steam, Xbox and PlayStation are trademarks of their respective owners. FuchsLabs is not affiliated with them.
