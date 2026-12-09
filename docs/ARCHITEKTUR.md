# ScreenBuddy · Architektur (arc42 kompakt)

Stand: Entwicklungsstand 2.10.0 (zuletzt veröffentlicht: 2.9.5; Branch `feature/zonen-layout`). Bausteine und Modulnamen am 06.11.2026 stichprobenartig gegen `cpp/src/` geprüft. Dieses Dokument ist aus der Repository-Struktur (`cpp/src/`), dem [C++-README](../cpp/README.md) und den Release-Notizen abgeleitet. Aussagen zu einzelnen Dateien beruhen auf deren Namen und den dokumentierten Funktionen; was nicht im Quellcode nachgeprüft wurde, steht unter [Offene Punkte](#9-offene-punkte).

## 1. Einführung und Ziele

ScreenBuddy ist eine native Windows-App (C++20, eine EXE inklusive Installer) für 3,5-Zoll-USB-Displays (480 × 320) und zusätzliche HDMI-/USB-C-Bildschirme, optional mit Touch. Android-Geräte lassen sich über die Companion-App als weitere Anzeige koppeln.

| Ziel | Bedeutung |
|---|---|
| Einsatz ohne Vorkenntnisse | Assistent, Auto-Erkennung, bebilderte Anleitung DE/EN |
| Sicher | keine Administratorrechte, DPAPI für Schlüssel, Loopback-Dienst, geprüfte Plugins |
| Effizient | eine EXE, kein Python, kein WebView2 (ab 2.5), kein Visual-C++-Redistributable |
| Erweiterbar | deklarative, signierte Plugins aus dem Store |

## 2. Randbedingungen

- Windows 10/11 x64; Build mit Visual Studio Build Tools 2022, CMake/Ninja, vcpkg (Details: [`cpp/README.md`](../cpp/README.md#build)).
- Abhängigkeiten statisch gelinkt (u. a. D++ für Discord, OpenSSL).
- Die Windows-EXE ist unsigniert; Prüfsummen stehen in `SHA256SUMS.txt` am Release.
- MIT-Lizenz; Name und Logo per [Markenhinweis](../TRADEMARKS.md) ausgenommen.

## 3. Kontext

```mermaid
flowchart LR
  user[Nutzer] --> settings[Natives Einstellungsfenster]
  app[ScreenBuddy.exe]
  settings <--> app
  app --> lcd[USB-Display seriell COM]
  app --> mon[HDMI/USB-C-Bildschirm + Touch]
  app <-->|TLS WebSocket 8777, QR/PIN| phone[Android-Companion]
  app --> discord[Discord-Bot]
  app --> steam[Steam Web API]
  app --> xbox[OpenXBL]
  app -.->|optional, inoffiziell, NPSSO| psn[PlayStation Network]
  app --> spotify[Spotify Web API]
  app --> bf6[gametools.network]
  app --> rss[RSS/Atom-Feeds]
  app --> tmdb[TMDB API v3 + JustWatch-Anbieterdaten]
  app --> ha[Home Assistant REST]
  app --> gh[GitHub Releases: Update-Hinweis]
  app --> store[Plugin-Store ScreenBuddy-Plugins]
  app --> hw[HWiNFO Shared Memory / nvidia-smi / Windows-APIs]
```

## 4. Lösungsstrategie

- **Ein Prozess, mehrere Ausgaben:** Seiten werden einmal pro Ausgabegröße gerendert und an USB-Display, Monitor und Companion geliefert. Seit dem Mehr-Ausgabe-Betrieb (nicht veröffentlicht) laufen beliebige Kombinationen gleichzeitig: mehrere serielle USB-Displays, mehrere lokale Monitore und ein Netzwerk-Ausgang; die Liste steht in `display.outputs` (höchstens 8 Einträge).
- **Datenquellen entkoppelt:** jede Quelle liefert Modelle (`models.h`), die Renderer ist von den Quellen getrennt.
- **Selbst gezeichnete Oberfläche** (Direct2D/DirectWrite) statt WebView2; der lokale HTTP-Dienst (`webui`, Standardport 8765, nur `127.0.0.1`) bleibt als Schnittstelle und für die eingebettete Anleitung; `/` liefert keine HTML-Einstellungsseite mehr.
- **Sicherheit durch Voreinstellung:** Plugins sind rein deklarativ, Installationen bleiben ausgeschaltet, Hosts brauchen Freigabe.

## 5. Bausteinsicht

Gruppierung nach den Dateien in `cpp/src/`:

| Baustein | Dateien | Aufgabe |
|---|---|---|
| Start und Ablauf | `main`, `app`, `tray` | Prozessstart, Hauptschleife, Infobereich-Symbol |
| Installation | `installer`, `winsetup`, `update` | Installer in der EXE, Windows-Einrichtung/Autostart, Update-Hinweis |
| Konfiguration | `config`, `secure`, `i18n`, `brand`, `theme`, `key_help` | `config.toml`, DPAPI-Schlüssel, DE/EN-Texte, CI, Farbdesigns und Designsysteme, Schlüssel-Hilfen mit festen Anbieter-Adressen |
| Datenquellen | `sysinfo`, `discord`, `friends`, `psn_logic`, `bf6`, `rss`, `tmdb`, `tmdb_logic`, `ha`, `spotify`, `amp_logic`, `audio_levels` | System, Discord, Freunde (Discord/Steam/Xbox und optional PlayStation über Sonys inoffizielle Schnittstelle; `psn_logic` liest nur die Antworten, plattformneutral und unter Linux testbar), Battlefield 6, Blogs, Streaming-Neustarts (TMDB; `tmdb_logic` plattformneutral und unter Linux testbar), Home Assistant, Spotify mit Amplifier (`amp_logic` plattformneutral; `audio_levels` liest den Pegel der Systemausgabe lokal) |
| Netz und Schutz | `http`, `netguard`, `webui` | HTTPS-Abrufe, Prüfung auf nicht öffentliche Ziele, lokaler Loopback-Dienst |
| Darstellung | `render`, `page_frame` (gemeinsamer Kartenrahmen `draw_framed`), `gfx`, `models` | Seiten rendern, Kartenrahmen für eingebaute Seiten (Entwicklungsstand 2.10.0), Grafikhilfen (inkl. Clip-Stapel), Datenmodelle; Beispieldaten im Namensraum `render::samples` |
| Ausgabe | `output.h`, `output_config`, `output_runtime.h`, `frame_pump.h`, `serial_display`, `monitor_display`, `network_display`, `touch`, `device_profile` | USB-Display, Vollbild-Monitor, Netzwerk-/Companion-Ausgabe, Touch-Eingabe, Geräteprofil mit Sperrzone (ganze Pixel je Rand, Touch-Umrechnung je Gerät); Ausgabenliste (`output_config`: `display.outputs` und `game_mode.target_displays` prüfen, normalisieren, aus Altfeldern ableiten), Zielwahl, Erreichbarkeit und COM-Port-Wahl ohne Gerätezugriff (`output_runtime.h`), Übergabe des jeweils neuesten Bilds an langsame Ausgänge (`frame_pump.h`, je serielles Display ein Worker) |
| Companion | `companion`, `companion_server` | Kopplung, TLS-WebSocket, Gerätesitzungen (plattformneutral, unter Linux testbar) |
| Plugins | `plugins`, `plugin_zones`, `plugin_isolation`, `plugin_render`, `plugin_settings`, `plugin_transport`, `plugin_catalog`, `plugin_catalog_net`, `plugin_store`, `plugin_sign` | Manifest (v1/v2, `show_if`), Zonen-Geometrie und Dichtestufen (`plugin_zones`, rein), Fehlerisolierung pro Block mit ratenbegrenztem Log (`plugin_isolation.h`), Rendern nach Zonen oder Raster, Einstellungen, Abruf (nur GET auf öffentliche HTTPS-Hosts), Katalog/Index, Store, Signaturprüfung |
| Einstellungsoberfläche | `native_settings`, `ui_kit`, `ui_logic`, `ui_pages`, `ui_page_*`, `layout_edit`, `ui_page_layout` | Fenster, Steuerelemente, Logik, eine Datei je Einstellungsseite; Anordnungs-Overlay mit Sicherungskopie (`layout_edit`) und Seiten-Editor (`ui_page_layout`), eingebettet in **App → Eigene Ansichten** |
| Ressourcen | `resources` | eingebettete Anleitung, Symbole, Versionsdaten |

Nicht Teil der aktuellen App: der historische Python-Stand 1.x im Hauptordner (`*.py`, `build.bat`), `cpp/src/settings_window.cpp` (alte WebView2-Einstellungsseite, nicht in `CMakeLists.txt` eingebunden) und `cpp/third_party/webview2` (Altbestand mit Headern und Bibliotheken, wird nicht gelinkt).

## 6. Laufzeitsicht

```mermaid
sequenceDiagram
  participant Q as Datenquellen
  participant R as Renderer
  participant O as Ausgaben
  loop pro Seite (page_seconds, Standard 15 s)
    Q->>R: aktuelle Modelle
    R->>O: Bild je Ausgabegröße
  end
  O-->>R: Touch/Wischen (Monitor, Companion)
```

- Mehrere Companions laufen seit 2.7 gleichzeitig, synchron oder unabhängig, mit eigener Auflösung und optional eigener Seitenliste.
- Mehrere Ausgabegeräte (nicht veröffentlicht): `display.outputs` (mit `meta.config_version = 2`) ist maßgeblich; fehlt die Liste oder ist sie ungültig, leitet `output_config` sie aus den Altfeldern ab (bei aktivem Companion zusätzlich `net`). `save()` spiegelt den ersten Eintrag nach `display.output`/`port`/`monitor` zurück (Downgrade). Jeder lokale Ausgang hat eigene Ansicht, Verbindung, Übertragung und Touch-Ziele; ein hängendes oder ausgefallenes Gerät blockiert nur sich selbst und wird alle 10 Sekunden neu verbunden, beim Beenden werden alle Übertragungs-Worker gleichzeitig angehalten. `display.sync` (Standard an): weitere lokale Ausgänge folgen der Seite des ersten, mit eigenem Layout je Gerät; aus: eigene Seitenrotation. Der Companion-Dienst startet bei `companion.enabled` oder einem Netzwerk-Eintrag. Änderungen der Geräteliste brauchen einen Neustart.
- Kopplung: QR-Code oder PIN (6-stellig, 2 Minuten gültig, Sperre nach Fehlversuchen), Standardport 8777 (muss sich vom Port 8765 unterscheiden), nur private IPv4-Adressen, mDNS `_fuchslabs-display._tcp`, SHA-256-Fingerabdruck sichert TLS, Schlüssel DPAPI-geschützt in `companion.json` ([Protokoll](COMPANION-PROTOKOLL.md)).
- Update-Hinweis: höchstens einmal am Tag, nie automatische Installation.
- Wechselfeld (Entwicklungsstand 2.10.0): Die Zeitplanung ist rein und bekommt ihre Uhr injiziert (`zones::Cycle`); Übergänge nutzen einen Bildcache je Ansicht. Eine reale serielle Bildrate ist noch nicht gemessen.
- Tap-Ziele (Entwicklungsstand 2.10.0): Die Ziele werden beim Tipp gegen Generation und Freigabe geprüft; Links öffnen nur nach Prüfung von HTTPS und Host, höchstens ein Versuch je Plugin alle zwei Sekunden.

## 7. Verteilung

Eine unsignierte `ScreenBuddy.exe` (Installer, App, Updater, Deinstaller). Standardziel `%LOCALAPPDATA%\FuchsLabs\USB-Display`. Daten: `config.toml`, `companion.json`, `usb-display.log`, `update-check.json`. Die Companion-App 1.2.0 (versionCode 12) ist ein separater Download. Öffentliche EXE-Auslieferungen verlangen Authenticode-Signierung mit Zeitstempel (Vorbereitung 2.9.6). Für den Store ist ein MSIX-Pfad mit eigenem Datenpfad vorbereitet; eine Store-Veröffentlichung hat nicht stattgefunden. Plugins kommen aus dem Store-Repo `PapaFuchs84/ScreenBuddy-Plugins` (signierter Index, Pages).

## 8. Querschnitt

- **Sicherheit:** keine Admin-Rechte, keine Telemetrie; DPAPI (auch für den optionalen PlayStation-NPSSO-Code, der nur an Sony gesendet wird); Dienst nur auf `127.0.0.1` mit Host-, Fetch-Metadata- und `X-FL: 1`-Prüfung; Ziele und Weiterleitungen gegen nicht öffentliche IP-Bereiche geprüft; Ed25519-signierter Store-Index mit festem öffentlichem Schlüssel und Sperrliste; Aktionen wie Schlösser oder Alarmanlagen in Home Assistant bewusst nicht schaltbar.
- **Sprache:** Standard folgt Windows; Texte in `cpp/src/i18n.cpp` und `ui_page_*.cpp`.
- **Design:** FuchsLabs-CI (Fuchs-Orange, Creme, Navy), hell/dunkel/eigene Farben mit Kontrastwarnung.
- **Tests:** Kern-, Parser- (u. a. TMDB, PlayStation), Plugin-, Monitor-, Companion- und Installer-Prüfungen im Build (`cpp/tests/`); Echtgeräteprüfungen und Grenzen im [Testprotokoll](../cpp/TESTPROTOKOLL.md) (neuester veröffentlichter Eintrag: „Release 2.9.5“; Entwicklungsstand 2.10.0 mit Phasenabschnitten im selben Dokument).

## 9. Offene Punkte

- Mehr-Ausgabe-Betrieb (nicht veröffentlicht): belegt durch Konfigurations-, UI-Logik- und Laufzeitprüfungen mit Fake-Ausgängen (`cpp/tests/multi_output_tests.cpp`, `multi_runtime_tests.cpp`); eine Abnahme mit mehreren echten Geräten (USB-Hub-Bandbreite, Touch-Zuordnung, Wiederverbinden) ist nicht dokumentiert.
- Dateiliste, Ports, Pfade, PIN-Regeln, Loopback-Prüfungen, Update-Takt und Plugin-Transport (nur GET, HTTPS, keine Weiterleitungen) wurden stichprobenartig gegen `cpp/src/` und `CMakeLists.txt` geprüft; das Dokument ist nicht Zeile für Zeile verifiziert.
- Online-Plugins und CRL/OCSP-Prüfungen gelten weiter als experimentell.
- Packaging-Umleitung unter Windows kann einen anderen Einstellungsstand sichtbar machen (siehe [Release-Notizen 2.7](RELEASE-NOTES-2.7.md)).
- Juristische Prüfung der Store-Bedingungen steht aus.
- Entwicklungsstand 2.10.0 nicht physisch abgenommen: Zonen-Layout, Wechselfeld, Tap-Ziele, Geräteprofil und Seiten-Editor auf USB-Display, Monitor, Companion und Android-TV; eingebaute Seiten ohne belegte Bitgleichheit mit den Basislinien (siehe [Release-Notizen 2.10.0](RELEASE-NOTES-2.10.0.md)).
- Nicht im Abschnitt Bausteine einzeln erfasst: Änderungen 2.9.4 bis 2.9.6 (BF6-Plattform `pc`, Spotify „zuletzt gespielt“, MSIX-/Store-Vorbereitung). Stichworte stehen im [CHANGELOG](../CHANGELOG.md).
