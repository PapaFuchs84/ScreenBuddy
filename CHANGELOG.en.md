# Changelog – ScreenBuddy

[Deutsch](CHANGELOG.md) · **English**

All notable changes to the app. Format based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), versions follow [SemVer](https://semver.org/).

## [2.20.0] - 2026-12-26

- **New "Rute" design (FuchsLabs brand guideline):** new app icon and logo (three displays, mark with a fox tail), colours and Commissioner typeface per guideline, app colour petrol teal `#0092AB`. Applies to the window, web UI, installer, tray icon and Store logos. The default theme is "FuchsLabs" (dark).
- **The companion is now called "ScreenBuddy Companion"** and follows the same design (header in tile colour, light/dark by system, new info line with version and homepage). Package id unchanged.
- Guide wording: "ScreenBuddy icon" instead of "fox icon".
- **Theming slimmed down:** six themes (FuchsLabs, Material, Cupertino, Fluent, Vice Sunset, Tactical HUD), each in light and dark, plus "Match Windows". Colours can be adjusted per theme and mode (`display.theme_colors`). Removed: theme store, theme editor with import/export and the "set new default?" prompt. Old settings (`eigen`, `custom:<id>`, legacy keys) are converted automatically on start; Vice and Tactical get new light variants. See [Themes](docs/THEMES.md).

## [2.19.1] - 2026-12-16

**Test status 2.19.1:** release checks (Run-ReleaseChecks.ps1) with a new test for a screen reported late (simulated only). Not tested: real restart with a second monitor, real displays, Companion devices.

- **Fixed:** a secondary screen stayed empty after autostart until ScreenBuddy was restarted. The app now looks for the screen again on every connection attempt (every 10 seconds) and rebuilds the output when resolution or arrangement changes.

## [2.19.0] - 2026-12-12

**Test status 2.19.0:** release checks (Run-ReleaseChecks.ps1) and an isolated test instance with a dummy game. Not tested: real game (FPS), real displays, Companion devices.

- **Game Mode as a permanent page:** under Pages › Game-Mode the switch is now a mode: Off, Game-Mode or Permanent page. The permanent page stays in the rotation and shows game logo, FPS, frametime, session time and ping live; with no game it shows 

**Test status 2.18.1:** all 27 release checks (Run-ReleaseChecks.ps1) pass, results identical to 2.18.0. Isolated test instance with Game Mode: game detection, settings page and clean shutdown checked. Not tested: real displays, Companion devices, football ticker, Android (Companion unchanged).

- **Less background load:** Game Mode detection takes 14 instead of 36 ms per pass on average (440 processes); idle load with Game Mode was 4 instead of 8 % of one CPU core in a test instance. Graphics-memory query, log file and RSS processing put less load on the system.
- **Companion:** Each frame sent no longer gets a full image copy (saves up to 16 MB per frame on large displays).
- **Internal:** Safe file access lives once in safe_fs.h instead of four times; behaviour unchanged.

## [2.18.0] - 2026-12-09

- **Several output devices at the same time:** ScreenBuddy runs any combination of serial USB displays (several are possible), local monitors (HDMI/USB, touch per monitor, several are possible) and one network output for Companion devices (several phones/TVs, at most 4 clients). Devices are listed under **Display → Output devices** with an editor, COM/monitor selection and a recommendation to use fixed COM ports.
- **Configuration:** `[meta] config_version = 2` and `display.outputs` (each entry has `id`, `type`, `port` or `monitor`, `orientation`, `brightness`, `touch`, `reset_on_start`, `keepout`). Old configurations are migrated automatically; on saving, the first entry is mirrored to `display.output`, `port` and `monitor` (downgrade).
- **`display.sync`** (default on): additional local outputs follow the page of the first one, with their own layout per device; off: each output has its own page rotation.
- **Game Mode:** `game_mode.target_displays` (`all`, `primary`, `network` or layout IDs) as a checkbox list; `target_display` remains as an alias.
- **Fault isolation:** a failed device does not stop the others; ScreenBuddy reconnects it every 10 seconds.
- The editor for custom views shows one tab per device.
- **Limits:** at most 8 outputs and 1 network entry, no COM port or monitor twice (only one USB display with `AUTO`); a COM port belongs to one process; serial displays on one hub share its USB bandwidth (slower animations); Windows decides the touch assignment; changes to the device list need a restart.

## 2.17.3 – 2026-12-07

- **More reliable Battlefield 6 leaderboard:** the last valid values are saved and survive a restart. If gametools.network returns nothing, the row shows them dimmed with their date (“Updated …”).
- An unknown account is no longer reported as “source unavailable”; far fewer requests per refresh; the reason is written to the log.
- A wrong or outdated player ID is corrected by name and replaced in the settings.
- Lookups also send the EA account ID, which finds accounts that are missing by player ID alone. Entries may be `Name#ID#AccountID`.

## [2.17.2] - 2026-12-07

- **FuchsDeck**: the deck page follows the colour design like the other pages (top bar, background, font, key shape and colours).
- **FuchsDeck**: the editor now sits under **Pages → Deck keys** (was App).

## [2.17.1] - 2026-12-07

- **FuchsDeck**: keys look like 3D buttons (base, highlight, shadow; they sink when pressed), rounded icon strokes.
- **Navigation**: every sidebar entry has a status dot, including AI status, Game-Mode, plugins, custom views, deck keys, plugin store, updates & startup and the view pages. The legend now reads "active / inactive" and is no longer cut off.

## [2.17.0] - 2026-12-07

- New: **FuchsDeck** – your own key pages (3×2, 4×3, 5×3) for touch screens and the Companion app, with an editor under **App → Deck keys**: programs, websites, hotkeys, text, media/volume, Home Assistant, macros, folders, own PNG/GIF. Companion devices may run actions only after you allow them.

## [2.16.1] - 2026-12-06

- New: Football page supports the **Premier League** (OpenLigaDB league `pl`, no key): pick clubs, matches, live score, table. Broadcaster: not available.

## [2.16.0] - 2026-12-05

**Test status 2.16.0:** 26 C++ test programs without failures (fl-tests 3594, fl-builtin-snapshot-tests 4221 images, fl-layout-ui-tests 1929, fl-football-tests 49), installer settings test 2/2. Checked live on the USB display and on a Redmi 8 (Companion). Not checked: Android TV, tablet, football ticker during a running match.

- New: **Taktik-HUD** theme (steel blue and orange) with an image scene in the header, page background and game-mode intro; selectable in the app and web settings, works on the Companion without an app update.
- New: **Football** page with favourite clubs: next match with live score and scorers, upcoming matches, table, expected broadcaster. Data from OpenLigaDB (ODbL 1.0), no login.

## [2.15.2] - 2026-11-26

**Test status 2.15.2:** C++ suites without failures: fl-tests 3581 (AI status 303), fl-layout-ui-tests 1877, fl-custom-view-tests 2144, fl-plugin-snapshot-tests 2101, fl-builtin-snapshot-tests 4221 images, fl-hardware-hud-tests 184. Not tested: AI Status live on display/Companion.

- Fix: the AI Status page (default view) now shows the same top bar as every other page (fox icon, title, session cost, clock). It was missing there; only the arranged view had it.

## [2.15.1] - 2026-11-26

**Test status 2.15.1:** C++ suites without failures: fl-tests 3581, fl-layout-ui-tests 1877, fl-custom-view-tests 2144, fl-plugin-snapshot-tests 2101, fl-builtin-snapshot-tests 4221 images, fl-hardware-hud-tests 184. Live test with an isolated test instance: Hardware HUD and System page. Not tested: custom views live, Vice Sunset, display/Companion hardware.

- **Unified top bar** on every page: plugin pages, custom views (including the Game Mode view) and the Hardware HUD now show the same header bar as the built-in pages (34 px, fox icon, title, clock, divider per theme). Previously plugin pages had a different bar (32 px, smaller font, no icon or clock, blue in Cupertino/Fluent) and custom views and Game Mode had none. On the Hardware HUD the page name now sits in the bar with the page dots below it.
- **Vice Sunset:** The sun in the header bar is now drawn only above the horizon line (half disc, stripes clipped to the disc); the part below the horizon is gone.

## [2.15.0] - 2026-11-22

- New **Vice Sunset** theme: pastel dusk with palms and sun on the display and Game Mode intro; selectable under **Colours & design**. Native settings and web UI use the new palette; the Bangers font is embedded and licensed. The Companion app is unchanged and shows the theme rendered by the PC.

## [2.14.0] - 2026-11-21

**Test status 2.14.0:** C++ suites without failures: fl-tests 3577, fl-layout-ui-tests 1877, fl-companion-tests 542. Not tested: live test on real display/Companion, remaining suites. Companion unchanged (1.2.0).

### Added

- Friends: a **custom display name per friend** (Settings → Friends → Display names; config `friends.aliases`, lines `display name|platform:ID`). The name replaces the platform name on display and Companion, also for linked people and on the Discord page; removing it restores the platform name.

## [2.13.0] - 2026-11-18

Companion 1.2.0 is released alongside (transitions on the device, hardware bitmaps on TVs; older Companion versions keep working). Measurements (German): [animation rounds](docs/ANIMATION-RUNDEN.md#2130--companion-120).

**Test status 2.13.0:** C++ test suites without failures: fl-companion-tests 542, fl-tests 3556, hardware-hud 184, device-profile 88, monitor 11, plugin-schedule 845. Companion 1.2.0: protocol tests green (97+), `assembleDebug`. Not part of this run: the remaining C++ suites, layout UI suite, Python integration steps.

Measured with an isolated test instance and test app, target rate 60: Redmi 8 frame time p99 23–24 → 18–21 ms; under simulated Wi-Fi jitter stutter up to 21 % → 2–5 %; 1 instead of 13–18 frames transferred per transition. BeyondTV: p99 ~60 → 25–35 ms, frames over 33 ms per 30 s almost all → 0–6. Live content on the TV stays at about 15 frames/s (1080p decoding). Not tested: Pixel, Pad, long-term operation.

### Added

- Companion: page transitions are animated on the device (capability `xfade1`, message `transition`, protocol in `docs/COMPANION-PROTOKOLL.md`): the PC sends only the target frame and the device draws HUD scan, slide or fade in sync with the display. Older Companion apps keep the existing server-rendered intermediate frames.
- Store edition: on first launch, settings, pairings, Spotify sign-in, views, themes and plugins from the standalone install are imported automatically (nothing is overwritten).
- Diagnostics: `SB_FRAME_TRACE=<file>` writes per-frame timings (analysis: `cpp/tools/frame_trace_stats.py`).

### Changed

- Companion on TVs and large displays (from about 1.5 MP): frames are prepared as hardware bitmaps in the background, long draw stalls (over 33 ms) are largely gone.
- Default animation rate for new installations: 60 instead of 30 frames/s (saved values stay unchanged).
- Drift-free frame grid for data updates during animations.
- Cleanup: dead code removed, fewer image copies in graphics, friends list and system values.

## [2.12.1] - 2026-11-15

Companion 1.1.2 is released alongside (smoother display, protocol unchanged; older Companion versions keep working). Measurement log of all 50 optimisation rounds (German): [animation rounds](docs/ANIMATION-RUNDEN.md).

**Test status 2.12.1:** 25 C++ test suites without failures (including 3556 core regression, 4221 built-in snapshots with hit maps, 2101 plugin snapshots, 448 Companion, 183 Hardware HUD, 2144 custom-view, 845 plugin-scheduling, 290 game); Companion: 72 protocol tests, lint and build. Codex reviewed every kept round and finally the whole branch; all findings are fixed. Not part of this run: the layout UI suite (private test desktop only) and the isolated Python integration steps.

Measured on a real Redmi 8 (Android 14) as Companion over a USB tunnel with an isolated test instance and test app, target rate 60, 15 s each: displayed frames/s Hardware HUD 18.0 → 59.3, AI status 22.9 → 59.2, custom view 14.7 → 58.1; 0–2 janky frames. The PC delivers 59–60 frames/s at 3–6 ms per frame and just over 2 ms JPEG. Not tested: Pad, Pixel, TV, Wi-Fi, real gaming, long-term operation.

### Added

- **Page transitions** for monitor and Companion: **Settings → Display → Animations → Page transition** (`display.page_transition`: `auto` | `fade` | `slide` | `none`). The default is an HUD scan in the Hardware HUD colours (scan beam, grid, ruler ticks, corner brackets, circuit pulses). The serial USB display still switches without a transition.
- Game Mode: game intro in the HUD style (grid, converging corner brackets, scan beam, loading bar); cockpit tiles with HUD corner brackets (also for the same system tiles in custom views); without the intro and when leaving the game the view glides with the page transition.

### Changed

- Smoothness (excerpt): fixed animation cadence (previously about 57 instead of 60 frames/s), custom-view tiles draw only their own area, Companion connections wake immediately on a new frame, text, translations, covers, avatars and logos are no longer prepared again on every frame, JPEG/PNG without an extra full copy, fades with SSE2.
- Game Mode: the target-display list tells same-named devices apart (end of the device ID) and shows “connected”/“offline”. A detected game without a connected target display is logged as a warning.

### Fixed

- Game Mode showed nothing after a phone was re-paired, because the target still pointed at the old pairing and the list named both entries the same (detection itself was not affected).
- Game Mode target “Network” selected no device in independent Companion mode.
## [2.12.0] - 2026-11-14

Companion 1.1.1 is released alongside (bug fixes, protocol unchanged; 1.1.0 keeps working). Feature page: [Hardware HUD](HARDWARE-HUD-TEST.en.md).

**Test status 2.12.0 (integrated build):** 25 C++ test suites without failures, including 3556 core regression, 1877 layout UI, 4221 built-in snapshots with hit maps, 2101 plugin snapshots, 448 Companion (including the USB output thread), 152 Hardware HUD, 2144 custom-view, 845 plugin-scheduling and 290 game checks. Isolated integration: installer preservation (2), app Companion integration (40) and standalone distribution passed. In addition, ten Codex review rounds (Windows app, Companion app, documentation); all release-relevant findings are fixed.

Physically tested: a real Redmi 8 (Android 14) as Companion over a USB tunnel at targets 5/30/60 (active AI about 4.9/21.3/26.2 UI redraws/s; normal system page about 0.6/s), portrait/landscape, swiping and automatic rotation without overlaps; a real serial Rev. A USB display on COM7 with routing/transfer checks (no optical panel frame-rate measurement). Not tested: a real Spotify account and playback control, real gameplay, Wi-Fi/LAN, background operation, restart, and long-term, battery and thermal behaviour.

Joint USB display + Companion acceptance:
Passed on 14 Nov 2026 with the same app (2.12.0 build), a real Rev. A USB display on COM7 and a real Redmi 8 as Companion over a USB tunnel, 10 seconds each: Companion with active AI at target 30/60 alone 21.4/22.9 UI redraws/s, together with the normal USB system page 19.9/25.5, and together with the Hardware HUD on the USB display 20.6/26.2. The USB display no longer slows the Companion down. The HUD itself only reaches about 0.6 frames/s on the serial panel because of its bandwidth (nearly full frames, about 1.7 s per transfer); the normal system page about 1.9 updates/s. Short foreground measurement, no optical panel measurement.

### Added

- **Hardware HUD:** optional view for the System page (setting under **System**) with vector graphics, automatically rotating Overview/GPU/CPU pages and fan, ring and pulse animations. Separate layouts for wide, normal and portrait displays; text widths are measured and wrapped so labels do not overlap. Colours follow the active design by default, with classic neon or custom primary, secondary and background colours as options; insufficient contrast is adjusted automatically.
- **CPU power in watts:** CPU package power from suitable HWiNFO power sensors (type Power, unit W). Missing or invalid values stay unknown (“--”); nothing is estimated.
- **Global animation rate:** **Settings → Display → Animations** (`display.animation_fps`), 5–60, default 30. Applies to visible animations: hardware HUD, active AI pulses and row transitions, the playing Spotify page with level/progress tiles, animated custom views, the Game intro and plugin fades.

### Changed

- Static views keep their own slow refresh; the animation rate does not make sensors poll more often. The former local key `system.hardware_hud_fps` is migrated; an explicitly configured global value takes precedence.
- Companion: PC-paced animations get no second transport delay; normal static Companion pages stay limited to 5 fps. Static Companion tiles are no longer redrawn merely because the main display animates quickly.
- USB display (serial, Rev. A, 480 × 320): transfers run in their own output thread with a latest-frame handoff. A slow USB transfer (depending on image content; about 1.7 s per transfer for the HUD) no longer blocks Companion rendering; serial animations are paced by the measured transfer time instead of a fixed one-second pause.

### Fixed

The following Store fixes were already contained in the Microsoft Store package 2.11.0.0 and appear for the first time as regular version 2.12.0.

- Windows checks: a temporary private test desktop isolates real HWND keyboard tests from other applications; the device-editor fixture waits for an updated idle state after preview work before applying. Image references and behavioral assertions are preserved.
- Microsoft Store: reserved title “ScreenBuddy by FuchsLabs”, exact official package identity and configurable XML-escaped DisplayName; bilingual app privacy/support prepared and published, without a public unsigned EXE release.
- Companion: page navigation returns an object with an empty page list during startup instead of `null`, keeping API queries valid between server startup and the first Companion frame.
- Game Mode tests use ScreenBuddy.exe beside the test executable instead of a hardcoded build directory, allowing checks against alternative build folders.
- Store edition: vendor autostart is managed outside the app using Windows Task Scheduler; ScreenBuddy does not launch elevated scheduler commands.
- Store edition: FPS setup does not launch an elevated helper; “Check FPS permission” explains administrator-assisted permission setup. Existing ETW permissions and HWiNFO measurements remain usable.
- Store preparation based on 2.11.0: checksums cover only the newly built MSIX; screenshots with provenance manifest and listing logos are copied with it. Documented the current account block and remaining submission steps.

## [Companion 1.1.1] - 2026-11-14

- Android app 1.1.1 (versionCode 10): bug fixes for 1.1.0. Protocol and application ID stay unchanged; compatible with ScreenBuddy 2.12.0 and older.
- Bounded frame hand-over: received and decoded frames no longer wait individually in the main thread's queue. Each stage holds at most one waiting frame and one scheduled hand-over; superseded frames are discarded and waiting ones are cleared on stop. This prevents growing memory use and latency at high frame rates with a busy UI.
- Automatic mode: a missing mDNS announcement or a failed mDNS discovery no longer starts the 20-second grace period immediately. The app checks by TCP right away instead and starts the grace period only after two consecutive failed checks; a reachable PC keeps its display.
- Automatic mode: the screen is locked only when automatic mode opened the display itself and that display is still in the foreground when it closes, no longer after a mere notification.
- Automatic mode: a failed or system-terminated mDNS discovery is restarted at growing intervals (5 seconds up to at most 5 minutes).
- Pairing: a new pairing (host, PIN, fingerprint) is applied even when the display is already open; the previous connection and an open fingerprint dialog are closed first.
- Tested: 56 JVM tests of the protocol module and the Kotlin debug compile. Not tested: devices (Redmi, Pixel, Android TV); no APK was signed or installed. Details: [Companion guide](docs/COMPANION.en.md#automatic-mode-companion-110).

## [Companion 1.1.0] - 2026-11-09

- Android app 1.1.0 (versionCode 9): dark default design with orange accents; protocol and application ID stay unchanged. Separate release `companion-v1.1.0` (APK only), independent of the ScreenBuddy version.
- Optional automatic mode (off by default): discovers the paired PC through mDNS and opens the display where Android and granted permissions allow it. After detected absence, closes the display following a 20-second grace period; phones can additionally lock the screen with device-administrator permission. Android TV only closes the display.
- mDNS discovery holds a Wi-Fi multicast lock only while searching and releases it on stop/failure. This is intended to allow background reception on devices filtering multicast; device behaviour is described below. Continuous automatic-mode discovery may increase battery consumption.
- Fallback for locked devices: because e.g. the Redmi 8 receives no mDNS with the screen off, automatic mode also checks via an alarm (roughly every one to two minutes), whether the paired PC is reachable by TCP on its companion port (no TLS/PIN/data). Android may delay these alarms in idle mode.
- Setup, permissions, background restrictions and test limits are described in the [Companion guide](docs/COMPANION.en.md#automatic-mode-companion-110). Tested: Redmi 8 (with the screen off, auto-off after about 2.5 minutes, auto-on after about 74 seconds, one run each). Not tested: Pixel; Android TV without a real PC start/stop.

## [2.11.0] - 2026-11-08

The Companion app remains 1.0.3.

### Changed
- Game-Mode tiles in the “Cockpit” design: small grey labels, orange accent stripe, units small in orange, large FPS hero tile with history, rings for GPU/CPU, warning colours from 80% (yellow) and 90% (red). The “+ Game-Mode” template creates the new layout; existing views stay unchanged. Fixed grid with uniform margins, centred values, units on the baseline, large numbers for GPU/CPU too (number left, ring right), frametime history as one continuous line.
- Game-Mode tiles: font sizes now scale with the display aspect ratio (numbers were too small on wide displays).

### Added
- Game-Mode settings: “FPS measurement” card with status and an “Enable FPS measurement” button. One UAC prompt; the app's own EXE adds the user to the “Performance Log Users” group; then sign out/in once. Fallback: `cpp/tools/Grant-PerfLogUsers.bat`.
- Orphaned ETW sessions of crashed ScreenBuddy processes are stopped at start.
- FPS with anti-cheat games (verified live with BF6): the ETW session is created at start-up while Game-Mode is on (the anti-cheat refuses new sessions once the game runs). Start ScreenBuddy before the game. Fallback: HWiNFO's “PresentMon” sensor group (read-only).

## [2.10.1] - 2026-11-08

The Companion app remains 1.0.3.

### Fixed

- Settings: info boxes grow with changing text (AI Status was cut off). The page height is recalculated after every status tick.

### Documentation

- Guide (ANLEITUNG.html/GUIDE.html) updated to 2.10.0, with search; new screenshots in the new default design and a Game Mode GIF under `docs/screenshots/2.10/`.
- README and wiki pictures switched to the 2.10.0 screenshots.

## [2.10.0] - 2026-11-07

The Companion app remains 1.0.3. Release notes: [docs/RELEASE-NOTES-2.10.0.md](docs/RELEASE-NOTES-2.10.0.md) (German).

### Added

- **Plugin zones and editor:** Manifest v2 (`schema_version: 2`) describes a flat grid with zones and blocks with stable block IDs (6 × 6 grid, 8 zones, at most 4 blocks per zone, up to 12 widgets with a layout). Also density levels (compact, regular, detailed; a block that does not fit is hidden), conditional display (`show_if`), fault isolation per block, cycling zones (`rotate` with 3–600 s or `first_available`) and tap targets that open HTTPS links on the PC (consent per plugin, off by default). New editor with a tile palette (search, filters, mini previews), a canvas in the display's aspect ratio, layer and page lists, drag and drop, undo/redo and keyboard operation. Plugin cards take radius and spacing from the theme. Built-in pages (System, Friends, Discord, Battlefield 6, Blogs, Streaming, Spotify) draw through the same frame and can be edited in the editor; Home Assistant stays native.
- **Custom views:** Dedicated editor under **App → Custom views** with a strictly bounded JSON model, backup and atomic saving. Single tiles for system, lists, Spotify and native Home Assistant entities; management, palette, grid, properties, undo/redo, device inheritance and a `custom:` page cycle. Only active displays appear as tabs; saved offline layouts are kept. Touch target per tile (default or custom: switch page, link only with consent, next entry for plugin cycling zones). The "Arrange page" entry is gone; standard and plugin pages are edited through the page list of Custom views. [Usage and validation](docs/PHASE8-EIGENE-ANSICHTEN.md) (German).
- **Game-Mode:** Read-only game detection (Steam, Epic, Xbox, GOG Galaxy, Ubisoft Connect, EA App/Origin, Battle.net, Rockstar; full-screen check, anti-cheat-protected games via PID/EXE name, additional games and exclusions). When a game starts, a 2.5-second intro with the logo (reduced variant with "reduce animations"), then a dedicated game view on the selected display with 16 new single system tiles (including FPS, frametime, 1% low, GPU, VRAM, ping) and 60-second sparklines. Normal rotation pauses and resumes after the game ends; while Game-Mode is on, the game view is reserved from rotation, Companion navigation and tap targets. Missing sources show `n/a`. [Plan and validation](docs/PLAN-GAME-MODE.md) (German).
- **AI Status:** Claude Code and Codex cards, status and session animations, local hook events (loopback, port 18765, configurable with fallback) with preview, one-time backup and selective removal, local `ai.*` tile data and tiles in Custom views. Limits use the existing account consent and read the Windows login files (unofficial HTTPS interfaces, polled every 3/15 minutes, no token refresh). An expired token is checked again every 60 seconds. Values without a measurement stay `n/a`. [Validation and open work](cpp/ai-status-report.md) (German).
- **Default theme `material-orange`:** Dark Material with an orange accent (text/surface and accent/surface at least 4.5:1, bar at least 3:1). New installations start with it; existing installations are asked once "Set new default?" (default: No). Cupertino, Fluent, Light, Dark, Windows and custom themes remain selectable.
- **Keepout per device:** Whole-pixel edges for the USB display and monitor (under **Display**) plus a shared default and an individual keepout per paired Companion device in independent mode. Android TV always runs in landscape.

### Changed

- **Spotify:** When nothing is playing, the page shows the **last played track** with cover ("Last played", dimmed, no buttons) instead of "Nothing is playing". This needs the extra Spotify permission "recently played": sign in once more under Settings › Spotify. Without it the previous message stays. Tapping the cover opens the Spotify app on the PC, also when tapped from a Companion device; Spotify is not started on the phone.
- **Contrast:** Warning colour in the light theme, Windows high-contrast design and the Cupertino dark header raised; the focus ring in the light FuchsLabs theme is darkened to Glut. Text contrast of at least 4.5:1 is checked in a theme matrix.

### Fixed

- **BF6 leaderboard, ID lookup:** Players can be entered by ID (`Name#ID`, `Name@psn#ID`; existing entries stay valid). Queried by `playerid`; the name is for display only. After a successful name lookup the app remembers the ID; on failure it falls back to player search and lowercase. "Check" shows the ID found (web UI with "Use ID"). A player's link with an ID goes to `tracker.gg/bf6/profile/<ID>/overview`.
- **BF6 leaderboard, source unavailable:** When the source (gametools) answers with HTTP 5xx, the app shows "source unavailable" instead of "not found"; last good values and remembered IDs are kept. Network errors and 404 behave as before.
- **BF6 platform:** gametools rejects `platform=ea` and only finds players with `pc`. PC accounts are queried with `pc`, falling back to `ea` and the lowercase name if needed; PSN and Xbox try several platform values.

### Security

- **Tap URLs:** HTTPS only, strict characters and percent escapes, lowercase hosts, no dot segments. The address is checked again at tap time before the browser starts.
- **Link consent:** Off by default; revoked on any plugin change except a pure change of the link list. At most one link attempt per plugin every two seconds. Denied taps do not switch the page.
- **`show_if`:** Secret settings are forbidden in conditions; an invalid condition rejects the whole manifest.
- **Logging:** Warnings name only the plugin ID, block ID and stage, never data, setting values or exception texts.

### Compatibility

- Manifest v1, protocol v1 and the existing snapshot hashes are unchanged. Without `layout`, v1 and v2 draw in the automatic grid as before.
- Schema 2 requires `min_app_version` 2.10.0 or newer in the store; older apps reject it.
- Keepout: whole pixels 0–1000; each edge at most one third of the smaller frame edge. If fewer than 160 × 120 usable pixels remain, the keepout is ignored.
- Android TV always runs in landscape. A stored portrait choice is kept but ignored.
- Home Assistant stays native and is not part of the zone system.
- The Companion app remains 1.0.3. Version 1.0.4 (versionCode 8) is a development state without signing or distribution.

### Validation status

- Automated checks green (details and figures: `cpp/TESTPROTOKOLL.md`, [Game-Mode](docs/PLAN-GAME-MODE.md), [AI Status](cpp/ai-status-report.md)).
- Hardware and device acceptance only partly live (Redmi 8, Android TV, Pixel 10 Pro): Game-Mode intro on the Redmi 8, BF6 detection on the PC, leaderboard on Android TV, AI Status. Not accepted: further real games and launchers, USB display including the portrait enclosure, monitor, measured serial frame rate for cycling zones.
- Built-in pages: the baseline is machine-bound (Roboto as a user font is required); 0 differences on the reference machine.

### 2.9.6 – in preparation

Public Windows EXE releases now require trusted, timestamped Authenticode signing; without a certificate the export is blocked.

Microsoft Store preparation: MSIX packaging, separate user data, Store updates and package-stable autostart. Companion 1.0.4 (code 8): Android API 36 and setup-window insets. No Store publication has taken place.

## [2.9.5] – 2026-11-01

### Changed

- **Settings navigation:** "General" is now **View**, "Data sources" is now **Pages**. The "Connection" group is gone: Companion, Plugins and Plugin store sit under **App** (next to Updates & startup). **Colors & design** belongs to **View**.
- **Store themes** are browsed and installed directly under **Colors & design** (card "Themes from the store"); the installed theme is selected afterwards. The theme card was removed from the Plugin store page. Signed index, signature checks and the "Use the plugin store" switch are unchanged.

- Recalculate layout after asynchronous store-theme loading so rows do not cover install buttons. Refresh the DE/EN illustrated guides with anonymized menu captures.

## [2.9.4] – 2026-10-31

### Added

- Touching a streaming title opens its TMDB details in the default browser on the PC.
- Touching Spotify cover art opens the Spotify desktop app, without requiring Premium.
- TMDB key application explained with field examples in German/English help.

### Changed

- **Companion app 1.0.3** (versionCode 7): modern login/pairing design in light and dark following the system setting, contrast at least 4.5:1, rounded buttons and fields, visible focus ring for remote control. Protocol and app ID unchanged.

## [2.9.3] – 2026-10-31

### Added

- **PlayStation friends** in the combined friends list (badge “P”, online status and current game). Unofficial Sony interface via the NPSSO code, DPAPI-encrypted, optional and off by default; includes a how-to for the code, a connection check and linking via `psn:Name`.

### Fixed

- Sony authorization codes containing a dot (`v3.…`) are accepted during PlayStation sign-in; connection diagnostics are written to the log.

## [2.9.2] – 2026-10-31

### Added

- Distinct window compositions and navigation: Cupertino: collapsible sidebar and optional inspector; Fluent: page search and Back history; Material: five destinations, subpages and floating save actions for pending changes. System displays also use distinct compositions.

- Design systems include paired light/dark palettes, a working native appearance switch and six example files.

- Design systems: Cupertino grouped surfaces and spacious rows, Fluent compact geometry and selection indicator, Material tonal surfaces, pill shapes and state feedback. Optional strictly validated theme `style`, editor selection, native settings and display rendering; existing starter themes are recognized by exact names.

### Fixed

- Design systems: overview tile captions (“Pages on the display”) wrap instead of being clipped; slider track in light Material/Cupertino/Fluent is tinted from the accent instead of beige; Material and Cupertino system displays keep 8 px above the footer.
- Contrast of light design systems: sample themes and built-in palettes reach at least 4.5:1 for text, muted text, accent, header text, success/danger and 3:1 for dividers, status dots and bars; warning and offline colors darkened on the light display.
- Web API: `POST /api/config` without `{"config": …}` now returns an error (400) instead of a no-op `ok:true`.

## [2.9.1] – 2026-10-31

### Added

- **Amplifier for remote playback**: if Spotify plays on a phone, speaker or Connect and the system output stays silent for 4 s, the amplifier shows an animation derived from the track and a tempo, clearly labelled “simulated” (no measurement, no microphone, no Spotify analysis API). New “Bar colour” setting: level (green/yellow/red, default), theme gradient, or single colour.
- **Plugin store: themes**: color designs can be shared and installed through the signed store ("Themes" card in the plugin store). Separate signed list `themes.json`, colors only, no code; signature, size, SHA-256 and schema are checked, revoked themes are hidden, a theme with the same name is never overwritten. Three starter themes in `store-seed/themes`. Maintenance tool: `fl-plugin-sign build-themes|check-themes`.
- **FuchsDeck**: keys look like 3D buttons (base, highlight, shadow; they sink when pressed), rounded icon strokes.
- **Navigation**: mouse tooltip on the sidebar status dots.
- Help for API keys and tokens: under the credential fields for Discord, Steam, Xbox, TMDB, Spotify and Home Assistant a card “How to get …” explains in short steps (DE/EN) where the key is created and opens the official page with a button. Only fixed https addresses are opened; keys are never read or logged. Guide and docs updated.

### Fixed

- Amplifier: keep visible Spotify playback active during silence so the simulated animation can start after four seconds.

- Amplifier: default audio device changes are detected and the WASAPI connection is rebuilt.
- Crash fix in the brush cache of `gfx.cpp` (from #37, 3d92295); possibly affected 2.9.0 as well.
- Contrast correction: adjustments against background and card no longer cancel each other (all rules of one color are satisfied together).

## [2.9.0] – 2026-10-31

### Added

- **Colors & design**: new "Match Windows" option (Windows light/dark and accent color, follows changes live, high contrast uses the system colors; text and bars are contrast-corrected automatically). Custom themes as JSON files with editor, live preview, contrast warning, duplicate, delete, import and export; "Custom colors" migrate automatically. Three example themes (Cupertino, Material, Fluent style) in `cpp/examples/themes`. The settings window offers "Windows" as appearance.
- **FuchsDeck**: keys look like 3D buttons (base, highlight, shadow; they sink when pressed), rounded icon strokes.
- **Navigation**: status dots only for data sources and connections (green = set up and on, grey = not set up or off), with a legend.
- **Companion / Android TV:** own Android TV launcher entry (leanback, with banner); remote: left/right switches the page (one press, one switch), OK has no action, Back unchanged; short hint on connect. Without a camera the QR scan is not offered and no camera permission is requested; manual pairing remains. Checked on a BeyondTV (Android 11) with ADB key input; physical remote, standby/CEC and long-term runs are not tested.
- **Spotify: amplifier display**: while music plays, 16 bars show the level of the Windows system output (spectrum, about 8 frames per second, landscape only). The system output is read locally via WASAPI loopback; nothing is recorded or stored, and the analysis only runs while the Spotify page is visible. Switch: Settings → Spotify → *Amplifier display* (spotify.amp, on by default). Applies to the display, monitor and Companion; the actual frame rate depends on the output device.
- **New on streaming: official TMDB logo** in the attribution (README, `THIRD-PARTY-NOTICES.md`) next to the required notice; file `docs/logo/tmdb.svg`.

### Fixed

- Streaming relaunches: the page showed almost only Netflix because all chosen providers were queried together and sorted by date. The app now queries each provider separately (up to 8 groups) and picks the newest title per provider in turn, so every chosen provider appears with its logo.
- Spotify amplifier: activate analysis when drawing the visible playback page; analysis expires within three seconds after leaving it. Residual bars decay fully to zero.
- **Companion / Android TV:** Visible setup now keeps the screen on and prevents the screensaver. The full-screen display retains its existing protection; normal TV settings apply after leaving the app.

### Not included

- Sharing themes through the plugin store (type "theme"), a mouse tooltip for the status dots and the amplifier for remote playback (Spotify on a phone or speaker) are **not** part of 2.9.0.

## [2.8.0] – 2026-10-31

### Added

- **Settings**: the Overview shortcuts now have icons plus new buttons for the guide (German/English) and the Plugin workshop. The right-hand “Device” panel shows every connected device (USB display or monitor, each Companion app with name, IP address and page position) as its own selectable card; the live preview shows the selected device.
- **Spotify page**: current track with cover art, progress and – with touch – buttons for previous, play/pause and next (Spotify Web API). Sign-in uses PKCE without a client secret and your own Spotify developer app; tokens are DPAPI-encrypted in `spotify.token`. Settings → Spotify, docs: [docs/SPOTIFY.en.md](docs/SPOTIFY.en.md). Covered by automated checks (PKCE test vector, reply parsing, buttons, rendering); the real Spotify login has not yet been tested with an account.
- **New on streaming**: new display page with movies and series of the last 30 days on the chosen streaming providers (title, date, movie/series, provider abbreviation). Source: TMDB API v3 (GET only over HTTPS, 1 h cache), provider data from JustWatch. Settings: page on/off, title, TMDB key (masked, DPAPI), region (automatic from the language, overridable), provider multi-select from the TMDB list (preset: Netflix, Prime Video, Disney+, Apple TV+, WOW, RTL+) and number of entries. Without a key the page shows “No key”, on errors or offline “No data”. Required credit “This product uses the TMDB API but is not endorsed or certified by TMDB. Provider data: JustWatch.” in the settings, the guide and `THIRD-PARTY-NOTICES.md`; footer “TMDB / JustWatch” on the page. New config section `[streaming]`, new page key `streaming`. The official TMDB logo is not included yet. Only the logic was tested automatically on Linux; the Windows UI and display have not been built or tested on a device yet.
- **New on streaming: provider logos** instead of abbreviations. Logos come from TMDB/JustWatch (provider `logo_path`, image from `image.tmdb.org`, w92), are fetched via HTTPS GET only without redirects (size limit, PNG/JPEG only), cached once under `cache/tmdb-logos/<provider id>.png` in the data folder and scaled to row height with rounded corners. At most 3 logos per title, the rest as "+n". If a logo is missing the abbreviation is shown. Loading happens in the background thread. The logos are trademarks of the respective providers. Only the logic was tested on Linux; the Windows part and the on-device look are not yet verified.

### Fixed

- Settings window: the left navigation adapts to the window height and no longer runs under the footer (no overlap with “No unsaved changes”).
- **Companion app 1.0.1**: the background now runs edge to edge, while content stays inside the safe area clear of rounded display corners (Android 12+, radius from the system) and the camera cut-out; reported resolution and touch coordinates refer to the safe area. Verified on the Pixel 10 Pro (corners 157 px, cut-out at the top); Redmi 8 without rounding is unchanged.
- TMDB: the RTL+ preset uses TMDB ID 2750 (region DE) instead of 298.
- `--uninstall` aborts in test instances (`FUCHSLABS_INSTANCE`) without their own `FUCHSLABS_INSTALL_DIR` instead of deleting the real installation (EXE) while leaving the autostart entry and programs-list entry behind.

## [2.7.0] – 2026-10-31

### Added

- **Plugin Workshop**: kid-friendly interactive guide (German/English) for building your own plugins with a builder, live preview, bug detective and file export. In the app at `/plugin-werkstatt` (linked from the illustrated guide), as the file `cpp/res/PLUGIN-WERKSTATT.html`.
- Plugin store: preview images. Signed `previews.json` (separate from the index, older apps ignore it), shown in the store details, tools `fl-plugin-sign build-previews|check-previews` and `fl-plugin-preview` (renders sample images). Images for the 8 starter plugins in `store-seed/previews/`.
- Companion: several phones at once, independently controllable (`[companion] sync = false`) or synchronised (default). In independent mode every device has its own page position, resolution, swipe/tap handling and optionally its own page list (Settings → Companion, stored in `companion.json`); switch “Show the same on all devices”. Protocol unchanged. Tested with simulated devices; a test with several real phones is pending.
- Pages & order: enabled plugins are now listed, can be reordered with ▲/▼ and shown/hidden with the checkbox (config key `plugin:<id>` in `display.pages` / `display.visible_pages`). Newly enabled plugins appear last at first.

### Fixed

- The checkboxes in Pages & order now also apply without a running Companion output (previously `display.visible_pages` was only evaluated with Companion).

- Store installations and updates now keep offline plugins disabled until explicitly enabled. Reproduced with Three tasks on the real system; regression coverage includes fresh installation, reimport and reload.

## [2.6.0] – 2026-10-30

### Added

- Plugin platform, key: production key generated, public key entered in `plugin_sign.h`; tool `fl-plugin-sign check-index` for the store CI.
- Plugin platform, phase 4 (texts and starter plugins): [terms of use, rules and privacy](docs/PLUGIN-STORE-TERMS.md) (draft, not legally reviewed), [author guide](docs/PLUGIN-AUTHORS.md), "Report a plugin" issue template, plugin reports added to `SECURITY.en.md` and 8 starter plugins in `store-seed/plugins/` (validator and example tests pass). The store repository `PapaFuchs84/ScreenBuddy-Plugins` is live (index with 8 starter plugins); the signing key is generated and pinned in the app.

- Plugin platform, phase 3 (part 2): raw-byte HTTPS fetch, native "Plugin store" page (search, categories, hosts before install, install/update, plugins stay off), daily background sync, switch "Use the plugin store". Without a signing key the page reports "not available". See [Plugin signing](docs/PLUGIN-SIGNING.md#store-in-the-app-phase-3-part-2).
- Plugin platform, phase 3 (part 1, store logic): `plugin_catalog` loads the index and revocation list through an injected HTTPS fetch, verifies signature and rollback protection, keeps an offline cache that is verified again on load, lists with search/category/status (installed, update, unsupported, revoked), shows hosts an update would add, installs only signed and matching packages (plugin stays off, hosts without consent) and disables revoked plugins. Without a pinned production key the store reports "unavailable". **Still open:** native store page in the app and the real HTTPS fetch (Windows). Docs: [Plugin signing](docs/PLUGIN-SIGNING.md#store-logic-phase-3-part-1).
- Plugin platform, phase 2: Ed25519 signing for index and revocation list (`plugin_sign`), SHA-256 package check including host comparison, rollback protection and the `fl-plugin-sign` tool. The production key is still missing (maintainer generates it offline); the app does not download anything yet. Docs: [Plugin signing](docs/PLUGIN-SIGNING.md).
- Plugin platform, phase 1: manifest fields `license` (`MIT`/`CC0-1.0`), `author`, `category` and `min_app_version` (optional, schema stays 1), the `store_problems` and `app_compatible` checks and the offline validator `fl-plugin-validate` (`--store`, `--app-version`) with a GitHub Actions workflow. Example plugins carry the new fields. Docs: [package format](docs/PLUGIN-PACKAGE-FORMAT.md). There is no plugin store, signing or store UI yet.

### Fixed

- Plugin store: the “Use the plugin store” switch was not saved (the store page had no `collect()` method).
- Plugin store repository: plugin files are now also served from `docs/plugins/` because GitHub Pages only serves `docs/`; before, installation failed with “Plugin download failed”.
- Note: the phase entries above describe the development history; wording such as “no store yet” or “key missing” no longer applies in 2.6.0.

### Changed

- GitHub repository renamed to `PapaFuchs84/ScreenBuddy` (formerly `fuchslabs-usb-display`). Update check, release links, guides and clone commands use the new address. Installed versions still find updates through GitHub's redirect.

## [2.5.0] – 2026-10-27

### Added

- Native Direct2D/DirectWrite settings replace WebView2, with guided setup and display/touch selection.
- Local declarative plugins and optional experimental HTTPS sources with per-host consent.
- Signed Companion 0.2.1-preview with documented debug-to-release certificate migration.

### Validation

- Windows display/touch/native operation and real 2.3.0 upgrade/rollback passed; settings preserved.
- Redmi 8 landscape/portrait, real gestures, timer and saved-key reconnect passed over USB tethering.
- 1,429 Windows checks, 20 Android protocol tests and all 46 DE/EN guide views checked.

Native Direct2D/DirectWrite settings without WebView2, guided setup, display/touch selection and declarative plugins. Signed Companion preview 0.2.1-preview included separately. Windows visual/touch/interaction acceptance, real 2.3.0 → 2.5.0 upgrade and rollback to saved 2.3.0 passed; settings and pairing file preserved. Redmi 8: USB tethering, landscape/portrait, real finger gestures, 5-second timer and reconnect without a new PIN passed. Automated: 1,429 Windows checks and 20 Android protocol tests.

Limits: online plugins remain experimental; CRL/OCSP revocation checking and the complete UI import/consent workflow are not accepted. DPI/screen-reader and complete feature parity are not fully tested. The English guide explicitly identifies its German native screenshots. Windows sign-in, Wi-Fi, launcher/boot and multiple Android devices remain untested.

The Windows EXE is unsigned. Android uses a new release certificate; an old debug APK cannot be updated directly. [Release notes](docs/RELEASE-NOTES-2.5.md).

Historical development notes and earlier test states: [archive](docs/DEVELOPMENT-NOTES-2.5.en.md).

## [2.3.0] – 2026-10-24

### Added
- **Android Companion preview:** USB/HDMI and phone now have separate page lists, positions, rotation intervals and touch targets. Companion-specific settings appear only while Companion is enabled; data sources and theme remain shared.
- Android reports native dimensions and rotation. The PC sends matching frames and drops stale touch coordinates. Page selection, timing and preview are independently controlled. See [setup and limits](docs/COMPANION.en.md).
- Companion preview APK: `FuchsLabs-Companion-0.2.0-preview.apk`.

### Changed
- Windows version bumped to 2.3.0; German/English guides, test record and embedded help synchronized.
- Performance & cleanup: Row-level `std::memcpy` in `paste()`, stack-buffer fast-path in `strprintf()` eliminating heap allocations for common formatting, fast allocation-free hex color parsing without regex, inline flat brush cache in `Canvas::Impl`, eliminated formatting overhead when debug logging is inactive via `is_verbose()`, string pooling (`/GF`), and resolved compiler conversion/deprecation warnings in `render.cpp` and `sysinfo.cpp`.
- Local installation imports settings beside a portable EXE. Updates create a local settings snapshot first; plaintext credentials are encrypted in that snapshot.

### Fixed
- App shutdown and `POST /api/quit` no longer block for up to 30 seconds in the notification area (`Tray`) when the taskbar is unavailable (non-blocking `WM_TIMER` instead of synchronous `Sleep`).
- Uninstallation with purge (`--purge`) now cleans up `config.toml.install-backup`, `companion.json` (including backups/temporary files) and `update-check.json`.
- Local installation migrates existing Companion pairings (`companion.json`) alongside a portable EXE.
- Illustrated guide templates (`anleitung.template.html`, `anleitung.template.en.html`) synchronized with embedded resources; documentation and version links aligned with 2.3.0.

### Validation
- Redmi 8 confirmed: automatic dimensions, portrait/landscape rotation, page changes, finger swipes and taps, pairing and reconnect. Physical USB output alongside Companion, Wi-Fi, Android boot launch and multiple real devices remain open.

## [2.2.0] – 2026-10-24

### Added
- System page by touch: tapping **RAM** opens Task Manager, **Drive** opens “Programs and Features” (`appwiz.cpl`), **Network** opens the speed test at speedtest.net/de in the default browser. Only with touch active.
- Update notice: at most once a day (45 s after start) the public GitHub releases are queried, without a key. A newer published version shows as a balloon at the tray icon and under **Settings → Start** (link to the download page, **Check now**). Nothing is ever downloaded or installed. Can be turned off under **Start → Notify about new versions** (`[ui] update_check`). The time and reported version are stored in `update-check.json` next to `config.toml`; test instances never query.

### Changed
- Illustrated guide (DE/EN) extended with the system page by touch and the update notice; documentation aligned with 2.2.0.
- Documentation aligned with 2.1.0: README, docs, changelogs and download links updated; illustrated guide (DE/EN) with a new “Home Assistant” step (address, token, check connection, choose tiles). The already published EXE still embeds the old guide; the new one ships with the next build.
- Documentation aligned with 2.0.3: README/quick start, download links, HDMI/touch guide, validation status and security version overview; existing German/English versions updated together. Project rules and the PR template now require documentation updates with every change.
- Illustrated guide (ANLEITUNG.html / GUIDE.html) updated to C++ 2.0: download of the single EXE instead of a ZIP, built-in installer (no administrator rights, 1.x migration), dedicated settings window (WebView2), tray autostart, uninstall via Windows Apps.
- When starting with Windows, the app starts quietly in the notification area without opening the settings page (autostart entry with `--autostart`; older entries are switched over on the next start). No extra browser tab opens after a restart from the settings either.

### Security
- CodeQL scanning on GitHub. Protection against requests into the home network (SSRF) now covers every blog fetch and every redirect (`rss.public_url`).

### Fixed
- Percent values on the settings page (brightness showed “90 90” after an automatic fix).

## [2.1.0] – 2026-10-23

Combined state of the two latest changes; 2.0.9 is not released on its own.

### Added
- **Home Assistant page**: up to 4 entities from Home Assistant on the display. Sensors (and binary sensors) show value and unit; switches (switch, light, fan, input boolean) show On/Off and can be flipped by tapping when touch is active. Set up under Settings → Home Assistant: address, long-lived access token (DPAPI-encrypted) and an entity picker loaded straight from Home Assistant. Without touch only sensors can be chosen, and switches already chosen are not shown. Access uses the REST API, polled every 15 seconds. Locks, covers and alarm panels are deliberately not switchable.

### Changed

- Tapping a friend now follows a fixed order: Steam chat, otherwise the Discord profile (choose “Message” there), otherwise the Xbox profile on xbox.com in the browser. If the app for a target (Steam, Discord) is missing, the next target is used. Online status no longer matters; in 2.0.8 only Steam opened anything.

## [2.0.8] – 2026-10-23

- Tapping a BF6 player now opens the GameTools profile with the website's platform slug (`pc`, `xboxone`, `ps4`) instead of `ea`, which produced a blank page. Players GameTools does not know for PC still show "not found" on the website although the API returns them.
- Tapping a friend now only opens the Steam chat; Discord and Xbox open nothing for now (no chat link available), the 2.0.7 profile variant is removed.

## [2.0.7] – not published on its own, included in 2.0.8

- Long page titles are shortened in narrow headers so the player count and clock remain readable.
- Tapping a BF6 player opens their GameTools profile in the browser; the leaderboard also shows hours played.
- Tapping friends prefers online accounts, using Discord → Steam → Xbox order within each group; checks registered apps and falls through on launch failures. Steam opens the chat; Discord/Xbox open the profile with access to Message (user-approved variant). Window/tab choice belongs to the platform app/browser.
- Selection uses the displayed snapshot, sorting and subpage, including wide tiles. Blog targets also use the rendered snapshot.
- German/English usage, troubleshooting and embedded guides updated. Automated checks open no real chats. Physical touch/platform acceptance remains open; see [test record](cpp/TESTPROTOKOLL.md).

## [2.0.6] – 2026-10-23

- Touch: tapping a blog post opens it in the default browser on the PC; tapping elsewhere and swiping change pages as before.
- Fixed: after “Save & apply” the settings window disappeared into the notification area. It now reopens after the restart.
- Fixed: a second instance (e.g. a test build) could share the settings page port; the port is now bound exclusively.
- `LICENSE.txt` and `THIRD-PARTY-NOTICES.md` are embedded in the EXE; the installer places them in the installation folder.
- Download and checksums: [v2.0.6](https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.0.6). See [test record](cpp/TESTPROTOKOLL.md) for validation status.

## [2.0.5] – 2026-10-23

- HDMI/USB-C: while the display is shown, the Windows taskbar on that screen is hidden (a tap near the bottom used to open the Start menu); it comes back when the app quits.
- Every touch gesture is logged, with a hint when touch is switched off in the settings. New configurations start with touch enabled.
- Only handed to a tester (touch confirmed on real hardware), not published separately; included in 2.0.6.

## [2.0.4] – 2026-10-22

- Overview: Previous view and Next view control the running display, with its current position below the live preview. Includes list subpages and wide tile groups; automatic cycling continues.
- German/English controls are disabled when there are no views or all views fit on screen. No save or restart needed.
- Download and checksums: [v2.0.4](https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.0.4). See [test record](cpp/TESTPROTOKOLL.md) for build and validation status.

## [2.0.3] – 2026-10-22

- HDMI/USB-C fullscreen stays above the taskbar without taking keyboard focus; hiding and restoring the output are covered.
- Native Windows touch events replace mouse emulation, handling cancelled gestures and duplicate page changes. Real mouse navigation is preserved.
- Display settings check the Windows assignment of touch devices to the selected monitor. “Assign touch display” opens the Windows wizard and pauses fullscreen output during setup.
- Release build and 86 core checks passed; 56 monitor/touch checks with injected Windows input passed. Physical touch hardware and the complete assignment wizard remain untested. [Test record](cpp/TESTPROTOKOLL.md).

## [2.0.0] – 2026-10-22 (prerelease)

- Reimplemented in C++20 under `cpp/`, using D++ for Discord and a native Win32/WebView2 settings window.
- One EXE contains app, installer, updater and uninstaller; Version 1.x settings can be imported. No Python distribution folder is required.
- WebView2 Evergreen Runtime remains external; EXE unsigned.
- 86 checks passed; native window visibly tested and COM7 comparison confirmed by the user. The first real reboot test failed because installation/autostart were redirected into the Codex package context; after correcting the installation, the user confirmed a successful Windows reboot with the tray icon appearing automatically.
- Download and checksums: [v2.0.0](https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.0.0). [Test record](cpp/TESTPROTOKOLL.md).

## [1.2] – 2026-10-21

### Added
- **Switchable English interface** (`ui.language = "de" | "en"`): settings page, display pages, messages and tray menu. The switch is under **Start** and **Display › App**; on first start the language follows the Windows language. Translations live in `i18n.py` (app) and `webui.html` (settings page); German texts remain the source.
- **English guide** `GUIDE.html` (built from `anleitung/anleitung.template.en.html`, pictures with sample data); both guides link to each other, `/anleitung?lang=en` serves the English one.
- Coffee button (PayPal) at the bottom left of the settings page, in the README and as a sponsor button on GitHub (`.github/FUNDING.yml`).
- **Custom colours** (`display.theme = "eigen"`): background, cards, header & bars, accent text, text and secondary text via colour pickers on top of the light or dark preset (`display.color_*`, empty = preset). Live preview of the current page (`POST /api/preview-theme.png`), “Reset” and a warning for low contrast (WCAG). The header text picks navy or white by itself.
- **Any resolution**: all pages draw in logical 480 × 320 coordinates and are rendered sharply at the real size (`render.ScaledDraw`). On the 3.5" display the picture stays pixel-identical. Wide bars show several pages side by side (1920 × 720: two, 1920 × 480: three).
- **Screen via HDMI/USB-C** (`display.output = "monitor"`, `monitor_output.py`): borderless full-screen window on the chosen screen (`display.monitor`, empty = first non-primary screen), no taskbar entry, does not steal focus, mouse pointer hidden. The app is now DPI-aware (real pixel sizes).
- **Touch page switching** (`display.touch`, only with screen output and when Windows reports a touchscreen): swipe left = next page, right = previous, tap in the left third = back, elsewhere = next.

### Documentation
- Bilingual repository: README, CHANGELOG, CONTRIBUTING, SECURITY and TESTPHASE also in English (`*.en.md`); issue forms and PR template are bilingual.
- README in the usual structure: badges, features, pictures with sample data (`docs/screenshots/`), quick start, logins, configuration, hardware, building, project layout, security, licence note.
- New: `CONTRIBUTING.md` (workflow, code rules, handling secrets), `SECURITY.md` (reporting vulnerabilities, security model) and a pull request template.

## [1.1] – 2026-10-21

### Added
- **Settings page** in the browser at `http://127.0.0.1:8765/`, opened via the new tray icon (double-click) or by starting the program a second time. Sections: Start, Overview (live preview, pages on/off and order, time per page, brightness), Friends, Discord, Battlefield 6, Blogs, System, Display.
- **First-run setup** for friends without prior knowledge: status of display and Discord, buttons to close and disable the vendor app, autostart via `HKCU\…\Run` without admin rights.
- **Combined friends list** (`friends.py`): Discord, Steam (official Web API) and Xbox (OpenXBL) in one list, each person only once (automatically for identical names or via “Merge people”, with suggestions for similar names), D/S/X badges per platform. PlayStation and EA deliberately not included (no official API, risk of bans). Tests in `test_friends.py`.
- **Connection status** in the Discord and Friends tabs: green with account name, count and last check, red with the error, grey when not set up.
- **Fold-out help** next to every token and key field (Discord, Steam, profile link, Xbox, EA ID, blogs) with buttons that open the right page directly.
- **Illustrated, interactive guide** `ANLEITUNG.html` (kid-friendly, “step X of N”, choose the wanted pages at the start, “Not working?” help per step), available at `/anleitung` and from the settings page. Sources in `anleitung/`.
- Guide screenshots renewed with sample names; private Xbox names are anonymised while capturing.
- **FuchsLabs design** (`brand.py`): fox orange `#F77F00` and cream `#FFF4E6` as main colours, navy `#14213D` for text, geometric fox logo for display, tray and EXE icon. Fonts Bahnschrift (headings, numbers) and Segoe UI (text), no web fonts.
- **Light/dark switch** (`display.theme`), applies to display, settings page and guide. Light is the default.
- Welcome picture on the display while no page is set up.

### Changed
- New name **FuchsLabs USB-Display**, all references to the display vendor removed (code, texts, EXE).
- Built as a standalone EXE (PyInstaller, `build.bat`); users no longer need Python. Program size reduced from 66 MB to about 36 MB.
- Discord is only loaded when a Discord page is active.
- The plain “Discord friends” page is skipped automatically while the combined list includes Discord.

### Security
- Discord token, Steam and Xbox keys are stored encrypted with Windows DPAPI (`secure.py`) and never sent to the browser or written to the log. Old plain-text tokens are encrypted on start.
- `save_config` no longer creates a plain-text backup (the token used to end up in `.bak` files).
- Pillow raised from 11.3.0 (45 known vulnerabilities) to 13.0.0; external images only as PNG/JPEG/WebP/GIF and at most 2 MB.
- Settings page: `127.0.0.1` only, host check against DNS rebinding, custom header for changes (CSRF), rejects `Sec-Fetch-Site: cross-site/same-site`, `X-Frame-Options: DENY`, `frame-ancestors 'none'`, `nosniff`.
- Feeds containing `<!ENTITY` are discarded, http/https only, responses limited to 3 MB. AVIF module excluded from the build.
- Details in `SICHERHEITSREVIEW.md` (German).

### Fixed
- Invalid JSON sent to `/api/config` now returns 400 instead of 500.
- The “Friends” tab showed “null”.

## [1.0] – 2026-10-21

First version as a Python script, then as the EXE `FuchsLabs-USB-Display-1.0.zip`.

### Added
- Own driver for the 3.5" USB display (480 × 320, serial protocol over USB CDC, RGB565, partial updates in row bands), replacing the vendor app.
- **Discord friends** page via your own bot (Presence and Server Members intents): status, activity, avatars.
- **Battlefield 6 · Leaderboard** page via `api.gametools.network`: rank with badge, K/D, win rate, players from the configuration.
- **System** page: CPU, GPU (`nvidia-smi`), RAM, drive, network via the adapter of the internet connection; CPU temperature and fan from HWiNFO shared memory. `hwinfo-einrichten.bat` sets HWiNFO up to be lightweight and restarts it every 11 hours.
- **Blog updates** page (RSS/Atom, the feed is found from the blog address), newest post per blog.
- Page rotation every 15 seconds, autostart, `DOKUMENTATION.md`.

### Fixed
- Picture was upside down: orientation `reverse_landscape`.
- Wrong network values because the vendor app measured the loopback adapter.
- Fading between pages removed: brightness commands between image data caused picture errors.
- Brightness raised from 50 to 90.
- The whole picture is resent on every page change and every 5 minutes. A stripe at a fixed spot on single-colour test pictures comes from the display or cable, not the app.

[Unreleased]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.13.0...HEAD
[2.13.0]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.12.1...v2.13.0
[2.6.0]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.5.0...v2.6.0
[2.3.0]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.2.0...v2.3.0
[1.2]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v1.1...v1.2
[1.1]: https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v1.1
