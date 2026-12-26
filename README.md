<div align="center">

Store-Ausgabe „ScreenBuddy by FuchsLabs“: [Microsoft Store](https://apps.microsoft.com/detail/9P03461RLGG0) · [Hinweise zur Store-Ausgabe](docs/STORE-DISTRIBUTION.md). [App-Datenschutz](https://fuchslabs.duckdns.org/screenbuddy/privacy/) · [Support](https://fuchslabs.duckdns.org/screenbuddy/support/).

**Companion 1.2.0 (Release `companion-v1.2.0`):** Seitenübergänge werden auf dem Gerät animiert (HUD-Scan, Slide, Fade; bildschirmsynchron und robust gegen WLAN-Schwankungen); auf Fernsehern und großen Anzeigen Hardware-Bitmaps, dadurch kaum noch lange Zeichenpausen. Ältere Companion-Versionen funktionieren weiter (der PC rechnet dann die Zwischenbilder). 1.1.2 brachte flüssige Anzeige mit bis zu 60 Bildern/s; 1.1.1 brachte Fehlerkorrekturen für die Automatik; seit 1.1.0 dunkles Standard-Design und optionale Automatik für den gekoppelten PC. Einrichtung, Freigaben und Geräteprüfgrenzen: [Companion-Anleitung](docs/COMPANION.md#automatik-companion-110).


<img src="docs/logo/fuchslabs-logo.png" alt="FuchsLabs" width="96"><br>

# ScreenBuddy

Neu in 2.10.0: [KI-Status für Claude Code und Codex](cpp/AI-STATUS.md), lokale Hooks mit Vorschau/Backup und `ai.*`-Kachelquelle. Fehlende Messwerte bleiben `n/a`; [Prüfstand und offene Arbeiten](cpp/ai-status-report.md).

KI-Nutzung: Getrennte bestätigte Konto-Opt-ins sind standardmäßig aus. Claude und Codex lesen Limits mit Zugriffstoken aus Windows-Login-Dateien über inoffizielle HTTPS-Endpunkte (änderbar, Anbieter-Duldung unklar). Konfigurierbarer Empfängerport mit Fallback. Siehe verlinkte KI-Status-Anleitung.


**Deutsch** · [English](README.en.md)

**Dein Zusatzbildschirm zeigt, was dich interessiert: Systemwerte, Freunde, Spielstände und Neuigkeiten.**

![Version](https://img.shields.io/badge/version-2.19.1-F77F00)
![Plattform](https://img.shields.io/badge/plattform-Windows%2010%20%7C%2011-14213D)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Status](https://img.shields.io/badge/status-Testphase-F77F00)
![Sprachen](https://img.shields.io/badge/sprachen-Deutsch%20%7C%20English-14213D)
![Lizenz](https://img.shields.io/badge/lizenz-MIT-green)

[![Spendier mir einen Kaffee](https://img.shields.io/badge/☕_Spendier_mir_einen_Kaffee-PayPal-00457C?style=for-the-badge&logo=paypal&logoColor=white)](https://www.paypal.me/SHerbst84)

<img src="docs/screenshots/display-system.png" width="360" alt="Systemseite im hellen Design">&nbsp;
<img src="docs/screenshots/display-freunde.png" width="360" alt="Freundesliste im hellen Design">

</div>

Windows-App für 3,5-Zoll-USB-Displays (480 × 320) und zusätzliche HDMI-/USB-C-Bildschirme, auch mit Touch. Sie läuft im Hintergrund und bietet native Windows-Einstellungen. Die C++20-App enthält den Installer in derselben EXE; Python, WebView2 und ein Visual-C++-Redistributable werden nicht benötigt.

**Neu in 2.18.0 – mehrere Ausgabegeräte gleichzeitig:** ScreenBuddy betreibt jetzt beliebige Kombinationen aus **seriellen USB-Displays** (auch mehrere), **lokalen Monitoren** (HDMI/USB, Touch je Monitor, auch mehrere) und einem **Netzwerk-Ausgang** für Companion-Geräte (mehrere Handys/Fernseher, höchstens 4 Clients). Die Geräte werden unter **Anzeige → Ausgabegeräte** als Liste verwaltet (höchstens 8 Einträge; bei mehreren USB-Displays feste COM-Ports wählen). Standardmäßig folgen weitere lokale Ausgänge der Seite des ersten Geräts (`display.sync`), jedes Gerät behält sein eigenes Layout. Fällt ein Gerät aus, laufen die anderen weiter; ScreenBuddy verbindet es alle 10 Sekunden neu. Alte Konfigurationen werden automatisch übernommen. [Einrichtung und Grenzen](docs/FUNKTIONEN.md#mehrere-ausgabegeräte-gleichzeitig) · [Changelog](CHANGELOG.md)

**Neu in 2.13.0 (18.11.2026):** Companion 1.2.0 animiert die **Seitenübergänge auf dem Gerät**; der PC überträgt je Übergang 1 statt 13–18 Bilder. Auf einem Redmi 8 sinkt die Frametime p99 von 23–24 auf 18–21 ms, unter WLAN-Schwankungen das Stottern von bis zu 21 % auf 2–5 %. Auf einem BeyondTV-Fernseher sinkt p99 von ~60 auf 25–35 ms, Frames über 33 ms von fast allen auf 0–6 je 30 s; Live-Inhalte bleiben dort bei etwa 15 Bildern/s (1080p-Dekodieren). Animationsrate-Standard für neue Installationen 60 Bilder/s. Store-Version: Einstellungen der EXE-Installation werden beim ersten Start übernommen, sofern sie noch keine eigenen hat. Messungen: [Animations-Runden](docs/ANIMATION-RUNDEN.md#2130--companion-120) · [Changelog](CHANGELOG.md)

**Neu in 2.12.1 (15.11.2026):** deutlich **flüssigere Animationen** und neue **Seitenübergänge** (Standard: HUD-Scan im Stil des Hardware-HUD; wahlweise Überblenden, Schieben oder aus, **Einstellungen → Anzeige → Animationen**). Der PC liefert jetzt stabil bis zu 60 Bilder/s; auf einem Redmi 8 mit Companion 1.1.2 steigt die angezeigte Bildrate gegenüber 2.12.0 von etwa 18/23/15 auf 59/59/58 Bilder/s (Hardware-HUD/KI-Status/eigene Ansicht). Game-Mode: Intro und Cockpit im HUD-Stil, Übergang ins Spiel und zurück; die Ziel-Display-Liste unterscheidet gleichnamige (neu gekoppelte) Geräte und zeigt verbunden/offline. Messprotokoll aller 50 Runden: [Animations-Runden](docs/ANIMATION-RUNDEN.md) · [Changelog](CHANGELOG.md)

**Neu in 2.12.0 (14.11.2026):** optionales **Hardware-HUD** für die Systemseite (Neon-Vektorgrafik, automatisch wechselnde Seiten Übersicht/GPU/CPU, Layouts für breite, normale und Hochkant-Displays), CPU-Package-Leistung in Watt aus HWiNFO und eine globale Animationsrate unter **Einstellungen → Anzeige → Animationen**, 5 bis 60, Standard 30 (`display.animation_fps`). Sie gilt für sichtbare Animationen einschließlich Hardware-HUD, KI-Status, Spotify und Übergängen; statische Seiten behalten ihren eigenen Takt, Sensoren werden nicht häufiger abgefragt. Das serielle USB-Display überträgt in einem eigenen Thread und bremst den Companion nicht mehr. Dazu erscheint Companion 1.1.1 mit Fehlerkorrekturen. [Hardware-HUD: Bedienung, Grenzen und Prüfstatus](HARDWARE-HUD-TEST.md) · [historische Bildratenanalyse](HARDWARE-HUD-FPS-ANALYSE.md) · [Changelog](CHANGELOG.md)

**Neu in 2.10.0 (07.11.2026):** Plugin-Seiten mit Zonen-Layout (Manifest v2), Dichtestufen, bedingte Anzeige, Wechselfeld, Tap-Ziele mit Link-Freigabe (standardmäßig aus), Sperrzone pro Gerät, eingebaute Seiten über den gemeinsamen Rahmen und ein Seiten-Editor sowie ein Touch-Ziel je Kachel unter **Seiten → Eigene Ansichten**. Dazu Standard-Theme `material-orange`, Spotify „zuletzt gespielt“ und BF6-Eintrag per ID. Die Companion-App bleibt 1.0.3. Hardware- und Geräteabnahme nur teilweise live; Einzelheiten in den Release-Notizen. [Release-Notizen 2.10.0](docs/RELEASE-NOTES-2.10.0.md) · [Changelog](CHANGELOG.md)

**Game-Mode (neu in 2.10.0):** Spielerkennung, optionales Logo-Intro (2,5 s) und eine eigene Ansicht für das gewählte Display, wahlweise als dauerhafte Seite mit Live-Daten. [Einrichtung, Messwertgrenzen und Prüfstand](docs/GAME-MODE.md).

**P8-4 (lokale Entwicklung):** Eigene Ansichten bieten Claude-, Codex- und Limits-Kacheln über den vorhandenen KI-Renderer. Unbekannte Limits bleiben `n/a`; KI separat aktivieren. [Bedienung und Portkonflikt](docs/PHASE8-EIGENE-ANSICHTEN.md).

**Eigene Ansichten (seit 2.10.0):** Unter **Seiten → Eigene Ansichten** lassen sich Quellen als Mini-Kacheln kombinieren, speichern und je aktivem Display anordnen. Offline-Geräte erscheinen nicht als Editor-Tab; ihre Layouts bleiben erhalten. [Bedienung, Grenzen und Prüfstatus](docs/PHASE8-EIGENE-ANSICHTEN.md).

**Neu in 2.9.5:** Menü mit Ansicht, Seiten und App; **Farben & Design unter Ansicht**, inklusive direkter Installation signierter Store-Themes. [Menü und Theme-Anleitung](docs/NAVIGATION.md).

**Neu in 2.9.4:** Streaming-Film oder -Serie antippen öffnet die passende TMDB-Infoseite am PC im Browser; Cover auf der Spotify-Seite antippen öffnet die Spotify-App am PC. TMDB-Key-Beantragung mit einfachen Feldbeispielen. [Release-Notizen 2.9.4](docs/RELEASE-NOTES-2.9.4.md). Neue Tabs folgen der Browsereinstellung; auf dem Windows-Test-PC mit Chrome geprüft.

**Neu in 2.9.3:** PlayStation-Freunde in der gemeinsamen Freundesliste (Marke „P“, Online-Status und gespieltes Spiel). Sony bietet dafür keine offizielle Schnittstelle: Die Funktion nutzt den NPSSO-Code der PlayStation-Anmeldung, ist **inoffiziell**, **optional**, **standardmäßig aus** und geschieht **auf eigenes Risiko** (Sony kann sie jederzeit ändern oder das Konto einschränken). Der Code wird DPAPI-verschlüsselt gespeichert und nur an Sony gesendet; ein Autorisierungscode mit Punkt (`v3.…`) wird akzeptiert. [Release-Notizen 2.9.3](docs/RELEASE-NOTES-2.9.3.md).

**Neu in 2.9.2:** Cupertino: einblendbare Sidebar und optionaler Inspector; Fluent: Seitensuche und Zurück-Verlauf; Material: fünf Hauptziele, Unterseiten und schwebende Speicheraktion bei Änderungen. Auch die Systemanzeige nutzt je Profil einen anderen Aufbau. Cupertino-, Fluent- und Material-Designprofile steuern Formen, Typografie, Abstände und native Interaktionsrückmeldung zusätzlich zu Farben. [Details und Grenzen](docs/THEMES.md#designsysteme-ab-292).

Alle drei Designsysteme erhalten eigene Hell-/Dunkel-Paletten; sechs Beispiele und der native Hell/Dunkel-Schalter werden gemeinsam gepflegt.

**In 2.9.1:** drei installierbare Store-Themes, Tooltips an Statuspunkten, Key-Hilfe mit offiziellen Links, Erkennung von Audiogerätewechseln, simulierte Amplifier-Anzeige bei Remote-Wiedergabe und wählbare Balkenfarben; Korrekturen für Kontrast und Pinsel-Cache. [Release-Notizen 2.9.1](docs/RELEASE-NOTES-2.9.1.md).

**Neu in 2.9.0:** Farben & Design (An Windows anpassen, eigene Themes mit Editor, Import/Export und drei Beispiel-Themes), einheitliche Statuspunkte mit Legende in der Navigation, faire Mischung aller gewählten Anbieter auf der Streaming-Seite, Spektrum-Amplifier auf der Spotify-Seite, Android-TV-Einstieg der Companion-App und das offizielle TMDB-Logo. [Release-Notizen 2.9](docs/RELEASE-NOTES-2.9.md).

**Neu in 2.8.0:** Spotify-Seite (Titel, Cover, Touch-Tasten; [Anleitung](docs/SPOTIFY.md)) und Seite „Neu bei Streaming“ mit TMDB-Daten; Fehlerkorrektur im Uninstall-Schutz für Testinstanzen. [Release-Notizen 2.8](docs/RELEASE-NOTES-2.8.md).

**Neu in 2.7.0:** mehrere Companion-Geräte gleichzeitig (synchron oder unabhängig), sortier- und ausblendbare Plugin-Seiten, signierte Store-Vorschaubilder, interaktive Plugin-Werkstatt; Store-Installationen bleiben ausgeschaltet, bis du sie aktivierst. [Release-Notizen 2.7](docs/RELEASE-NOTES-2.7.md).

## Inhalt

- [Funktionen](#funktionen)
- [Bilder](#bilder)
- [Schnellstart](#schnellstart)
- [Konfiguration](#konfiguration)
- [Unterstützte Hardware](#unterstützte-hardware)
- [Selbst bauen und entwickeln](#selbst-bauen-und-entwickeln)
- [Projektaufbau](#projektaufbau)
- [Sicherheit und Datenschutz](#sicherheit-und-datenschutz)
- [Testphase und Rückmeldungen](#testphase-und-rückmeldungen)
- [Dokumente](#dokumente)
- [Lizenz](#lizenz)

## Funktionen

| Seite | Inhalt | Quelle | Aktualisierung |
|---|---|---|---|
| **System** | CPU (Last, Takt, Temperatur, Lüfter), GPU (Last, Temperatur, Lüfter, VRAM), RAM, Datenträger, Netzwerk mit Verlauf | Windows-APIs, GPU-Werte über NVIDIA NVML beziehungsweise AMD ADL (verfügbare Messwerte hängen von GPU und Treiber ab), HWiNFO-Shared-Memory | quellenabhängig: CPU, RAM und Netzwerk etwa jede Sekunde, GPU/HWiNFO etwa alle 2 s |
| **Freunde** | Discord, Steam, Xbox und (neu in 2.9.3, optional) PlayStation in einer Liste; Konten lassen sich manuell verknüpfen, gleiche Namen werden automatisch zusammengeführt (abschaltbar); pro Freund ist ein eigener Anzeigename möglich | eigener Discord-Bot, Steam Web API, [OpenXBL](https://xbl.io), PlayStation nur über Sonys inoffizielle Schnittstelle (NPSSO-Code, Standard: aus) | sofort / 1 min / 3 min / 2 min |
| **Discord-Freunde** | Status, Aktivität, Avatar | eigener Discord-Bot | sofort |
| **Battlefield 6 · Rangliste** | eingetragene EA-Freunde nach Rang, mit Abzeichen, K/D und Siegquote | [gametools.network](https://api.gametools.network) | 15 min |
| **Fußball** (neu in 2.16.0) | nächstes Spiel mit Live-Stand und Torschützen, weitere Spiele, Tabelle und voraussichtlicher Sender für bis zu fünf Lieblingsvereine (1.–3. Liga und Premier League); ohne Vereinswappen | [OpenLigaDB](https://www.openligadb.de) (ODbL 1.0), ohne Anmeldung | 1 h, im Spiel 1 min |
| **FuchsDeck** (neu in 2.17.0) | eigene Tastenseiten: Programme, Webseiten, Tastenkombis, Text, Medien, Home Assistant, Makros, Ordner, eigene PNG/GIF; Auslösen per Touch oder freigegebener Companion-App | [Beschreibung](docs/FUNKTIONEN.md#fuchsdeck-eigene-tasten-ab-2170) | sofort |
| **Blog-Updates** | neuester Beitrag je Blog; den Feed findet die App selbst | RSS/Atom | 30 min |
| **Streaming-Neustarts** (neu in 2.8.0) | neue Filme und Serien der letzten 30 Tage bei deinen gewählten Streaming-Anbietern (Titel, Datum, Film/Serie, Anbieter) | [TMDB](https://www.themoviedb.org) API, Anbieterdaten von JustWatch; eigener Key | 1 h |
| **Home Assistant** | bis zu 4 Sensoren (Wert, Einheit) oder Schalter (per Touch schaltbar) | Home-Assistant-REST-API | 15 s |
| **Spotify** (neu in 2.8.0) | aktueller Titel mit Cover und Fortschritt, Amplifier-Balken im Querformat; mit Touch Zurück/Pause/Weiter (Premium) | Spotify Web API, [Anleitung](docs/SPOTIFY.md) | 4 s |
| **Plugins** | eigene Seiten aus geprüften, deklarativen Plugins | Plugin-Store oder lokales Manifest | je Plugin |

Battlefield 6: EA bietet keine öffentliche Statistik-Schnittstelle; gametools.network ist ein Community-Dienst und findet Konten zeitweise nicht. Dann bleiben die zuletzt geladenen Werte mit „Stand …“ stehen. Erscheint ein Konto nie, in BF6 die Datenfreigabe prüfen.

<img src="docs/logo/tmdb.svg" height="14" alt="TMDB-Logo"> *Streaming-Neustarts nutzen die TMDB-API: This product uses the TMDB API but is not endorsed or certified by TMDB. Anbieterdaten: JustWatch.*

Dazu kommen:

- **Natives Windows-Einstellungsfenster** (Direct2D/DirectWrite, ohne WebView2) mit Live-Vorschau, Seitenreihenfolge, Verbindungsstatus je Plattform und aufklappbaren Hilfen neben jedem Schlüsselfeld. Der lokale Dienst unter `http://127.0.0.1:8765/` stellt die lokale Schnittstelle sowie die Anleitung unter `/anleitung` und die Plugin-Werkstatt unter `/plugin-werkstatt` bereit; die Companion-Verbindung läuft getrennt über Port 8777.
- **Ersteinrichtung ohne Vorkenntnisse**: erkennt das Display, beendet auf Wunsch die Hersteller-App, Autostart ohne Administratorrechte. Den Autostart der Hersteller-App deaktiviert nur die Standalone-Ausgabe; in der Store-Ausgabe verwaltest du ihn außerhalb der App (Windows-Aufgabenplanung)
- **Plugin-Store** (ab 2.6.0, abschaltbar): signierter Store mit Prüfung vor der Installation; Plugins bleiben aus, bis du sie aktivierst. Mehr: [Plugin-Store und Plugins](docs/FUNKTIONEN.md#plugin-store-und-plugins-ab-260)
- **Android-Companion** (ab 2.3.0, mehrere Geräte ab 2.7.0): Handy oder Tablet als weitere Anzeige, Kopplung per QR-Code oder PIN. Mehr: [Companion](docs/FUNKTIONEN.md#android-companion-app-ab-230-mehrere-geräte-ab-270)
- **Design**: sechs Themes (FuchsLabs, Material, Cupertino, Fluent, Vice Sunset, Taktik-HUD) jeweils in Hell oder Dunkel, **An Windows anpassen** (live), Farben je Theme und Modus individuell anpassbar (Kontrastwarnung), siehe [docs/THEMES.md](docs/THEMES.md)
- **Jede Auflösung**: Seiten werden scharf auf die echte Größe gerendert; breite Leisten zeigen mehrere Seiten nebeneinander
- **HDMI/USB-C-Bildschirme** als randloses Vollbild über der Taskleiste, optional mit **Touch** (wischen oder tippen zum Blättern, Tipp auf Beiträge, Freunde, Spieler und Systemkarten öffnet passende Ziele); Prüfung und Einrichtung der Windows-Touch-Zuordnung unter **Anzeige**. Details: [Touch und Update-Hinweis](docs/FUNKTIONEN.md#systemseite-per-touch-und-update-hinweis-ab-220), [Touch-Ziele](docs/FUNKTIONEN.md#touch-ziele-und-spielstunden-ab-208)
- **Home Assistant** mit Sensoren und Schaltern: [Einrichtung und Sicherheitshinweise](docs/FUNKTIONEN.md#home-assistant-ab-210)
- **Deutsch oder Englisch**: Einstellungsseite, Display und Infobereich lassen sich umschalten; beim ersten Start folgt die Sprache Windows
- **Bebilderte Anleitung** zum Durchklicken, verständlich auch für Kinder, in der EXE eingebettet auf Deutsch und Englisch
- **Seiten weiterschalten** per Knopfdruck (Companion-Seite der Einstellungen): [Beschreibung](docs/FUNKTIONEN.md#ansichten-durchblättern-ab-204)
- **Update-Hinweis** (Standalone-Ausgabe, abschaltbar): meldet höchstens einmal am Tag eine neue GitHub-Version, installiert aber nie selbst
- **Eine EXE** (Standalone-Ausgabe) für Installation, Updates und Deinstallation
- **Store-Ausgabe**: Updates und Deinstallation über Windows/Microsoft Store, Daten im `LocalState` des Pakets; keine GitHub-Updateprüfung

## Bilder

| Display | |
|---|---|
| <img src="docs/screenshots/display-bf6-dunkel.png" width="380" alt="Battlefield-6-Rangliste im dunklen Design"> | <img src="docs/screenshots/display-blogs-dunkel.png" width="380" alt="Blog-Updates im dunklen Design"> |
| Battlefield-6-Rangliste (Dunkel) | Blog-Updates (Dunkel) |

| Einstellungsfenster (2.10.0, Standard-Design Material-Orange) | |
|---|---|
| <img src="docs/screenshots/2.10/de/01-uebersicht.png" width="380" alt="Einstellungsfenster, Übersicht mit Live-Vorschau"> | <img src="docs/screenshots/2.10/de/12-zonen-editor.png" width="380" alt="Zonen-Editor für Plugin-Seiten"> |
| Übersicht mit Live-Vorschau | Zonen-Editor (Plugin-Seiten, neu in 2.10.0) |
| <img src="docs/screenshots/2.10/de/10-eigene-ansichten.png" width="380" alt="Eigene Ansichten: Kacheln zu eigenen Seiten kombinieren"> | <img src="docs/screenshots/2.10/de/07-game-mode.png" width="380" alt="Game-Mode-Einstellungen"> |
| Eigene Ansichten (Kacheln, Raster, Touch-Ziele) | Game-Mode: Spielerkennung, Intro, Ziel-Display |
| <img src="docs/screenshots/2.10/de/06-ki-status.png" width="380" alt="KI-Status mit Claude- und Codex-Karten"> | <img src="docs/screenshots/2.10/de/09-spotify.png" width="380" alt="Spotify-Einstellungen mit zuletzt gespieltem Titel"> |
| KI-Status (Claude Code, Codex) | Spotify, mit „zuletzt gespielt“ und Cover-Tipp |

<p align="center"><img src="docs/screenshots/2.10/game-mode-intro.gif" width="480" alt="Game-Mode-Intro: Logo-Animation beim Spielstart"><br>Game-Mode-Intro beim Spielstart (2,5 s)</p>

Alle Bilder zeigen Beispieldaten einer Testinstanz. Die Display-Bilder oben stammen teils aus früheren Versionen.

## Schnellstart

1. Die Store-Ausgabe über den [Microsoft Store](https://apps.microsoft.com/detail/9P03461RLGG0) installieren. Alternativ die Standalone-Ausgabe **ScreenBuddy.exe** aus dem [neuesten Release](https://github.com/PapaFuchs84/ScreenBuddy/releases/latest) herunterladen: nur als vertrauenswürdig signierte und zeitgestempelte Auslieferung verwenden (Dateieigenschaften → Digitale Signaturen) und zusätzlich mit `SHA256SUMS.txt` prüfen. Frühere Standalone-Releases waren teils unsigniert (historisch). Die Schritte 3 bis 5 beschreiben die Standalone-Ausgabe. Die Companion-App für Android ist ein separater Download (Version siehe Release-Seite).
2. Windows 10/11 x64 verwenden. Ab Version 2.5 wird **keine** Microsoft Edge WebView2 Runtime mehr benötigt; die frühere Version 2.3.0 braucht sie noch.
3. Display anschließen, EXE starten und den Installer abschließen. Standardziel: `%LOCALAPPDATA%\FuchsLabs\USB-Display`, ohne Administratorrechte.
4. Bei der ersten Einrichtung öffnet sich ein **eigenes Windowsfenster**. Gewünschte Seiten aktivieren und die Datenquellen einrichten, dann **Speichern & anwenden**.
5. Später öffnen ein Doppelklick auf das ScreenBuddy-Symbol im Infobereich, dessen Menüpunkt **Einstellungen öffnen** oder ein erneuter Start der installierten App das Einstellungsfenster. Dessen Schließen lässt das Display weiterlaufen; **Beenden** im Infobereich stoppt die App.

Der Installer kann Einstellungen aus Version 1.x übernehmen und bewahrt den alten Ordner mit dem Zusatz `-1.x-alt` auf. Bei einem Update bleibt eine vorhandene Zielkonfiguration erhalten. Vor jedem Upgrade EXE, `config.toml` und `companion.json` sichern. Die bebilderte Anleitung öffnet sich über **Anleitung öffnen** im Menü des ScreenBuddy-Symbols im Standardbrowser und ist in der EXE eingebettet.

Für einen HDMI-/USB-C-Touchscreen unter **Anzeige** den vorgesehenen Monitor wählen. Erscheinen Berührungen auf einem anderen Bildschirm, **Touch-Bildschirm zuordnen** öffnen: andere Bildschirme mit Enter überspringen und den vorgesehenen Touchscreen berühren. Danach **Erneut prüfen** wählen. Die USB-Touchverbindung muss bestehen. Details im [Schnellstart](ANLEITUNG.md#hdmiusb-c-und-touch).

### Zugänge für die Datenquellen

| Quelle | Was du brauchst | Kosten |
|---|---|---|
| Discord | eigener Bot im [Developer Portal](https://discord.com/developers/applications) mit *Presence Intent* und *Server Members Intent*, auf deinen Server eingeladen | kostenlos |
| Steam | [Steam-Web-API-Schlüssel](https://steamcommunity.com/dev/apikey) und dein Profil-Link; Freundesliste im Profil auf „Öffentlich“ | kostenlos |
| Xbox | Schlüssel von [OpenXBL](https://xbl.io) | kostenlose Stufe |
| PlayStation (optional, inoffiziell) | NPSSO-Code deiner PlayStation-Anmeldung; läuft nach etwa zwei Monaten ab, wirkt wie ein Passwort, Nutzung auf eigenes Risiko | kostenlos |
| Battlefield 6 | nur die EA-IDs deiner Freunde | kostenlos |
| CPU-Temperatur, Lüfter und CPU-Watt | [HWiNFO64](https://www.hwinfo.com/) mit aktivierter Shared-Memory-Ausgabe und passenden Sensoren, eingerichtet mit `hwinfo-einrichten.bat` | kostenlos; in der kostenlosen Ausgabe ist Shared Memory laut [HWiNFO-Lizenzübersicht](https://www.hwinfo.com/licenses/) auf 12 Stunden begrenzt |

Ein automatischer EA-Freundesabruf ist bewusst nicht eingebaut (keine offizielle Schnittstelle). PlayStation-Freunde gibt es nur über Sonys inoffizielle Schnittstelle (NPSSO-Code, auf eigenes Risiko; Sony kann sie jederzeit ändern oder das Konto einschränken). Sie ist optional und standardmäßig aus.

## Konfiguration

Alles lässt sich in der Einstellungsseite einstellen. Die reguläre Installation der Standalone-Ausgabe speichert `config.toml` und `usb-display.log` unter `%LOCALAPPDATA%\FuchsLabs\USB-Display`; die Store-Ausgabe verwendet den `LocalState`-Ordner des Pakets. Eigene Pfade per `-c` und `--log` haben Vorrang. Ein Auszug:

```toml
[display]
output = "serial"          # "serial" = 3,5"-USB-Display, "monitor" = HDMI/USB-C-Bildschirm
orientation = "landscape"  # auch reverse_landscape, portrait, reverse_portrait
brightness = 90
page_seconds = 15
pages = ["system", "friends", "discord", "bf6", "rss", "streaming", "homeassistant", "spotify"]   # Reihenfolge
theme = "dunkel"           # "dunkel" (FuchsLabs), "hell", "material-dunkel", "cupertino-hell", ... oder "windows"
touch = true               # nur bei output = "monitor"

[bf6]
enabled = true
players = ["FuchsKumpel", "Lena_Sniper@psn"]

[rss]
enabled = true
feeds = ["https://winfuture.de/"]

[streaming]
enabled = true
region = ""                # leer = Deutsch: DE, Englisch: US
providers = ["8|Netflix", "337|Disney+"]   # TMDB-Provider-IDs; der Key steht verschlüsselt in api_key

[spotify]
enabled = true
client_id = ""             # Client-ID deiner Spotify-Developer-App

[homeassistant]
enabled = true
url = "http://homeassistant.local:8123"
entities = ["sensor.wohnzimmer_temperatur", "light.stehlampe"]
```

Tokens und Schlüssel stehen dort nur verschlüsselt (`dpapi:…`). Alle Schlüssel mit Standardwerten beschreibt [`DOKUMENTATION.md`](DOKUMENTATION.md#4-konfigurationsdatei). Die Sprache steht unter `[ui]` als `language = "de"` oder `"en"`.

### Kommandozeile

| Option | Wirkung |
|---|---|
| `-c DATEI` | andere Konfigurationsdatei verwenden |
| `--demo` | alle Seiten mit Beispieldaten zeigen |
| `--no-lcd` | ohne Display starten (zum Testen der Einstellungsseite) |
| `--preview ORDNER` | jedes Bild zusätzlich als PNG speichern |
| `--log DATEI`, `-v` | Protokoll in eine Datei, ausführlich |

## Unterstützte Hardware

| Gerät | Anschluss | Hinweis |
|---|---|---|
| 3,5"-USB-Display 480 × 320 („Revision A“) | USB (serielle Schnittstelle, 115200 Baud) | wird automatisch gefunden; COM-Port bei Bedarf von Hand |
| Zusatzbildschirm beliebiger Größe (Beispiel in den Tests: 1920 × 720) | HDMI oder USB-C (DisplayPort) | randloses Vollbild auf dem gewählten Bildschirm, optional Touch |
| Android-Handy oder -Tablet (Android 8+) | WLAN/USB-Tethering, Companion-App | mehrere Geräte möglich |
| GPU-Werte | NVIDIA (NVML) beziehungsweise AMD (ADL), jeweils mit Treiber | verfügbare Messwerte hängen von GPU und Treiber ab; fehlende Werte zeigen „–“ |

## Selbst bauen und entwickeln

Voraussetzungen: Windows x64, Visual Studio Build Tools 2022 mit C++/Windows SDK und CMake/Ninja sowie ein eingerichteter vcpkg-Checkout unter `%USERPROFILE%\FuchsLabs\vcpkg`.

```bat
git clone https://github.com/PapaFuchs84/ScreenBuddy.git
cd ScreenBuddy\cpp
build.bat nopause
```

Der C++-Build installiert die Abhängigkeiten aus dem festgelegten vcpkg-Manifest/Overlay, baut Release, führt Kern-, Plugin-, Monitor-, Companion- und isolierte Installer-Prüfungen aus und erzeugt lokal `cpp\dist\ScreenBuddy.exe`. Die `build.bat` im Repository-Hauptordner gehört zur historischen Python-Version 1.x. Details: [C++-Buildhinweise](cpp/README.md#build), [Architektur](docs/ARCHITEKTUR.md) und [Mitarbeiten](CONTRIBUTING.md).

Übersetzungen: `cpp/src/i18n.cpp` für App/Display, native Texte unter `cpp/src/ui_page_*.cpp`. WebView2-Dateien liegen nur noch unter `cpp/third_party/webview2` und werden nicht eingebunden; `/` liefert keine HTML-Einstellungen mehr aus.

## Design

ScreenBuddy folgt der FuchsLabs-Markenrichtlinie „Rute“: Zeichen, Farben, Schrift Commissioner und App-Icon stehen in [`branding/`](branding/) (Quellen als SVG, Generator `branding/tools/build_assets.py`). Die App-Farbe von ScreenBuddy ist Petrol-Türkis `#0092AB`; Hell und Dunkel folgen dem Windows-Design. Die Android-App heißt **ScreenBuddy Companion** (Paket-ID `de.fuchslabs.display` bleibt, damit Updates funktionieren). Details: [docs/BRANDING.md](docs/BRANDING.md).

## Projektaufbau

| Pfad | Aufgabe |
|---|---|
| `cpp/src/` | C++-App, Displayausgabe, Datenquellen, natives Einstellungsfenster und Installer |
| `cpp/res/` | Eingebettete Anleitungen, Symbol und Versionsressourcen |
| `cpp/tests/` | C++-Prüfungen |
| `cpp/overlay-ports/`, `cpp/vcpkg.json` | Abhängigkeiten und D++-Buildkonfiguration |
| `cpp/TESTPROTOKOLL.md` | Lokaler Windows-/Displaytest |
| `android/` | Companion-App für Android („ScreenBuddy Companion“) |
| `branding/` | Markenrichtlinie „Rute“: Logo, Icons, Schrift, Generatoren |
| `docs/` | Fachdokumentation, siehe [Übersicht](docs/README.md) |
| `*.py`, `build.bat` im Hauptordner, `anleitung/` | Historischer Python-Stand 1.x und Generator für die aktuelle DE/EN-Anleitung |

## Sicherheit und Datenschutz

- Läuft **ohne Administratorrechte**, ohne Telemetrie, ohne Konto. Neben den eingerichteten Datenquellen kann der abschaltbare Plugin-/Theme-Katalog Netzwerkzugriffe auslösen. Die Standalone-Ausgabe fragt für den abschaltbaren Update-Hinweis die öffentlichen GitHub-Releases ab (höchstens 1× am Tag, ohne Schlüssel); Updates der Store-Ausgabe verwaltet Microsoft.
- Zugangsdaten werden mit **Windows-DPAPI** verschlüsselt gespeichert, nie protokolliert und nie an den Browser gegeben.
- Der lokale Dienst ist **nur auf `127.0.0.1`** erreichbar und gegen DNS-Rebinding, CSRF und Einbetten in fremde Seiten geschützt.
- HTTPS-Verbindungen prüfen Zertifikate. Home Assistant und RSS können konfigurierte HTTP-Adressen verwenden (Home Assistant nimmt ohne Schema-Angabe HTTP an); der Companion verwendet TLS mit Zertifikat-Pinning. Pakete sind auf genaue Versionen festgelegt.

Historischer Python-1.x-Prüfbericht: [`SICHERHEITSREVIEW.md`](SICHERHEITSREVIEW.md); er ist kein vollständiger Audit der C++-Version. Aktueller Prüfstatus 2.12.0: [Hardware-HUD-Prüfseite](HARDWARE-HUD-TEST.md#grenzen-und-prüfstatus) und [Changelog](CHANGELOG.md). Frühere Prüfungen: das [Testprotokoll](cpp/TESTPROTOKOLL.md) enthält den Eintrag „Release 2.9.4“ (31.10.2026); die Release-Notizen zu 2.9.x stehen unter [Dokumente](#dokumente). Eine Lücke meldest du wie in [`SECURITY.md`](SECURITY.md) beschrieben, bitte nicht als öffentliches Issue.

## Testphase und Rückmeldungen

Die App ist in der Testphase. Fehler und Ideen bitte über **Issues → New issue** mit den Vorlagen „Fehlerbericht“ oder „Idee oder Rückmeldung“ melden. Wo das Protokoll `usb-display.log` liegt und was nie mitgeschickt werden darf, steht in [`TESTPHASE.md`](TESTPHASE.md).

**Prüfstand 2.9.4:** Release-Build und automatisierte Suiten grün (3327 Kernprüfungen), zwei Installerchecks, 39 App-Integrations- und 17 Mehrgeräteprüfungen. Nach Update auf dem Windows-Test-PC: korrekte neue Chrome-Tabs für Film und Serie sowie Spotify-Cover-Absprung mit echten Redmi-ADB-Tipps bestätigt; TMDB-Hilfe DE/EN visuell geprüft. Konfiguration nach Tests bytegleich zurückgestellt. Physische Finger, Pixel/TV und weitere Browser nicht geprüft. [Details](docs/RELEASE-NOTES-2.9.4.md).

**Prüfstand 2.9.3:** Release-Build mit allen eingebauten Suiten grün (u. a. 1357 Kern-, 119 TMDB-, 251 Plugin-, 127 Store-, 140 Transport-, 135 Settings-, 361 Companion-Prüfungen, zwei Installerchecks); die EXE meldet 2.9.3; auf dem Echtsystem waren COM7 verbunden und der Companion-Server gestartet, Redmi und Android-TV zeigten Seiten (adb-Screenshots). PlayStation live lieferte mit frischem Code ein Konto. **Nicht geprüft:** PlayStation-Status/Spiel auf den Geräten, Store-Installation/-Update über die Oberfläche und physische Abnahme. Einzelheiten und Grenzen: [Testprotokoll](cpp/TESTPROTOKOLL.md). Vorheriger Stand: [Release-Notizen 2.8](docs/RELEASE-NOTES-2.8.md) (1.507 Prüfungen). Ältere Prüfstände: [Historie](docs/PRUEFSTAND-HISTORIE.md).

## Dokumente

Alle Dokumente nach Zielgruppe: [`docs/README.md`](docs/README.md). Die wichtigsten:

| Datei | Inhalt |
|---|---|
| [`README.en.md`](README.en.md) | dieses README auf Englisch |
| [`ANLEITUNG.md`](ANLEITUNG.md) | Schnellstart für Anwender |
| [`docs/FUNKTIONEN.md`](docs/FUNKTIONEN.md) | Funktionen im Detail ([English](docs/FEATURES.en.md)) |
| [`DOKUMENTATION.md`](DOKUMENTATION.md) | ausführliche Referenz: Seiten, Einstellungen, `config.toml`, HWiNFO, Fehlerbehebung |
| [`docs/ARCHITEKTUR.md`](docs/ARCHITEKTUR.md) | Architektur für Entwickler |
| [`docs/PLUGIN-SYSTEM.md`](docs/PLUGIN-SYSTEM.md) | Plugin-Anleitung ([English](docs/PLUGIN-SYSTEM.en.md)), [Tutorial](docs/PLUGIN-TUTORIAL.md), [Store-Bedingungen](docs/PLUGIN-STORE-BEDINGUNGEN.md) |
| [`docs/GAME-MODE.md`](docs/GAME-MODE.md) | Game-Mode im Entwicklungszweig: Einrichtung und Messwertgrenzen ([English](docs/GAME-MODE.en.md)) |
| [`HARDWARE-HUD-TEST.md`](HARDWARE-HUD-TEST.md) | Hardware-HUD und Animationsrate (neu in 2.12.0; [English](HARDWARE-HUD-TEST.en.md)) |
| [`docs/COMPANION.md`](docs/COMPANION.md) | Companion einrichten ([English](docs/COMPANION.en.md)) |
| [`docs/RELEASE-NOTES-2.10.0.md`](docs/RELEASE-NOTES-2.10.0.md) | Release-Notizen zur früheren Version 2.10.0 |
| [`docs/RELEASE-NOTES-2.9.5.md`](docs/RELEASE-NOTES-2.9.5.md) | Release-Notizen 2.9.5 (frühere: [2.9.4](docs/RELEASE-NOTES-2.9.4.md), [2.9.2](docs/RELEASE-NOTES-2.9.2.md), [2.9.1](docs/RELEASE-NOTES-2.9.1.md), [2.9](docs/RELEASE-NOTES-2.9.md)) |
| [`CHANGELOG.md`](CHANGELOG.md) | Änderungen je Version ([English](CHANGELOG.en.md)) |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | Mitarbeiten ([English](CONTRIBUTING.en.md)) |
| [`SECURITY.md`](SECURITY.md) | Sicherheitslücken melden ([English](SECURITY.en.md)) |
| [`TESTPHASE.md`](TESTPHASE.md) | Rückmeldungen in der Testphase ([English](TESTPHASE.en.md)) |
| [`PROTOKOLL.md`](PROTOKOLL.md) | Entstehungsverlauf und Entscheidungen |

## Unterstützen

Dir gefällt die App? Über einen Kaffee freut sich FuchsLabs: [☕ paypal.me/SHerbst84](https://www.paypal.me/SHerbst84)

## Lizenz

Der Code steht unter der [MIT-Lizenz](LICENSE), © 2026 FuchsLabs. Name und FuchsLabs-Zeichen sind ausgenommen ([TRADEMARKS.md](TRADEMARKS.md)). Für eingebundene Drittkomponenten gelten deren eigene Lizenzen ([THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)).

Battlefield, Discord, Steam, Xbox und PlayStation sind Marken ihrer jeweiligen Inhaber. FuchsLabs steht in keiner Verbindung zu ihnen.
