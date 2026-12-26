# Changelog – ScreenBuddy

**Deutsch** · [English](CHANGELOG.en.md)

Alle nennenswerten Änderungen an der App. Format angelehnt an [Keep a Changelog](https://keepachangelog.com/de/1.1.0/), Versionen nach [SemVer](https://semver.org/lang/de/).

## [2.20.0] - 2026-12-26

- **Neues Design „Rute“ (FuchsLabs-Markenrichtlinie):** neues App-Icon und Logo (drei Displays, Zeichen mit Fuchsschweif), Farben und Schrift Commissioner nach Richtlinie, App-Farbe Petrol-Türkis `#0092AB`. Gilt für Fenster, Web-Oberfläche, Installer, Infobereich und Store-Logos. Standard-Theme ist „FuchsLabs“ (Dunkel).
- **Companion heißt jetzt „ScreenBuddy Companion“** und folgt demselben Design (Kopfzeile in Kachelfarbe, Hell/Dunkel nach System, neue Info-Zeile mit Version und Homepage). Paket-ID unverändert.
- Anleitungstexte: „ScreenBuddy-Symbol“ statt „Fuchs-Symbol“.
- **Theming verschlankt:** sechs Themes (FuchsLabs, Material, Cupertino, Fluent, Vice Sunset, Taktik-HUD), jedes in Hell und Dunkel, plus „An Windows anpassen“. Farben lassen sich je Theme und Modus einzeln anpassen (`display.theme_colors`). Entfernt: Theme-Store, Theme-Editor samt Import/Export und die Abfrage „Neuen Standard setzen?“. Alte Einstellungen (`eigen`, `custom:<id>`, alte Schlüssel) werden beim Start automatisch umgesetzt; Vice und Taktik haben neue helle Varianten. Siehe [Themes](docs/THEMES.md).

## [2.19.1] - 2026-12-16

**Prüfstatus 2.19.1:** Release-Prüfungen (Run-ReleaseChecks.ps1) mit neuem Test für den spät gemeldeten Bildschirm (nur simuliert). Nicht geprüft: echter Neustart mit zweitem Monitor, echte Displays, Companion-Geräte.

- **Behoben:** Ein zweiter Bildschirm blieb nach dem Autostart leer, bis ScreenBuddy neu gestartet wurde. Die App sucht den Bildschirm jetzt bei jedem Verbindungsversuch neu (alle 10 Sekunden) und baut die Ausgabe neu auf, wenn sich Auflösung oder Anordnung ändern.

## [2.19.0] - 2026-12-12

**Prüfstatus 2.19.0:** Release-Prüfungen (Run-ReleaseChecks.ps1) und isolierte Testinstanz mit Spiel-Attrappe. Nicht geprüft: echtes Spiel (FPS), echte Displays, Companion-Geräte.

- **Game-Mode als dauerhafte Seite:** Unter Seiten › Game-Mode gibt es statt des Schalters den Modus Aus, Game-Mode oder Dauerhafte Seite. Die dauerhafte Seite bleibt im Seitenwechsel und zeigt Spiellogo, FPS, Frametime, Spielzeit und Ping live; ohne Spiel steht dort 

**Prüfstatus 2.18.1:** alle 27 Release-Prüfungen (Run-ReleaseChecks.ps1) ohne Fehler, Ergebnisse unverändert zu 2.18.0. Isolierte Testinstanz mit Game-Mode: Spielerkennung, Einstellungsseite und sauberes Beenden geprüft. Nicht geprüft: echte Displays, Companion-Geräte, Fußball-Ticker, Android (Companion unverändert).

- **Weniger Hintergrundlast:** Die Spielerkennung (Game-Mode) braucht pro Durchlauf im Mittel 14 statt 36 ms (440 Prozesse); der Leerlauf mit Game-Mode lag in einer Testinstanz bei 4 statt 8 % eines Prozessorkerns. Grafikspeicher-Abfrage, Protokolldatei und RSS-Aufbereitung belasten das System weniger.
- **Companion:** Pro Bildversand wird das Bild nicht mehr vollständig kopiert (spart bei großen Displays bis zu 16 MB je Bild).
- **Intern:** Sichere Dateizugriffe stehen einmal in safe_fs.h statt vierfach; Verhalten unverändert.

## [2.18.0] - 2026-12-09

- **Mehrere Ausgabegeräte gleichzeitig:** ScreenBuddy betreibt beliebige Kombinationen aus seriellen USB-Displays (auch mehrere), lokalen Monitoren (HDMI/USB, Touch je Monitor, auch mehrere) und einem Netzwerk-Ausgang für Companion-Geräte (mehrere Handys/Fernseher, höchstens 4 Clients). Die Geräte stehen unter **Anzeige → Ausgabegeräte** als Liste mit Editor, COM-/Monitorwahl und Empfehlung für feste COM-Ports.
- **Konfiguration:** `[meta] config_version = 2` und `display.outputs` (je Eintrag `id`, `type`, `port` bzw. `monitor`, `orientation`, `brightness`, `touch`, `reset_on_start`, `keepout`). Alte Konfigurationen werden automatisch migriert; beim Speichern wird der erste Eintrag nach `display.output`, `port` und `monitor` gespiegelt (Downgrade).
- **`display.sync`** (Standard an): weitere lokale Ausgänge folgen der Seite des ersten, mit eigenem Layout je Gerät; aus: eigene Seitenrotation je Ausgang.
- **Game-Mode:** `game_mode.target_displays` (`all`, `primary`, `network` oder Layout-IDs) als Kontrollkästchen-Liste; `target_display` bleibt als Alias.
- **Fehlerisolation:** Ein ausgefallenes Gerät stoppt die anderen nicht; ScreenBuddy verbindet es alle 10 Sekunden neu.
- Der Editor für Eigene Ansichten zeigt je Gerät einen Tab.
- **Grenzen:** höchstens 8 Ausgänge und 1 Netzwerk-Eintrag, kein COM-Port und kein Monitor doppelt (nur ein USB-Display mit `AUTO`); ein COM-Port gehört einem Prozess; serielle Displays an einem Hub teilen sich die USB-Bandbreite (langsamere Animationen); die Touch-Zuordnung legt Windows fest; Änderungen der Geräteliste brauchen einen Neustart.

## 2.17.3 – 2026-12-07

- **Battlefield-6-Rangliste stabiler:** Die letzten gültigen Werte werden gespeichert und überstehen einen Neustart. Liefert gametools.network nichts, zeigt die Zeile sie gedämpft mit „Stand …“.
- Ein unbekanntes Konto wird nicht mehr fälschlich als „Quelle gestört“ gemeldet; deutlich weniger Anfragen je Durchlauf; der Grund steht im Protokoll.
- Eine falsche oder veraltete Spieler-ID wird über den Namen korrigiert und in den Einstellungen ersetzt.
- Abruf zusätzlich mit EA-Konto-ID: findet Konten, die per Spieler-ID allein fehlen. Eintrag auch als `Name#ID#KontoID` möglich.

## [2.17.2] - 2026-12-07

- **FuchsDeck**: Die Deck-Seite folgt dem Farbdesign wie die anderen Seiten (Kopfleiste, Hintergrund, Schrift, Tastenform und -farben).
- **FuchsDeck**: Der Editor steht jetzt unter **Seiten → Deck-Tasten** (vorher App).

## [2.17.1] - 2026-12-07

- **FuchsDeck**: Tasten als 3D-Buttons (Sockel, Lichtkante, Schatten; gedrückt sinkt die Taste ein), runde Symbolenden.
- **Navigation**: jeder Eintrag der Seitenleiste hat einen Statuspunkt, auch KI-Status, Game-Mode, Plugins, Eigene Ansichten, Deck-Tasten, Plugin-Store, Updates & Autostart und die Ansicht-Seiten. Die Legende heißt jetzt „aktiv / inaktiv“ und wird nicht mehr abgeschnitten.

## [2.17.0] - 2026-12-07

- Neu: **FuchsDeck** – eigene Tastenseiten (3×2, 4×3, 5×3) für Touch-Bildschirm und Companion-App mit Editor unter **App → Deck-Tasten**: Programme, Webseiten, Tastenkombis, Text, Medien/Lautstärke, Home Assistant, Makros, Ordner, eigene PNG/GIF. Companion-Geräte dürfen erst nach Freigabe auslösen.

## [2.16.1] - 2026-12-06

- Neu: Fußball-Seite unterstützt die **Premier League** (OpenLigaDB-Liga `pl`, ohne Schlüssel): Vereine wählen, Spiele, Live-Stand, Tabelle. Sender: 

**Prüfstatus 2.16.0:** 26 C++-Testprogramme ohne Fehler (fl-tests 3594, fl-builtin-snapshot-tests 4221 Bilder, fl-layout-ui-tests 1929, fl-football-tests 49), Installer-Konfigurationstest 2/2. Live am USB-Display und auf einem Redmi 8 (Companion) geprüft. Nicht geprüft: Android-TV, Tablet, Fußball-Ticker während eines laufenden Spiels.

- Neu: Theme **Taktik-HUD** (Stahlblau und Orange) mit Bildszene in Kopfleiste, Seitenhintergrund und Game-Mode-Start; wählbar in der App und der Web-Einstellungsseite, auf dem Companion ohne App-Update.
- Neu: Seite **Fußball** mit Lieblingsvereinen: nächstes Spiel mit Live-Stand und Torschützen, weitere Spiele, Tabelle, voraussichtlicher Sender. Daten von OpenLigaDB (ODbL 1.0), ohne Anmeldung.

## [2.15.2] - 2026-11-26

**Prüfstatus 2.15.2:** C++-Suiten ohne Fehler: fl-tests 3581 (KI-Status 303), fl-layout-ui-tests 1877, fl-custom-view-tests 2144, fl-plugin-snapshot-tests 2101, fl-builtin-snapshot-tests 4221 Bilder, fl-hardware-hud-tests 184. Nicht geprüft: KI-Status live am Display/Companion.

- Korrektur: Die KI-Status-Seite (Standardansicht) zeigt jetzt dieselbe obere Leiste wie alle anderen Seiten (Fuchs-Icon, Titel, Sitzungskosten, Uhr). Bisher fehlte sie dort; nur die angeordnete Ansicht hatte sie.

## [2.15.1] - 2026-11-26

**Prüfstatus 2.15.1:** C++-Suiten ohne Fehler: fl-tests 3581, fl-layout-ui-tests 1877, fl-custom-view-tests 2144, fl-plugin-snapshot-tests 2101, fl-builtin-snapshot-tests 4221 Bilder, fl-hardware-hud-tests 184. Live-Test mit isolierter Testinstanz: Hardware-HUD und System-Seite. Nicht geprüft: eigene Ansichten live, Vice Sunset, Display/Companion-Hardware.

- **Einheitliche obere Leiste** auf allen Seiten: Plugin-Seiten, eigene Ansichten (inkl. Game-Mode-Ansicht) und das Hardware-HUD zeigen jetzt dieselbe Kopfleiste wie die eingebauten Seiten (34 px, Fuchs-Icon, Titel, Uhr, Trennlinie je Theme). Bisher hatten Plugin-Seiten eine abweichende Leiste (32 px, kleinere Schrift, ohne Icon und Uhr, in Cupertino/Fluent blau), eigene Ansichten und Game-Mode keine. Beim Hardware-HUD steht der Seitenname jetzt in der Leiste, die Seitenpunkte darunter.
- **Vice Sunset:** Die Sonne in der Kopfleiste wird nur noch oberhalb der Horizontlinie gezeichnet (Halbscheibe, Streifen an der Scheibe beschnitten); der Teil unter dem Horizont entfällt.

## [2.15.0] - 2026-11-22

- Neues Theme **Vice Sunset**: Pastell-Dämmerung mit Palmen und Sonne auf Display und Game-Mode-Intro; auswählbar in **Farben & Design**. Native Einstellungen und Web-Oberfläche übernehmen das neue Farbschema; Bangers-Schrift ist eingebettet und lizenziert. Companion bleibt unverändert und zeigt das vom PC gerenderte Theme.

## [2.14.0] - 2026-11-21

**Prüfstatus 2.14.0:** C++-Suiten ohne Fehler: fl-tests 3577, fl-layout-ui-tests 1877, fl-companion-tests 542. Nicht geprüft: Live-Test am echten Display/Companion, übrige Suiten. Companion unverändert (1.2.0).

### Hinzugefügt

- Freunde: pro Freund ein **eigener Anzeigename** (Einstellungen → Freunde → Anzeigenamen; Konfiguration `friends.aliases`, Zeilen `Anzeigename|plattform:ID`). Der Name ersetzt den Plattformnamen auf Display und Companion, auch bei verknüpften Personen und auf der Discord-Seite; entfernen stellt den Plattformnamen wieder her.

## [2.13.0] - 2026-11-18

Passend dazu erscheint Companion 1.2.0 (Übergänge auf dem Gerät, Hardware-Bitmaps auf Fernsehern; ältere Companion-Versionen funktionieren weiter). Messungen: [Animations-Runden](docs/ANIMATION-RUNDEN.md#2130--companion-120).

**Prüfstatus 2.13.0:** C++-Testsuiten ohne Fehler: fl-companion-tests 542, fl-tests 3556, hardware-hud 184, device-profile 88, monitor 11, plugin-schedule 845. Companion 1.2.0: Protokolltests grün (97+), `assembleDebug`. Nicht in diesem Lauf: die übrigen C++-Suiten, Layout-UI-Suite, Python-Integrationsschritte.

Gemessen mit isolierter Testinstanz und Test-App, Zielrate 60: Redmi 8 Frametime p99 23–24 → 18–21 ms; unter simulierten WLAN-Schwankungen Stottern bis 21 % → 2–5 %; Übertragung 1 statt 13–18 Bilder je Übergang. BeyondTV: p99 ~60 → 25–35 ms, Frames über 33 ms je 30 s fast alle → 0–6. Live-Inhalte auf dem TV bleiben bei ~15 Bildern/s (1080p-Dekodieren). Nicht geprüft: Pixel, Pad, Langzeitbetrieb.

### Hinzugefügt

- Companion: Seitenübergänge werden auf dem Gerät animiert (Fähigkeit `xfade1`, Nachricht `transition`, Protokoll siehe `docs/COMPANION-PROTOKOLL.md`): der PC sendet nur das Zielbild, das Gerät zeichnet HUD-Scan, Slide oder Fade bildschirmsynchron. Ältere Companion-Apps behalten die bisherigen serverseitigen Zwischenbilder.
- Store-Version: Beim ersten Start werden Einstellungen, Kopplungen, Spotify-Anmeldung, Ansichten, Themes und Plugins der EXE-Installation automatisch übernommen (nichts wird überschrieben).
- Diagnose: `SB_FRAME_TRACE=<Datei>` schreibt pro gesendetem Frame Zeiten (Auswertung: `cpp/tools/frame_trace_stats.py`).

### Geändert

- Companion auf Fernsehern und großen Anzeigen (ab ca. 1,5 MP): Bilder werden im Hintergrund als Hardware-Bitmap vorbereitet, lange Zeichenpausen (über 33 ms) entfallen weitgehend.
- Standard der Animationsrate für neue Installationen: 60 statt 30 Bilder/s (gespeicherte Werte bleiben unverändert).
- Frame-Raster ohne Drift bei Datenmeldungen während Animationen.
- Aufgeräumt: toter Code entfernt, weniger Bildkopien in Grafik, Freundesliste und Systemwerten.

## [2.12.1] - 2026-11-15

Passend dazu erscheint Companion 1.1.2 (flüssigere Anzeige, Protokoll unverändert; ältere Companion-Versionen funktionieren weiter). Messprotokoll aller 50 Optimierungsrunden: [Animations-Runden](docs/ANIMATION-RUNDEN.md).

**Prüfstatus 2.12.1:** 25 C++-Testsuiten ohne Fehler (u. a. 3556 Kernregression, 4221 eingebaute Snapshots mit Trefferkarten, 2101 Plugin-Snapshots, 448 Companion, 183 Hardware-HUD, 2144 eigene Ansichten, 845 Plugin-Zeitplanung, 290 Game); Companion: 72 Protokolltests, Lint und Build. Codex hat jede behaltene Runde und abschließend den ganzen Branch geprüft; alle Befunde sind umgesetzt. Nicht in diesem Lauf: Layout-UI-Suite (nur auf dem privaten Testdesktop) und die isolierten Python-Integrationsschritte.

Gemessen am echten Redmi 8 (Android 14) als Companion über USB-Tunnel mit isolierter Testinstanz und Test-App, Zielrate 60, je 15 s: angezeigte Bilder/s Hardware-HUD 18,0 → 59,3, KI-Status 22,9 → 59,2, eigene Ansicht 14,7 → 58,1; 0–2 Ruckel-Bilder. Der PC liefert 59–60 Bilder/s bei 3–6 ms Bildzeit und gut 2 ms JPEG. Nicht geprüft: Pad, Pixel, TV, WLAN, echtes Spielen, Langzeitbetrieb.

### Hinzugefügt

- **Seitenübergänge** für Monitor und Companion: **Einstellungen → Anzeige → Animationen → Seitenübergang** (`display.page_transition`: `auto` | `fade` | `slide` | `none`). Standard ist ein HUD-Scan in den Farben des Hardware-HUD (Scanstrahl, Raster, Lineal-Ticks, Eckklammern, Schaltkreis-Impulse). Das serielle USB-Display wechselt weiter ohne Übergang.
- Game-Mode: Spiel-Intro im HUD-Stil (Raster, zusammenlaufende Eckklammern, Scanstrahl, Ladebalken); Cockpit-Kacheln mit HUD-Eckklammern (gilt auch für dieselben Systemkacheln in eigenen Ansichten); ohne Intro und beim Verlassen des Spiels gleitet die Ansicht mit dem Seitenübergang.

### Geändert

- Flüssigkeit (Auszug): fester Animationstakt (vorher etwa 57 statt 60 Bilder/s), Kacheln eigener Ansichten zeichnen nur ihren Ausschnitt, Companion-Verbindungen werden bei neuem Bild sofort geweckt, Text, Übersetzungen, Cover, Avatare und Logos werden nicht mehr in jedem Bild neu aufbereitet, JPEG/PNG ohne zusätzliche Vollkopie, Überblenden mit SSE2.
- Game-Mode: Die Ziel-Display-Liste unterscheidet gleichnamige Geräte (Endung der Geräte-ID) und zeigt „verbunden“/„offline“. Ein erkanntes Spiel ohne verbundenes Ziel-Display steht als Warnung im Log.

### Behoben

- Game-Mode zeigte nach dem Neukoppeln eines Telefons nichts an, weil das Ziel noch auf die alte Kopplung zeigte und die Liste beide Einträge gleich benannte (Erkennung selbst war nicht betroffen).
- Game-Mode-Ziel „Netzwerk“ wählte im unabhängigen Companion-Betrieb kein Gerät.
## [2.12.0] - 2026-11-14

Passend dazu erscheint Companion 1.1.1 (Fehlerkorrekturen, Protokoll unverändert; 1.1.0 funktioniert weiter). Funktionsseite: [Hardware-HUD](HARDWARE-HUD-TEST.md).

**Prüfstatus 2.12.0 (integrierter Build):** 25 C++-Testsuiten ohne Fehler, darunter 3556 Kernregression, 1877 Layout-UI, 4221 eingebaute Snapshots mit Trefferkarten, 2101 Plugin-Snapshots, 448 Companion (einschließlich USB-Ausgabethread), 152 Hardware-HUD, 2144 eigene Ansichten, 845 Plugin-Zeitplanung und 290 Game-Prüfungen. Isolierte Integration: Installer-Erhalt (2), App-Companion-Integration (40) und Standalone-Distribution bestanden. Zusätzlich zehn Codex-Reviewrunden (Windows-App, Companion-App, Doku); alle Befunde mit Release-Relevanz sind behoben.

Physisch geprüft: echtes Redmi 8 (Android 14) als Companion über USB-Tunnel mit den Zielraten 5/30/60 (aktive KI etwa 4,9/21,3/26,2 UI-Neuzeichnungen/s; normale Systemseite etwa 0,6/s), Hoch-/Querformat, Wischen und automatischer Wechsel ohne Überlappungen; echtes serielles USB-Display Rev. A an COM7 mit Routing-/Übertragungsprüfungen (keine optische Bildratenmessung am Panel). Nicht geprüft: echtes Spotify-Konto und Wiedergabesteuerung, echtes Spielen, WLAN/LAN, Hintergrundbetrieb, Neustart sowie Langzeit-, Akku- und Temperaturverhalten.

Gemeinsame Abnahme USB-Display + Companion:
Bestanden am 14.11.2026 mit derselben App (2.12.0-Build), echtem USB-Display Rev. A an COM7 und echtem Redmi 8 als Companion über USB-Tunnel, je 10 Sekunden: Companion mit aktiver KI bei Ziel 30/60 allein 21,4/22,9 UI-Neuzeichnungen/s, zusammen mit normaler USB-Systemseite 19,9/25,5 und zusammen mit Hardware-HUD auf dem USB-Display 20,6/26,2. Das USB-Display bremst den Companion also nicht mehr aus. Das HUD selbst erreicht auf dem seriellen Panel wegen der Bandbreite nur etwa 0,6 Bilder/s (fast vollständige Bilder, etwa 1,7 s je Übertragung); die normale Systemseite etwa 1,9 Aktualisierungen/s. Kurze Vordergrundmessung, keine optische Panelmessung.

### Hinzugefügt

- **Hardware-HUD:** Optionale Ansicht für die Systemseite (Einstellung unter **System**) mit Vektorgrafik, automatisch wechselnden Seiten Übersicht/GPU/CPU sowie Lüfter-, Ring- und Pulsanimationen. Eigene Layouts für breite, normale und hochkant betriebene Displays; Textbreiten werden gemessen und umbrochen, damit Beschriftungen nicht überlappen. Farben standardmäßig aus dem aktiven Design, wahlweise klassisches Neon oder eigene Haupt-, Zweit- und Hintergrundfarbe; zu schwache Kontraste werden automatisch angepasst.
- **CPU-Leistung in Watt:** CPU-Package-Leistung aus geeigneten HWiNFO-Leistungssensoren (Typ Power, Einheit W). Fehlende oder ungültige Werte bleiben unbekannt („--“); es wird nichts geschätzt.
- **Globale Animationsrate:** **Einstellungen → Anzeige → Animationen** (`display.animation_fps`), 5–60, Standard 30. Gilt für sichtbare Animationen: Hardware-HUD, aktive KI-Pulse und Zeilenübergänge, laufende Spotify-Seite samt Pegel-/Fortschrittskacheln, animierte eigene Ansichten, Game-Intro und Plugin-Überblendungen.

### Geändert

- Statische Ansichten behalten ihre eigene langsame Aktualisierung; Sensoren werden durch die Animationsrate nicht häufiger abgefragt. Der frühere lokale Schlüssel `system.hardware_hud_fps` wird migriert; ein ausdrücklich gesetzter globaler Wert hat Vorrang.
- Companion: Am PC getaktete Animationen erhalten keine zweite Transportverzögerung; normale statische Companion-Seiten bleiben auf 5 Bilder/s begrenzt. Statische Companion-Kacheln werden nicht mehr neu gezeichnet, nur weil die Hauptanzeige schnell animiert.
- USB-Display (seriell, Rev. A, 480 × 320): Übertragungen laufen in einem eigenen Ausgabethread mit Übergabe des jeweils neuesten Bildes. Eine langsame USB-Übertragung (je nach Bildinhalt; beim HUD etwa 1,7 s je Übertragung) blockiert das Companion-Rendering nicht mehr; serielle Animationen richten sich nach der gemessenen Übertragungszeit statt nach einer festen Ein-Sekunden-Pause.

### Behoben

Die folgenden Store-Korrekturen waren bereits im Microsoft-Store-Paket 2.11.0.0 enthalten und erscheinen erstmals als reguläre Version 2.12.0.

- Windows-Prüfungen: Temporärer privater Testdesktop hält echte HWND-Tastaturtests unabhängig von anderen Anwendungen; die Geräteeditor-Prüfung wartet nach Vorschauaufgaben auf einen aktualisierten Leerlaufzustand vor „Übernehmen“. Referenzbilder und fachliche Prüfungen bleiben erhalten.
- Microsoft Store: reservierter Titel „ScreenBuddy by FuchsLabs“, exakte offizielle Paketidentität und konfigurierbarer XML-maskierter DisplayName; App-Datenschutz und Support zweisprachig vorbereitet/veröffentlicht, ohne öffentliche unsignierte EXE-Auslieferung.
- Companion: Die Seitennavigation liefert bereits beim Start ein Objekt mit leerer Seitenliste statt `null`; API-Abfragen zwischen Serverstart und erstem Companion-Bild bleiben dadurch gültig.
- Game-Mode-Prüfung verwendet die ScreenBuddy.exe neben der Test-EXE statt eines fest verdrahteten Buildordners; alternative Buildverzeichnisse werden korrekt geprüft.
- Store-Ausgabe: Hersteller-Autostart wird außerhalb der App über die Windows-Aufgabenplanung verwaltet; ScreenBuddy startet dafür keine erhöhten Aufgabenplanungsbefehle.
- Store-Ausgabe: FPS-Einrichtung startet keinen erhöhten Hilfsprozess; stattdessen erklärt „FPS-Berechtigung prüfen“ die Freigabe durch einen Administrator. Vorhandene ETW-Berechtigungen und HWiNFO-Messwerte bleiben nutzbar.
- Store-Vorbereitung auf Basis von 2.11.0: Prüfsummen beziehen sich ausschließlich auf das neu gebaute MSIX; Screenshots mit Herkunftsmanifest und Store-Logos werden mitkopiert. Aktuelle Kontosperre und verbleibende Einreichungsschritte dokumentiert.

## [Companion 1.1.1] - 2026-11-14

- Android-App 1.1.1 (versionCode 10): Fehlerkorrekturen für 1.1.0. Protokoll und App-ID bleiben unverändert; kompatibel mit ScreenBuddy 2.12.0 und älter.
- Bildübergabe begrenzt: Empfangene und dekodierte Bilder warten nicht mehr einzeln in der Warteschlange des Hauptthreads. Je Stufe gibt es höchstens ein wartendes Bild und eine geplante Übergabe; überholte Bilder werden verworfen, wartende beim Stoppen gelöscht. Das verhindert wachsenden Speicherbedarf und Verzögerung bei hoher Bildrate und ausgelasteter Oberfläche.
- Automatik: Eine fehlende mDNS-Ankündigung oder ein Fehler der mDNS-Suche startet nicht mehr sofort die 20-Sekunden-Karenz. Die App prüft stattdessen umgehend per TCP und beginnt die Karenz erst nach zwei fehlgeschlagenen Prüfungen in Folge; ein erreichbarer PC behält seine Anzeige.
- Automatik: Der Bildschirm wird nur noch gesperrt, wenn die Automatik die Anzeige selbst geöffnet hat und diese beim Schließen noch im Vordergrund ist, nicht mehr nach einer bloßen Benachrichtigung.
- Automatik: Eine fehlgeschlagene oder vom System beendete mDNS-Suche wird mit wachsendem Abstand (5 Sekunden bis höchstens 5 Minuten) neu gestartet.
- Kopplung: Eine neue Kopplung (Host, PIN, Fingerabdruck) wird auch übernommen, wenn die Anzeige bereits geöffnet ist; die bisherige Verbindung und ein offener Fingerabdruck-Dialog werden vorher beendet.
- Geprüft: 56 JVM-Tests des Protokollmoduls und Kotlin-Debug-Kompilierung. Nicht geprüft: Geräte (Redmi, Pixel, Android-TV); keine APK signiert oder installiert. Einzelheiten: [Companion-Anleitung](docs/COMPANION.md#automatik-companion-110).

## [Companion 1.1.0] - 2026-11-09

- Android-App 1.1.0 (versionCode 9): dunkles Standard-Design mit Orange-Akzenten; Protokoll und App-ID bleiben erhalten. Eigenes Release `companion-v1.1.0` (nur APK), unabhängig von der ScreenBuddy-Version.
- Optionale Automatik (standardmäßig aus): sucht den gekoppelten PC per mDNS und öffnet die Anzeige, soweit Android und die erteilten Freigaben es zulassen. Nach erkannter Abwesenheit wird die Anzeige mit 20 Sekunden Karenz geschlossen; auf Handys kann sie mit Geräteadmin-Freigabe zusätzlich den Bildschirm sperren. Android-TV schließt nur die Anzeige.
- mDNS-Suche hält einen WLAN-Multicast-Lock nur während der Suche und gibt ihn bei Ende/Fehler frei. Das soll Hintergrundempfang auf Geräten mit Multicast-Filterung ermöglichen. Die kontinuierliche Automatik-Suche kann den Akkuverbrauch erhöhen.
- Fallback für gesperrte Geräte: Weil z. B. das Redmi 8 bei ausgeschaltetem Bildschirm kein mDNS empfängt, prüft die Automatik zusätzlich per Alarm (etwa jede bis zweite Minute), ob der gekoppelte PC auf seinem Companion-Port per TCP erreichbar ist (ohne TLS/PIN/Daten). Android kann diese Alarme im Ruhezustand verzögern.
- Einrichtung, Berechtigungen, Hintergrundbeschränkungen und Prüfgrenzen stehen in der [Companion-Anleitung](docs/COMPANION.md#automatik-companion-110). Geprüft: Redmi 8 (bei gesperrtem Bildschirm Auto-Aus nach ca. 2,5 Minuten, Auto-Auf nach ca. 74 Sekunden, jeweils ein Durchlauf). Nicht geprüft: Pixel; Android-TV ohne echten PC-Start/-Ende.

## [2.11.0] - 2026-11-08

Companion-App bleibt 1.0.3.

### Geändert
- Game-Mode-Kacheln im „Cockpit“-Design: kleine graue Beschriftung, oranger Akzentstreifen, Einheit klein in Orange, große FPS-Hero-Kachel mit Verlauf, Ringe für GPU/CPU, Warnfarben ab 80 % (gelb) und 90 % (rot). Die Vorlage „+ Game-Mode“ legt das neue Layout an; bestehende Ansichten bleiben unverändert. Festes Raster mit einheitlichen Rändern, zentrierten Werten, Einheit auf der Grundlinie, große Zahlen auch bei GPU/CPU (Zahl links, Ring rechts), Frametime-Kurve als durchgehende Linie.
- Game-Mode-Kacheln: Schriftgrößen skalieren jetzt mit dem Display-Seitenverhältnis (auf breiten Displays waren die Zahlen zu klein).

### Hinzugefügt
- Game-Mode-Einstellungen: Karte „FPS-Messung“ mit Status und Button „FPS-Messung aktivieren“. Einmalige UAC-Abfrage, die eigene EXE trägt den Benutzer in die Gruppe „Leistungsprotokollbenutzer“ ein; danach einmal ab-/anmelden. Fallback: `cpp/tools/Grant-PerfLogUsers.bat`.
- Verwaiste ETW-Messsitzungen abgestürzter ScreenBuddy-Prozesse werden beim Start beendet.
- FPS bei Anti-Cheat-Spielen (BF6 live geprüft): Die ETW-Messsitzung wird bei aktivem Game-Mode schon beim Start angelegt (der Anti-Cheat verweigert neue Sitzungen, sobald das Spiel läuft). ScreenBuddy daher vor dem Spiel starten. Fallback: HWiNFO-Sensorgruppe „PresentMon“ (nur lesend).

## [2.10.1] - 2026-11-08

Companion-App bleibt 1.0.3.

### Behoben

- Einstellungen: Infoboxen wachsen mit wechselndem Text mit (KI-Status abgeschnitten). Die Seitenhöhe wird nach jedem Status-Tick neu berechnet.

### Dokumentation

- Anleitung (ANLEITUNG.html/GUIDE.html) auf 2.10.0 aktualisiert, mit Suche; neue Aufnahmen im neuen Standard-Design und Game-Mode-GIF unter docs/screenshots/2.10/.
- README- und Wiki-Bilder auf die 2.10.0-Aufnahmen umgestellt.

## [2.10.0] - 2026-11-07

Companion-App bleibt 1.0.3. Release-Notizen: [docs/RELEASE-NOTES-2.10.0.md](docs/RELEASE-NOTES-2.10.0.md).

### Hinzugefügt

- **Plugin-Zonen und Editor:** Manifest v2 (`schema_version: 2`) beschreibt ein flaches Raster mit Zonen und Blöcken mit stabilen Block-IDs (6 × 6 Raster, 8 Zonen, höchstens 4 Blöcke je Zone, bis zu 12 Widgets mit Layout). Dazu Dichtestufen (kompakt, normal, ausführlich; passt ein Block nicht, wird er ausgeblendet), bedingte Anzeige (`show_if`), Fehlerisolierung je Block, Wechselfeld (`rotate` mit 3–600 s oder `first_available`) und Tap-Ziele, die HTTPS-Links am PC öffnen (Freigabe je Plugin standardmäßig aus). Neuer Editor mit Kachelpalette (Suche, Filter, Mini-Vorschauen), Fläche im Seitenverhältnis des Displays, Ebenen- und Seitenliste, Drag & Drop, Rückgängig/Wiederholen und Tastaturbedienung. Plugin-Karten übernehmen Radius und Abstände aus dem Theme. Eingebaute Seiten (System, Freunde, Discord, Battlefield 6, Blogs, Streaming, Spotify) zeichnen über denselben Rahmen und sind im Editor bearbeitbar; Home Assistant bleibt nativ.
- **Eigene Ansichten:** Eigener Editor unter **App → Eigene Ansichten** mit streng begrenztem JSON-Modell, Sicherung und atomarem Speichern. Einzelkacheln für System, Listen, Spotify und native Home-Assistant-Entitäten; Verwaltung, Palette, Raster, Eigenschaften, Rückgängig/Wiederholen, Geräte-Vererbung und `custom:`-Seitenzyklus. Nur aktive Displays erscheinen als Tabs, gespeicherte Offline-Layouts bleiben erhalten. Touch-Ziel je Kachel (Standard oder individuell: Seite wechseln, Link nur mit Freigabe, nächster Eintrag für Plugin-Wechselfelder). Der Eintrag „Seite anordnen“ entfällt; Standard- und Plugin-Seiten werden über die Seitenliste von Eigene Ansichten bearbeitet. [Bedienung und Prüfstand](docs/PHASE8-EIGENE-ANSICHTEN.md).
- **Game-Mode:** Lesende Spielerkennung (Steam, Epic, Xbox, GOG Galaxy, Ubisoft Connect, EA App/Origin, Battle.net, Rockstar; Vollbildprüfung, Anti-Cheat-geschützte Spiele über PID/EXE-Namen, zusätzliche Spiele und Ausschlüsse). Beim Spielstart ein 2,5-Sekunden-Intro mit Logo (reduzierte Variante bei „Animationen reduzieren“), danach eine eigene Game-Ansicht auf dem gewählten Display mit 16 neuen System-Einzelkacheln (u. a. FPS, Frametime, 1%-Low, GPU, VRAM, Ping) und 60-Sekunden-Sparklines. Die normale Rotation pausiert und läuft nach Spielende weiter; die Game-Ansicht ist bei aktivem Game-Mode aus Rotation, Companion-Navigation und Tap-Zielen reserviert. Fehlende Messquellen zeigen `n/a`. [Plan und Prüfstand](docs/PLAN-GAME-MODE.md).
- **KI-Status:** Claude-Code- und Codex-Karten, Status- und Sitzungsanimationen, lokale Hook-Ereignisse (Loopback, Port 18765 mit Fallback konfigurierbar) mit Vorschau, einmaliger Sicherung und selektiver Entfernung, lokale `ai.*`-Kacheldaten sowie Kacheln in Eigene Ansichten. Limits über die bestehende Konto-Einwilligung aus den Windows-Login-Dateien (inoffizielle HTTPS-Schnittstellen, Abfrage im 3-/15-Minuten-Takt, kein Token-Refresh). Ein abgelaufenes Token wird alle 60 Sekunden neu geprüft. Werte ohne Messwert bleiben `n/a`. [Prüfstand und offene Arbeiten](cpp/ai-status-report.md).
- **Standard-Theme `material-orange`:** Dunkles Material mit Orange-Akzent (Text/Fläche und Akzent/Fläche mindestens 4,5:1, Leiste mindestens 3:1). Neuinstallationen starten damit; bestehende Installationen fragen einmalig per Dialog „Neuen Standard setzen?“ (Voreinstellung Nein). Cupertino, Fluent, Hell, Dunkel, Windows und eigene Themes bleiben wählbar.
- **Sperrzone pro Gerät:** Ränder in ganzen Pixeln für USB-Display und Monitor (unter **Anzeige**) sowie gemeinsame Vorgabe und eigene Sperrzone je gekoppeltem Companion-Gerät im unabhängigen Betrieb. Android-TV läuft immer im Querformat.

### Geändert

- **Spotify:** Läuft nichts, zeigt die Seite den **zuletzt gespielten Titel** samt Cover („Zuletzt gespielt“, gedimmt, ohne Tasten) statt „Es läuft gerade nichts“. Dafür braucht die Anmeldung den zusätzlichen Spotify-Zugriff „zuletzt gespielt“: einmal unter Einstellungen › Spotify neu anmelden. Ohne diesen Zugriff bleibt es bei der bisherigen Meldung. Ein Tipp auf das Cover öffnet die Spotify-App am PC, auch bei einem Tipp von einem Companion-Gerät; auf dem Handy wird Spotify nicht gestartet.
- **Kontrast:** Warnfarbe im hellen Theme, Windows-Kontrastdesign und Kopfzeile des Cupertino-Dunkelprofils angehoben; der Fokusring im hellen FuchsLabs-Theme ist auf Glut abgedunkelt. Textkontraste ≥ 4,5:1 werden in einer Themenmatrix geprüft.

### Behoben

- **BF6-Rangliste, ID-Suche:** Spieler lassen sich per ID eintragen (`Name#ID`, `Name@psn#ID`; alte Einträge bleiben gültig). Abfrage per `playerid`, der Name dient nur der Anzeige. Nach erfolgreicher Namenssuche merkt sich die App die ID; bei Fehlschlag Rückfall über Spielersuche und Kleinschreibung. „Prüfen“ zeigt die gefundene ID (Web-Oberfläche mit „ID übernehmen“). Der Link eines Spielers mit ID führt auf `tracker.gg/bf6/profile/<ID>/overview`.
- **BF6-Rangliste, Quelle gestört:** Antwortet die Quelle (gametools) mit HTTP 5xx, zeigt die App „Quelle gestört“ statt „nicht gefunden“; zuletzt gute Werte und gemerkte IDs bleiben erhalten. Netzwerkfehler und 404 verhalten sich wie bisher.
- **BF6-Plattform:** gametools lehnt `platform=ea` ab und liefert Spieler nur noch mit `pc`. PC-Konten werden mit `pc` abgefragt, bei Bedarf mit Rückfall auf `ea` und den kleingeschriebenen Namen; PSN und Xbox probieren mehrere Plattformwerte.

### Sicherheit

- **Tap-URLs:** nur HTTPS, strenge Zeichen und Prozentsequenzen, Hosts kleingeschrieben, keine Punktsegmente. Die Adresse wird beim Tipp erneut geprüft, bevor der Browser startet.
- **Link-Freigabe:** standardmäßig aus; wird bei jeder Plugin-Änderung widerrufen, außer bei einer reinen Änderung der Linkliste. Je Plugin höchstens ein Linkversuch alle zwei Sekunden. Verweigerte Tipps wechseln die Seite nicht.
- **`show_if`:** Geheime Einstellungen sind in Bedingungen verboten; eine ungültige Bedingung lehnt das ganze Manifest ab.
- **Protokoll:** Warnungen nennen nur Plugin-ID, Block-ID und Stufe, nie Daten, Einstellungswerte oder Ausnahmetexte.

### Kompatibilität

- Manifest v1, Protokoll v1 und die bestehenden Snapshot-Hashes bleiben unverändert. Ohne `layout` zeichnen v1 und v2 wie bisher im automatischen Raster.
- Schema 2 braucht im Store `min_app_version` 2.10.0 oder neuer; ältere Apps lehnen es ab.
- Sperrzone: ganze Pixel 0–1000; je Rand höchstens ein Drittel der kleineren Bildkante. Bleiben weniger als 160 × 120 nutzbare Pixel, wird die Sperrzone ignoriert.
- Android-TV läuft immer im Querformat. Eine gespeicherte Hochformat-Auswahl bleibt erhalten, wird aber ignoriert.
- Home Assistant bleibt nativ und gehört nicht zum Zonen-System.
- Die Companion-App bleibt 1.0.3. Version 1.0.4 (versionCode 8) ist ein Entwicklungsstand ohne Signierung und Auslieferung.

### Prüfstand

- Automatische Prüfungen grün (Details und Zahlen: `cpp/TESTPROTOKOLL.md`, [Game-Mode](docs/PLAN-GAME-MODE.md), [KI-Status](cpp/ai-status-report.md)).
- Hardware- und Geräteabnahme nur teilweise live (Redmi 8, Android-TV, Pixel 10 Pro): Game-Mode-Intro am Redmi 8, BF6-Erkennung am PC, Rangliste am Android-TV, KI-Status. Nicht abgenommen: weitere echte Spiele und Launcher, USB-Display auch im Hochformat-Gehäuse, Monitor, gemessene serielle Bildrate für das Wechselfeld.
- Eingebaute Seiten: Die Basislinie ist rechnergebunden (Roboto als Benutzerschrift nötig); auf dem Referenzrechner 0 Abweichungen.

### 2.9.6 – in Vorbereitung

Öffentliche Windows-EXE-Auslieferungen verlangen jetzt vertrauenswürdige Authenticode-Signierung mit Zeitstempel; ohne Zertifikat wird der Export gesperrt.

Microsoft-Store-Vorbereitung: MSIX-Paketierung, getrennte Benutzerdaten, Store-Updates und paketfester Autostart. Companion 1.0.4 (Code 8): Android API 36 und Insets für die Einrichtung. Keine Store-Veröffentlichung erfolgt.

## [2.9.5] – 2026-11-01

### Geändert

- **Einstellungs-Navigation:** „Allgemein“ heißt jetzt **Ansicht**, „Datenquellen“ heißt **Seiten**. Die Gruppe „Verbindung“ entfällt: Companion, Plugins und Plugin-Store stehen unter **App** (neben Updates & Autostart); **Farben & Design** gehört zu **Ansicht**.
- **Store-Themes** werden direkt unter **Farben & Design** (Karte „Themes aus dem Store“) gesucht und installiert; das installierte Theme ist danach ausgewählt. Aus dem Plugin-Store ist die Theme-Karte entfernt. Signierter Index, Signaturprüfung und der Schalter „Plugin-Store verwenden“ gelten unverändert.

- Nach dem asynchronen Laden der Store-Themes wird das Layout neu berechnet; Theme-Zeilen überdecken keine Installationsknöpfe mehr. Bebilderte Hilfe DE/EN mit anonymisierten Menüaufnahmen erneuert.

## [2.9.4] – 2026-10-31

### Hinzugefügt

- Touch auf Streaming-Titel öffnet die passende TMDB-Infoseite am PC im Standardbrowser.
- Touch auf das Spotify-Cover öffnet die Spotify-App am PC, auch ohne Premium.
- TMDB-Key-Beantragung mit Feldbeispielen in deutscher/englischer Hilfe erklärt.

### Geändert

- **Companion-App 1.0.3** (versionCode 7): modernes Login-/Kopplungs-Design in Hell und Dunkel nach Systemeinstellung, Kontrast mindestens 4,5:1, abgerundete Buttons und Felder, sichtbarer Fokusrahmen für die Fernbedienung. Protokoll und App-ID unverändert.

## [2.9.3] – 2026-10-31

### Hinzugefügt

- **PlayStation-Freunde** in der gemeinsamen Freundesliste (Marke „P“, Online-Status und gespieltes Spiel). Inoffizielle Sony-Schnittstelle über den NPSSO-Code, DPAPI-verschlüsselt, optional und standardmäßig aus; mit Hilfe zum Code, Verbindungsprüfung und Verknüpfung per `psn:Name`.

### Behoben

- Sonys Autorisierungscode mit Punkt (`v3.…`) wird bei der PlayStation-Anmeldung akzeptiert; die Verbindungsdiagnose steht im Log.

## [2.9.2] – 2026-10-31

### Hinzugefügt

- Eigenständige Fensteraufbauten und Bedienwege: Cupertino: einblendbare Sidebar und optionaler Inspector; Fluent: Seitensuche und Zurück-Verlauf; Material: fünf Hauptziele, Unterseiten und schwebende Speicheraktion bei Änderungen. Auch die Systemanzeige nutzt je Profil einen anderen Aufbau.

- Designsysteme bieten eigene Hell-/Dunkel-Paletten; der native Fensterschalter bleibt wirksam, sechs Beispieldateien sind enthalten.

- Designsysteme: Cupertino (gruppiert, großzügige Zeilen), Fluent (kompakte Geometrie, Auswahlindikator), Material (tonale Flächen, Pillen und Zustandsfeedback). Optionales streng validiertes `style` in Themes, Editor-Auswahl, native Einstellungen und Display-Rendering; vorhandene Start-Themes werden anhand ihrer exakten Namen zugeordnet.

### Behoben

- Designsysteme: Kachelbeschriftungen der Übersicht („Seiten auf dem Display“) werden umbrochen statt abgeschnitten; Slider-Spur in Material/Cupertino/Fluent hell aus der Akzentfarbe statt Beige; Systemanzeige bei Material und Cupertino mit 8 px Abstand zur Fußzeile.
- Kontrast der hellen Designsysteme: Beispiel-Themes und eingebaute Paletten erreichen Text, Nebentext, Akzent, Kopfzeilenschrift, Erfolg/Fehler mit mindestens 4,5:1, Trennlinien, Statuspunkte und Balken mit mindestens 3:1; Warn- und Offline-Farben im hellen Display abgedunkelt.
- Web-API: `POST /api/config` ohne `{"config": …}` meldet jetzt einen Fehler (400), statt wirkungslos `ok:true` zu liefern.

## [2.9.1] – 2026-10-31

### Hinzugefügt

- **Amplifier bei Remote-Wiedergabe**: Läuft Spotify auf Handy, Lautsprecher oder Connect und die Systemausgabe bleibt 4 s still, zeigt der Amplifier eine Animation aus Titel und Takt, klar mit „simuliert" gekennzeichnet (keine Messung, kein Mikrofon, keine Spotify-Analyse-API). Neue Einstellung „Balkenfarbe": Pegel (Grün/Gelb/Rot, Standard), Verlauf im Design oder einfarbig.
- **Plugin-Store: Themes**: Farbdesigns lassen sich über den signierten Store teilen und installieren (Karte „Themes“ im Plugin-Store). Eigene signierte Liste `themes.json`, nur Farben, kein Code; Signatur, Größe, SHA-256 und Schema werden geprüft, gesperrte Themes erscheinen nicht, ein Theme gleichen Namens wird nie überschrieben. Drei Start-Themes unter `store-seed/themes`. Wartungswerkzeug: `fl-plugin-sign build-themes|check-themes`.
- **FuchsDeck**: Tasten als 3D-Buttons (Sockel, Lichtkante, Schatten; gedrückt sinkt die Taste ein), runde Symbolenden.
- **Navigation**: Maus-Tooltip an den Statuspunkten der Seitenleiste.
- Hilfe für API-Keys und Tokens: Unter den Zugangsfeldern von Discord, Steam, Xbox, TMDB, Spotify und Home Assistant erklärt eine Karte „So bekommst du …“ in kurzen Schritten (DE/EN), wo der Schlüssel entsteht, und öffnet per Knopf die offizielle Seite. Nur feste https-Adressen werden geöffnet; Schlüssel werden nicht gelesen oder protokolliert. Anleitung und Doku ergänzt.

### Behoben

- Amplifier: Bei Stille bleibt die sichtbare Spotify-Wiedergabeseite aktiv; die simulierte Animation startet dadurch nach vier Sekunden zuverlässig.

- Amplifier: Wechsel des Standard-Audiogeräts wird erkannt und die WASAPI-Verbindung neu aufgebaut.
- Absturz-Fix im Pinsel-Cache von `gfx.cpp` (aus #37, 3d92295); betraf möglicherweise auch 2.9.0.
- Kontrastkorrektur: Anpassungen gegen Hintergrund und Karte heben sich nicht mehr gegenseitig auf (alle Regeln einer Farbe werden gemeinsam erfüllt).

## [2.9.0] – 2026-10-31

### Hinzugefügt

- **Farben & Design**: Neue Option „An Windows anpassen" (Hell/Dunkel und Akzentfarbe von Windows, folgt Änderungen live, Kontrastdesign nutzt die Systemfarben; Text und Balken werden automatisch kontrastkorrigiert). Eigene Themes als JSON-Dateien mit Editor, Live-Vorschau, Kontrastwarnung, Duplizieren, Löschen, Import und Export; „Eigene Farben" werden automatisch migriert. Drei Beispiel-Themes (Cupertino-, Material-, Fluent-Stil) unter `cpp/examples/themes`. Das Einstellungsfenster bietet „Windows" als Darstellung.
- **FuchsDeck**: Tasten als 3D-Buttons (Sockel, Lichtkante, Schatten; gedrückt sinkt die Taste ein), runde Symbolenden.
- **Navigation**: Statuspunkte nur noch bei Datenquellen und Verbindungen (grün = eingerichtet und eingeschaltet, grau = nicht eingerichtet oder aus), mit Legende.
- **Companion / Android TV:** eigener Eintrag im TV-Launcher (Leanback, mit Banner); Fernbedienung: Pfeil links/rechts wechselt die Seite (ein Druck, ein Wechsel), OK ohne Aktion, Zurück unverändert; kurzer Hinweis beim Verbinden. Ohne Kamera wird der QR-Scan nicht angeboten und keine Kameraberechtigung erfragt, manuelle Kopplung bleibt. Geprüft am BeyondTV (Android 11) per ADB-Tasteneingaben; physische Fernbedienung, Standby/CEC und Langzeit sind nicht geprüft.
- **Spotify: Amplifier-Anzeige**: bei laufender Wiedergabe zeigen 16 Balken den Pegel der Windows-Systemausgabe (Spektrum, ca. 8 Bilder pro Sekunde, nur im Querformat). Die Systemausgabe wird lokal per WASAPI-Loopback gelesen, nichts wird aufgezeichnet oder gespeichert, die Analyse läuft nur, solange die Spotify-Seite sichtbar ist. Schalter: Einstellungen → Spotify → *Amplifier-Anzeige* (spotify.amp, Standard an). Gilt für Display, Monitor und Companion; die tatsächliche Bildrate hängt vom Ausgabegerät ab.
- **Streaming-Neustarts: offizielles TMDB-Logo** in der Quellenangabe (README, `THIRD-PARTY-NOTICES.md`) neben dem Pflichttext; Datei `docs/logo/tmdb.svg`.

### Behoben

- Streaming-Neustarts: Die Seite zeigte fast nur Netflix, weil alle gewählten Anbieter in einer Abfrage nach Datum sortiert wurden. Jetzt fragt die App je Anbieter getrennt ab (bis zu 8 Gruppen) und wählt reihum je Anbieter den neuesten Titel; so erscheinen alle gewählten Anbieter, jeweils mit Logo.
- Spotify-Amplifier: Aktivierung erst beim Zeichnen der sichtbaren Wiedergabeseite; nach dem Seitenwechsel endet die Analyse nach höchstens drei Sekunden. Restbalken klingen vollständig auf null ab.
- **Companion / Android TV:** Auch die sichtbare Einrichtung hält den Bildschirm eingeschaltet und verhindert den Bildschirmschoner. Die Vollbildanzeige behält ihren bestehenden Schutz; nach dem Verlassen der App gelten die normalen TV-Einstellungen.

### Nicht enthalten

- Teilen von Themes über den Plugin-Store (Typ „Theme“), Maus-Tooltip für die Statuspunkte und der Amplifier bei Remote-Wiedergabe (Spotify auf Handy oder Lautsprecher) sind **nicht** Teil von 2.9.0.

## [2.8.0] – 2026-10-31

### Hinzugefügt

- **Einstellungen**: Der Schnellzugriff auf der Übersicht hat Symbole und neue Knöpfe für die Anleitung (Deutsch/Englisch) und die Plugin-Werkstatt. Die rechte Seitenleiste „Gerät“ zeigt jedes verbundene Gerät (USB-Display bzw. Monitor, jede Companion-App mit Name, IP-Adresse und Seitenposition) als eigene anwählbare Karte; die Live-Vorschau zeigt das gewählte Gerät.
- **Spotify-Seite**: aktueller Titel mit Cover, Fortschritt und – mit Touch – Tasten für Zurück, Wiedergabe/Pause und Weiter (Spotify Web API). Anmeldung per PKCE ohne Client Secret mit eigener Spotify-Developer-App; Tokens DPAPI-verschlüsselt in `spotify.token`. Einstellungen → Spotify, Doku: [docs/SPOTIFY.md](docs/SPOTIFY.md). Automatisiert geprüft (PKCE-Testvektor, Antwort-Auswertung, Tasten, Rendering); der echte Spotify-Login wurde noch nicht mit einem Konto getestet.
- **Streaming-Neustarts**: neue Display-Seite mit Filmen und Serien der letzten 30 Tage bei den gewählten Streaming-Anbietern (Titel, Datum, Film/Serie, Anbieter-Kürzel). Quelle: TMDB API v3 (nur GET über HTTPS, Cache 1 h), Anbieterdaten von JustWatch. Einstellungen: Seite an/aus, Titel, TMDB-Key (maskiert, DPAPI), Region (Automatik aus der Sprache, überschreibbar), Anbieter-Mehrfachauswahl aus der TMDB-Liste (vorbelegt: Netflix, Prime Video, Disney+, Apple TV+, WOW, RTL+) und Anzahl Einträge. Ohne Key zeigt die Seite „Kein Key“, bei Fehlern oder offline „Keine Daten“. Pflicht-Nachweis „This product uses the TMDB API but is not endorsed or certified by TMDB. Anbieterdaten: JustWatch.“ in den Einstellungen, der Anleitung und `THIRD-PARTY-NOTICES.md`; Fußzeile „TMDB / JustWatch“ auf der Seite. Neuer Konfigurationsabschnitt `[streaming]`, neuer Seitenschlüssel `streaming`. Das offizielle TMDB-Logo ist noch nicht eingebunden. Automatisiert nur die Logik unter Linux geprüft; Windows-Oberfläche und Anzeige noch nicht gebaut oder am Gerät geprüft.
- **Streaming-Neustarts: Anbieter-Logos** statt der Kürzel. Die Logos stammen von TMDB/JustWatch (`logo_path` der Anbieter, Bild von `image.tmdb.org`, w92), werden nur per GET über HTTPS ohne Weiterleitung geladen (Größenlimit, nur PNG/JPEG), einmal im Datenordner unter `cache/tmdb-logos/<Anbieter-ID>.png` abgelegt und quadratisch mit abgerundeten Ecken auf Zeilenhöhe skaliert. Je Titel höchstens 3 Logos, weitere als „+n“. Fehlt ein Logo, steht das Kürzel. Geladen wird im Hintergrund-Thread. Die Logos sind Marken der jeweiligen Anbieter. Nur die Logik unter Linux getestet; Windows-Teil und Darstellung am Gerät noch nicht geprüft.

### Behoben

- Einstellungsfenster: Die linke Navigation passt sich der Fensterhöhe an und läuft nicht mehr unter die Fußleiste (kein Überlappen mit „Keine ungespeicherten Änderungen“).
- **Companion-App 1.0.1**: Der Hintergrund läuft randlos bis an die Bildschirmkanten, der Inhalt bleibt im sicheren Bereich vor abgerundeten Display-Ecken (Android 12+, Radius aus der System-Auskunft) und Kamera-Ausschnitt; gemeldete Auflösung und Touch-Koordinaten beziehen sich auf den sicheren Bereich. Geprüft am Pixel 10 Pro (Ecken 157 px, Ausschnitt oben); Redmi 8 ohne Rundungen unverändert.
- TMDB: Voreinstellung für RTL+ nutzt die TMDB-ID 2750 (Region DE) statt 298.
- `--uninstall` bricht in Testinstanzen (`FUCHSLABS_INSTANCE`) ohne eigenen `FUCHSLABS_INSTALL_DIR` ab, statt die echte Installation (EXE) zu löschen und Autostart-Eintrag samt Programmliste zu hinterlassen.

## [2.7.0] – 2026-10-31

### Hinzugefügt

- **Plugin-Werkstatt**: kindgerechte, interaktive Anleitung (Deutsch/Englisch) zum Bauen eigener Plugins mit Baukasten, Live-Vorschau, Fehler-Detektiv und Datei-Export. In der App unter `/plugin-werkstatt` (Link in der bebilderten Anleitung), als Datei `cpp/res/PLUGIN-WERKSTATT.html`.
- Plugin-Store: Vorschaubilder. Signierte `previews.json` (getrennt vom Index, ältere Apps ignorieren sie), Anzeige im Store-Detailbereich, Werkzeuge `fl-plugin-sign build-previews|check-previews` und `fl-plugin-preview` (rendert Beispielbilder). Bilder für die 8 Start-Plugins unter `store-seed/previews/`.
- Companion: mehrere Handys gleichzeitig, unabhängig steuerbar (`[companion] sync = false`) oder synchron (Standard). Im unabhängigen Betrieb hat jedes Gerät eigene Seitenposition, Auflösung, Wisch-/Tippbedienung und optional eine eigene Seitenliste (Einstellungen → Companion, gespeichert in `companion.json`); Schalter „Geräte synchron anzeigen“. Protokoll unverändert. Automatisiert mit simulierten Geräten sowie auf Pixel 10 Pro und Redmi 8 mit eigenen Listen und injizierten Gesten geprüft; Grenzen siehe Release-Notizen 2.7.0.
- Seiten & Reihenfolge: aktivierte Plugins stehen jetzt in der Liste, lassen sich mit ▲/▼ sortieren und per Haken ein-/ausblenden (Konfigschlüssel `plugin:<id>` in `display.pages` / `display.visible_pages`). Neu aktivierte Plugins erscheinen zunächst hinten.

### Behoben

- Die Haken in Seiten & Reihenfolge wirken jetzt auch ohne laufende Companion-Ausgabe (vorher wurde `display.visible_pages` nur mit Companion ausgewertet).

- Store-Installationen und Updates bleiben jetzt auch bei Plugins ohne Netzwerkquellen ausgeschaltet, bis sie bewusst aktiviert werden. Im Echtsystem mit „Drei Aufgaben“ reproduziert; Regressionstest für Neuinstallation, erneuten Import und Neustart ergänzt.

## [2.6.0] – 2026-10-30

### Hinzugefügt

- Plugin-Plattform, Schlüssel: Produktionsschlüssel erzeugt, Public Key in `plugin_sign.h` eingetragen; Werkzeug `fl-plugin-sign check-index` für die Store-CI.
- Plugin-Plattform, Phase 4 (Texte und Start-Plugins): [Nutzungsbedingungen, Regeln und Datenschutz](docs/PLUGIN-STORE-BEDINGUNGEN.md) (Entwurf, juristisch nicht geprüft), [Autorenleitfaden](docs/PLUGIN-AUTOREN.md), Issue-Vorlage „Plugin melden“, `SECURITY.md` um Plugin-Meldungen ergänzt und 8 Start-Plugins unter `store-seed/plugins/` (Validator und Beispieltests bestehen). Das Store-Repository `PapaFuchs84/ScreenBuddy-Plugins` ist live (Index mit 8 Start-Plugins); der Signaturschlüssel ist erzeugt und in der App eingetragen.

- Plugin-Plattform, Phase 3 (Teil 2): Rohbyte-HTTPS-Abruf, native Seite „Plugin-Store“ (Suche, Kategorien, Hosts vor Installation, Installieren/Aktualisieren, Plugins bleiben aus), Tagesabgleich im Hintergrund, Schalter „Plugin-Store verwenden“. Ohne Signaturschlüssel meldet die Seite „nicht verfügbar“. Siehe [Plugin-Signierung](docs/PLUGIN-SIGNIERUNG.md#store-in-der-app-phase-3-teil-2).
- Plugin-Plattform, Phase 3 (Teil 1, Store-Logik): `plugin_catalog` lädt Index und Sperrliste über einen eingespeisten HTTPS-Abruf, prüft Signatur und Rollback-Schutz, hält einen erneut verifizierten Offline-Cache, listet mit Suche/Kategorie/Status (installiert, Update, nicht unterstützt, gesperrt), zeigt neue Hosts bei Updates, installiert nur signierte und passende Pakete (Plugin bleibt aus, Hosts ohne Zustimmung) und schaltet gesperrte Plugins ab. Ohne eingetragenen Produktionsschlüssel meldet der Store „nicht verfügbar“. **Noch offen:** native Store-Seite in der App und der echte HTTPS-Abruf (Windows). Doku: [Plugin-Signierung](docs/PLUGIN-SIGNIERUNG.md#store-logik-phase-3-teil-1).
- Plugin-Plattform, Phase 2: Ed25519-Signierung für Index und Sperrliste (`plugin_sign`), SHA-256-Paketprüfung inklusive Host-Abgleich, Rollback-Schutz und Werkzeug `fl-plugin-sign`. Der Produktionsschlüssel fehlt noch (Basti erzeugt ihn offline), die App lädt noch nichts herunter. Doku: [Plugin-Signierung](docs/PLUGIN-SIGNIERUNG.md).
- Plugin-Plattform, Phase 1: Manifest-Felder `license` (`MIT`/`CC0-1.0`), `author`, `category` und `min_app_version` (optional, Schema bleibt 1), Prüffunktionen `store_problems` und `app_compatible` sowie der Offline-Validator `fl-plugin-validate` (`--store`, `--app-version`) mit GitHub-Actions-Workflow. Beispiel-Plugins tragen die neuen Felder. Doku: [Paketformat](docs/PLUGIN-PAKETFORMAT.md). Es gibt noch keinen Pluginstore, keine Signierung und keine Store-Oberfläche.

### Behoben

- Plugin-Store: Der Schalter „Plugin-Store verwenden“ wurde beim Speichern nicht übernommen (die Store-Seite hatte keine `collect()`-Methode).
- Plugin-Store-Repository: Plugin-Dateien liegen jetzt zusätzlich unter `docs/plugins/`, weil GitHub Pages nur `docs/` ausliefert; vorher scheiterte die Installation mit „Plugin download failed“.
- Hinweis: Die Phasen-Einträge oben beschreiben den Entwicklungsverlauf; Formulierungen wie „noch kein Store“ oder „Schlüssel fehlt“ gelten in 2.6.0 nicht mehr.

### Geändert

- GitHub-Repository in `PapaFuchs84/ScreenBuddy` umbenannt (vorher `fuchslabs-usb-display`). Update-Prüfung, Release-Links, Anleitungen und Klon-Befehle zeigen auf die neue Adresse. Bereits installierte Versionen finden Updates weiterhin über die Weiterleitung von GitHub.

## [2.5.0] – 2026-10-27

### Hinzugefügt

- Native Direct2D/DirectWrite-Einstellungen ersetzen WebView2; geführte Einrichtung und Display-/Touch-Auswahl.
- Lokale deklarative Plugins und optionale experimentelle HTTPS-Quellen mit Zustimmung je Host.
- Signierte Companion-Vorschau 0.2.1-preview mit dokumentiertem Wechsel von Debug- zu Release-Zertifikat.

### Geprüft

- Windows-Sicht-/Touch-/Native-Bedienung und echtes 2.3.0-Upgrade/Rollback bestanden; Einstellungen erhalten.
- Redmi 8 über USB-Tethering: Quer-/Hochformat, echte Gesten, Timer und gespeicherte Wiederverbindung bestanden.
- 1.429 Windows-Prüfungen, 20 Android-Protokolltests und alle 46 DE/EN-Anleitungsansichten geprüft.

Native Direct2D/DirectWrite-Einstellungen ohne WebView2, geführte Einrichtung, Display-/Touch-Auswahl und deklarative Plugins. Signierte Companion-Vorschau 0.2.1-preview separat enthalten. Windows-Sicht-/Touch-/Bedienprüfung, reales Upgrade 2.3.0 → 2.5.0 und Rückfall auf die gesicherte 2.3.0 bestanden; Konfiguration und Kopplungsdatei erhalten. Redmi 8: USB-Tethering, Quer-/Hochformat, Fingerbedienung, 5-Sekunden-Wechsel und Wiederverbindung ohne neue PIN bestanden. Automatisiert: 1.429 Windows-Prüfungen und 20 Android-Protokolltests.

Prüfgrenzen: Online-Plugins bleiben experimentell; CRL/OCSP-Sperrprüfungen und der vollständige UI-Import-/Consent-Ablauf sind nicht abgenommen. DPI-/Screenreader- und vollständige Funktionsparität sind nicht vollständig geprüft. EN-Anleitung mit ausdrücklich gekennzeichneten deutschen nativen Beispielbildern. Windows-Anmeldetest, WLAN, Launcher-/Boot-Modus und mehrere Android-Geräte bleiben offen.

Die Windows-EXE ist unsigniert. Android verwendet ein neues Release-Zertifikat; eine alte Debug-APK kann nicht direkt aktualisiert werden. [Release-Notizen](docs/RELEASE-NOTES-2.5.md).

Historische Entwicklungsnotizen und frühere Prüfstände: [Archiv](docs/DEVELOPMENT-NOTES-2.5.md).

## [2.3.0] – 2026-10-24

### Neu
- **Companion-Vorschau für Android:** USB/HDMI und Handy haben getrennte Seitenlisten, Seitenstände, Wechselintervalle und Touch-Ziele. Eigene Companion-Einstellungen erscheinen nur, wenn Companion aktiv ist; Datenquellen und Design bleiben gemeinsam.
- Android meldet native Bildgröße und Rotation. PC sendet dazu passende Bilder und verwirft veraltete Touch-Koordinaten. Seitenwahl, Timer und Vorschau sind separat steuerbar. Siehe [Einrichtung und Grenzen](docs/COMPANION.md).
- Begleitende Android-Vorschau-APK `FuchsLabs-Companion-0.2.0-preview.apk`.

### Geändert
- Windows-Version auf 2.3.0 aktualisiert; Deutsch-/Englisch-Anleitung, Testprotokoll und eingebettete Hilfe synchronisiert.
- Performance & Verschlankung: Zeilenweises `std::memcpy` beim Kacheln (`paste()`), Stack-Puffer-Schnellpfad für `strprintf()` zur Vermeidung dynamischer Speicherbelegung, schneller Hex-Farb-Parser ohne Regex/Heap-Allokation, lokaler Inline-Pinsel-Cache in `Canvas::Impl`, Vermeidung von Formatierungsaufwand bei inaktivem Debug-Logging (`is_verbose()`), String-Pooling (`/GF`) sowie Beseitigung aller Compiler-Warnungen in `render.cpp` und `sysinfo.cpp`.
- Die Installation übernimmt vorhandene Einstellungen neben einer portablen EXE. Vor einem Update wird eine lokale Einstellungs-Sicherung angelegt; Klartext-Zugangsdaten werden darin verschlüsselt abgelegt.

### Behoben
- Beenden und `POST /api/quit` blockieren nicht mehr bis zu 30 Sekunden im Infobereich (`Tray`), wenn die Taskleiste nicht verfügbar ist (nicht blockierender `WM_TIMER` statt synchronem `Sleep`).
- Die Deinstallation mit Bereinigung (`--purge`) löscht nun auch `config.toml.install-backup`, `companion.json` (samt Sicherungen/Temporärdateien) und `update-check.json`.
- Die Installation übernimmt neben einer portablen EXE vorhandene Companion-Kopplungen (`companion.json`).
- Bebilderte Anleitungsvorlagen (`anleitung.template.html`, `anleitung.template.en.html`) mit den eingebetteten Ressourcen synchronisiert; Dokumentations- und Versionsverweise auf 2.3.0 korrigiert.

### Prüfumfang
- Redmi 8 bestätigt: automatische Auflösung, Hoch-/Querformat, Seitenwechsel, Fingerwischen und Tippen, Kopplung und Wiederverbindung. Der physische USB-Ausgang gemeinsam mit dem Companion sowie WLAN, Start beim Android-Boot und mehrere reale Android-Geräte bleiben offen.

## [2.2.0] – 2026-10-24

### Neu
- Systemseite per Touch: Tipp auf **RAM** öffnet den Task-Manager, auf **Datenträger** „Programme und Features“ (`appwiz.cpl`), auf **Netzwerk** den Geschwindigkeitstest speedtest.net/de im Standardbrowser. Nur bei aktivem Touch.
- Update-Hinweis: höchstens einmal am Tag (45 s nach dem Start) werden die öffentlichen GitHub-Releases abgefragt, ohne Schlüssel. Eine neuere veröffentlichte Version erscheint als Sprechblase am Tray-Symbol und unter **Einstellungen → Start** (Link zur Download-Seite, **Jetzt prüfen**). Es wird nie etwas heruntergeladen oder installiert. Abschaltbar unter **Start → Auf neue Versionen hinweisen** (`[ui] update_check`). Zeitpunkt und gemeldete Version stehen in `update-check.json` neben der `config.toml`; Testinstanzen fragen nie ab.

### Geändert
- Bebilderte Anleitung (DE/EN) um Systemseite per Touch und Update-Hinweis ergänzt; Dokumentation auf 2.2.0.
- Dokumentation auf 2.1.0: README, Doku, Changelogs und Download-Verweise aktualisiert; bebilderte Anleitung (DE/EN) mit neuem Schritt „Home Assistant“ (Adresse, Token, Verbindung prüfen, Kacheln wählen). Die schon veröffentlichte EXE enthält noch die alte Anleitung; die neue kommt mit dem nächsten Build.
- Dokumentation auf 2.0.3 nachgezogen: README/Schnellstart, Downloadlinks, HDMI-/Touch-Anleitung, Prüfstand und Sicherheitsübersicht; vorhandene deutsche/englische Fassungen gemeinsam aktualisiert. Die Projektregeln und PR-Vorlage verlangen Doku-Pflege ab jetzt bei jeder Änderung.
- Bebilderte Anleitung (ANLEITUNG.html / GUIDE.html) auf C++ 2.0 gebracht: Download der einen EXE statt ZIP, eingebauter Installer (ohne Administratorrechte, Übernahme von 1.x), eigenes Einstellungsfenster (WebView2), Tray-Autostart, Deinstallation über Windows-Apps.
- Beim Start mit Windows startet die App still im Infobereich, ohne die Einstellungsseite zu öffnen (Autostart-Eintrag mit `--autostart`; ältere Einträge werden beim nächsten Start umgestellt). Auch nach einem Neustart aus den Einstellungen öffnet sich kein weiterer Browser-Tab.

### Sicherheit
- CodeQL-Prüfung auf GitHub. Schutz vor Abrufen ins Heimnetz (SSRF) gilt für jeden Blog-Abruf und jede Weiterleitung (`rss.public_url`).

### Behoben
- Prozentwerte in der Einstellungsseite (Helligkeit zeigte nach einer automatischen Korrektur „90 90“).

## [2.1.0] – 2026-10-23

Gemeinsamer Stand aus den beiden zuletzt entwickelten Änderungen; 2.0.9 wird nicht einzeln veröffentlicht.

### Neu
- **Home-Assistant-Seite**: bis zu 4 Entitäten aus Home Assistant auf dem Display. Sensoren (und Binärsensoren) zeigen Wert und Einheit, Schalter (Schalter, Licht, Ventilator, Eingabe-Schalter) zeigen An/Aus und lassen sich bei aktivem Touch per Tipp umlegen. Einrichtung unter Einstellungen → Home Assistant: Adresse, langlebiges Zugriffstoken (DPAPI-verschlüsselt) und Auswahl der Entitäten aus einer Liste, die direkt aus Home Assistant geladen wird. Ohne Touch lassen sich nur Sensoren wählen; bereits gewählte Schalter erscheinen dann nicht. Zugriff über die REST-API, Abfrage alle 15 Sekunden. Schlösser, Rollläden und Alarmanlagen sind bewusst nicht schaltbar.

### Geändert
- Tipp auf einen Freund hat eine feste Reihenfolge: Steam-Chat, sonst das Discord-Profil (dort „Nachricht“ wählen), sonst das Xbox-Profil auf xbox.com im Browser. Fehlt die App eines Ziels (Steam, Discord), wird das nächste verwendet. Der Online-Status spielt keine Rolle mehr; in 2.0.8 öffnete nur Steam etwas.

## [2.0.8] – 2026-10-23

- Tipp auf einen BF6-Spieler öffnet das GameTools-Profil jetzt mit dem Plattformkürzel der Webseite (`pc`, `xboxone`, `ps4`) statt `ea`, das eine leere Seite ergab. Spieler, die GameTools für PC nicht kennt, zeigt die Webseite weiterhin als „nicht gefunden“, obwohl die API sie liefert.
- Tipp auf einen Freund öffnet nur noch den Steam-Chat; Discord und Xbox öffnen vorerst nichts (kein Chat-Link verfügbar), die Profil-Variante aus 2.0.7 entfällt.

## [2.0.7] – nicht einzeln veröffentlicht, enthalten in 2.0.8

- Lange Seitentitel werden in schmalen Kopfzeilen gekürzt, damit Spielerzahl und Uhrzeit lesbar bleiben.
- Touch auf einen BF6-Spieler öffnet sein GameTools-Profil im Browser; die Rangliste zeigt zusätzlich Spielstunden.
- Touch auf Freunde: online erreichbare Konten bevorzugen, je Gruppe Discord → Steam → Xbox; registrierte Apps prüfen und bei Startfehlern weiterprobieren. Steam öffnet den Chat; Discord/Xbox das Profil mit dem Weg zu „Nachricht“ (vom Nutzer bestätigte Variante). Fensterwahl liegt bei der Plattform-App bzw. dem Browser.
- Auswahl verwendet denselben Datenstand, dieselbe Sortierung und Unterseite wie die Anzeige, auch bei breiten Kacheln. Blog-Ziele verwenden ebenfalls den angezeigten Snapshot.
- Deutsche und englische Bedienung, Fehlerbehebung und eingebettete Anleitungen aktualisiert. Automatische Tests öffnen keine echten Chats. Physische Touch-/Plattform-Abnahme offen; siehe [Testprotokoll](cpp/TESTPROTOKOLL.md).

## [2.0.6] – 2026-10-23

- Touch: Tippen auf einen Blogbeitrag öffnet ihn im Standardbrowser auf dem PC; Tippen anderswo und Wischen blättern wie bisher.
- Behoben: Nach „Speichern & anwenden“ verschwand das Einstellungsfenster in den Infobereich. Es öffnet sich nach dem Neustart jetzt wieder.
- Behoben: Eine zweite Instanz (z. B. eine Testversion) konnte den Port der Einstellungsseite mitbenutzen; der Port wird jetzt exklusiv belegt.
- `LICENSE.txt` und `THIRD-PARTY-NOTICES.md` sind in der EXE enthalten; der Installer legt sie in den Installationsordner.
- Download und Prüfsummen: [v2.0.6](https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.0.6). Prüfstatus siehe [Testprotokoll](cpp/TESTPROTOKOLL.md).

## [2.0.5] – 2026-10-23

- HDMI/USB-C: Solange die Anzeige läuft, wird die Windows-Taskleiste auf diesem Bildschirm ausgeblendet (vorher öffnete ein Tippen unten das Startmenü); beim Beenden kommt sie zurück.
- Jede Touch-Geste steht im Protokoll; Hinweis, wenn Touch in den Einstellungen aus ist. Neue Konfigurationen starten mit Touch an.
- Nur an einen Tester weitergegeben (Touch auf echter Hardware bestätigt), nicht einzeln veröffentlicht; enthalten in 2.0.6.

## [2.0.4] – 2026-10-22

- Übersicht: „Vorherige Ansicht“ und „Nächste Ansicht“ steuern direkt die laufende Anzeige, mit aktueller Position unter der Live-Vorschau. Unterseiten und breite Kachelgruppen werden berücksichtigt; der automatische Wechsel läuft weiter.
- Bedienung auf Deutsch und Englisch, deaktivierte Steuerung bei vollständig sichtbaren oder fehlenden Ansichten; keine Speicherung und kein Neustart nötig.
- Download und Prüfsummen: [v2.0.4](https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.0.4). Build- und Prüfstatus siehe [Testprotokoll](cpp/TESTPROTOKOLL.md).

## [2.0.3] – 2026-10-22

- HDMI/USB-C-Vollbild bleibt über der Taskleiste, ohne den Tastaturfokus zu übernehmen; Ausblenden und Wiederherstellen sind abgesichert.
- Native Windows-Touch-Ereignisse statt Maus-Emulation; abgebrochene Gesten und doppelte Seitenwechsel werden abgefangen. Echte Mausbedienung bleibt erhalten.
- Die Display-Einstellungen prüfen die Windows-Zuordnung der Touchgeräte zum gewählten Monitor. „Touch-Bildschirm zuordnen“ öffnet den Windows-Assistenten und pausiert die Vollbildausgabe während der Einrichtung.
- Release-Build und 86 Kernprüfungen bestanden; 56 Monitor-/Touchprüfungen mit injizierten Windows-Eingaben bestanden. Echte Touch-Hardware und der vollständige Zuordnungsassistent bleiben offen. [Testprotokoll](cpp/TESTPROTOKOLL.md).

## [2.0.0] – 2026-10-22 (Vorabversion)

- C++20-Neuimplementierung unter `cpp/`, Discord über D++ und eigenes Win32/WebView2-Einstellungsfenster.
- Eine EXE enthält App, Installer, Updater und Deinstaller; Übernahme von 1.x-Einstellungen möglich. Python-Distributionsordner entfällt.
- WebView2 Evergreen Runtime bleibt externe Voraussetzung; EXE unsigniert.
- 86 Prüfungen bestanden; natives Fenster sichtbar geprüft, COM7-Gegenvergleich vom Nutzer bestätigt. Der erste echte Neustarttest scheiterte an der Windows-Paketumleitung von Installation/Autostart im Codex-Kontext; nach korrigierter Installation bestätigte der Nutzer den erfolgreichen Windows-Neustart mit Tray-Symbol.
- Download und Prüfsummen: [v2.0.0](https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.0.0). [Testprotokoll](cpp/TESTPROTOKOLL.md).

## [1.2] – 2026-10-21

### Hinzugefügt
- **Englische Oberfläche zum Umschalten** (`ui.language = "de" | "en"`): Einstellungsseite, Display-Seiten, Meldungen und Infobereich. Umschalter unter **Start** und **Display › Programm**; beim ersten Start folgt die Sprache der Windows-Sprache. Übersetzungen in `i18n.py` (App) und `webui.html` (Einstellungsseite), deutsche Texte bleiben die Quelle.
- **Englische Anleitung** `GUIDE.html` (aus `anleitung/anleitung.template.en.html`, Bilder mit Beispieldaten); beide Anleitungen verlinken sich gegenseitig, `/anleitung?lang=en` liefert die englische.
- Kaffee-Knopf (PayPal) in der Einstellungsseite links unten, im README und als Sponsor-Knopf auf GitHub (`.github/FUNDING.yml`).
- Git-Repository mit README, CHANGELOG, Projektprotokoll (`PROTOKOLL.md`) und `.gitignore`.
- Vorlagen für Fehlerberichte und Rückmeldungen in der Testphase (`.github/ISSUE_TEMPLATE/`), Hinweise dazu in `TESTPHASE.md`.
- **Eigene Farben** (`display.theme = "eigen"`): Hintergrund, Karten, Kopfzeile & Balken, Akzentschrift, Schrift und Nebentext per Farbwähler über der Vorlage Hell oder Dunkel (`display.color_*`, leer = Vorlage). Live-Vorschau der aktuellen Seite (`POST /api/preview-theme.png`), „Zurücksetzen“ und Warnung bei zu wenig Kontrast (WCAG). Die Kopfzeilenschrift wählt Navy oder Weiß selbst.
- **Beliebige Auflösungen**: Alle Seiten zeichnen in logischen 480 × 320-Koordinaten und werden scharf auf die echte Größe gerendert (`render.ScaledDraw`). Beim 3,5"-Display bleibt das Bild pixelgleich. Breite Leisten zeigen mehrere Seiten nebeneinander (1920 × 720: zwei, 1920 × 480: drei).
- **Bildschirm über HDMI/USB-C** (`display.output = "monitor"`, `monitor_output.py`): randloses Vollbildfenster auf dem gewählten Bildschirm (`display.monitor`, leer = erster Nicht-Hauptbildschirm), ohne Taskleisteneintrag und ohne Fokus zu stehlen, Mauszeiger ausgeblendet. Die App ist jetzt DPI-bewusst (echte Pixelgrößen).
- **Touch-Seitenwechsel** (`display.touch`, nur bei Bildschirmausgabe und wenn Windows einen Touchscreen meldet): nach links wischen = nächste Seite, nach rechts = vorige, Tippen ins linke Drittel = zurück, sonst weiter.

### Dokumentation
- Repository zweisprachig: README, CHANGELOG, CONTRIBUTING, SECURITY und TESTPHASE jeweils auch auf Englisch (`*.en.md`), Issue-Formulare und PR-Vorlage zweisprachig.
- README nach üblichem Aufbau: Badges, Funktionen, Bilder mit Beispieldaten (`docs/screenshots/`), Schnellstart, Zugänge, Konfiguration, Hardware, Bauen, Projektaufbau, Sicherheit, Lizenzhinweis.
- Neu: `CONTRIBUTING.md` (Ablauf, Code-Regeln, Umgang mit Geheimnissen), `SECURITY.md` (Lücken melden, Sicherheitsmodell) und eine Vorlage für Pull Requests.

## [1.1] – 2026-10-21

### Hinzugefügt
- **Einstellungsseite** im Browser unter `http://127.0.0.1:8765/`, geöffnet über das neue Symbol im Infobereich (Doppelklick) oder einen zweiten Programmstart. Bereiche: Start, Übersicht (Live-Vorschau, Seiten an/aus und Reihenfolge, Anzeigedauer, Helligkeit), Freunde, Discord, Battlefield 6, Blogs, System, Display.
- **Ersteinrichtung** für Freunde ohne Vorkenntnisse: Zustand von Display und Discord, Knöpfe zum Beenden und Abschalten der Hersteller-App, Autostart über `HKCU\…\Run` ohne Administratorrechte.
- **Gemeinsame Freundesliste** (`friends.py`): Discord, Steam (offizielle Web-API) und Xbox (OpenXBL) in einer Liste, dieselbe Person nur einmal (automatisch bei gleichem Namen oder per „Personen zusammenführen“, mit Vorschlägen bei ähnlichen Namen), Marken D/S/X je Plattform. PlayStation und EA bewusst nicht eingebaut (keine offizielle Schnittstelle, Sperrrisiko). Tests in `test_friends.py`.
- **Verbindungsstatus** in den Reitern Discord und Freunde: grün mit Kontoname, Anzahl und letzter Abfrage, rot mit Fehlermeldung, grau wenn nicht eingerichtet.
- **Hilfen zum Aufklappen** neben jedem Token- und Schlüsselfeld (Discord, Steam, Profil-Link, Xbox, EA-ID, Blogs) mit Knöpfen, die direkt die richtige Seite öffnen.
- **Bebilderte, interaktive Anleitung** `ANLEITUNG.html` (kindgerecht, „Schritt X von N“, Auswahl der gewünschten Seiten am Anfang, „Klappt nicht?“-Hilfe je Schritt), erreichbar unter `/anleitung` und aus der Einstellungsseite. Quellen in `anleitung/`.
- Screenshots in der Anleitung mit Beispielnamen erneuert; private Xbox-Namen werden in der Aufnahme anonymisiert.
- **FuchsLabs-CI** (`brand.py`): Fuchs-Orange `#F77F00` und Creme `#FFF4E6` als Hauptfarben, Navy `#14213D` für Schrift, geometrisches Fuchs-Logo für Display, Infobereich und EXE-Symbol. Schriften Bahnschrift (Titel, Zahlen) und Segoe UI (Text), keine Web-Fonts.
- **Hell/Dunkel-Umschalter** (`display.theme`), gilt für Display, Einstellungsseite und Anleitung. Hell ist voreingestellt.
- Willkommensbild auf dem Display, solange keine Seite eingerichtet ist.

### Geändert
- Neuer Name **FuchsLabs USB-Display**, alle Hinweise auf den Display-Hersteller entfernt (Code, Texte, EXE).
- Als eigenständige EXE gebaut (PyInstaller, `build.bat`), Python wird beim Anwender nicht mehr gebraucht. Programmgröße von 66 MB auf rund 36 MB gesenkt.
- Discord wird nur geladen, wenn eine Discord-Seite aktiv ist.
- Die reine Seite „Discord-Freunde“ entfällt automatisch, solange die gemeinsame Liste Discord einbezieht.

### Sicherheit
- Discord-Token, Steam- und Xbox-Schlüssel werden mit Windows-DPAPI verschlüsselt gespeichert (`secure.py`) und nie an den Browser oder ins Log gegeben. Alte Klartext-Tokens werden beim Start verschlüsselt.
- `save_config` legt keine Klartext-Sicherung mehr an (Token stand vorher in `.bak`-Dateien).
- Pillow von 11.3.0 (45 bekannte Lücken) auf 13.0.0 angehoben; fremde Bilder nur als PNG/JPEG/WebP/GIF und höchstens 2 MB.
- Einstellungsseite: nur `127.0.0.1`, Host-Prüfung gegen DNS-Rebinding, eigener Header für Änderungen (CSRF), Ablehnung von `Sec-Fetch-Site: cross-site/same-site`, `X-Frame-Options: DENY`, `frame-ancestors 'none'`, `nosniff`.
- Feeds mit `<!ENTITY` werden verworfen, nur http/https, Antworten auf 3 MB begrenzt. AVIF-Modul aus dem Build ausgeschlossen.
- Details in `SICHERHEITSREVIEW.md`.

### Behoben
- Ungültige JSON-Eingaben an `/api/config` führen zu 400 statt 500.
- Im Reiter „Freunde“ stand „null“.

## [1.0] – 2026-10-21

Erste Fassung als Python-Skript, danach als EXE `FuchsLabs-USB-Display-1.0.zip`.

### Hinzugefügt
- Eigener Treiber für das 3,5"-USB-Display (480 × 320, serielles Protokoll über USB-CDC, RGB565, Teil-Updates in Zeilenbändern), ersetzt die Hersteller-App.
- Seite **Discord-Freunde** über einen eigenen Bot (Presence und Server Members Intent), Status, Aktivität, Avatare.
- Seite **Battlefield 6 · Rangliste** über `api.gametools.network`: Rang mit Abzeichen, K/D, Siegquote, Spieler in der Konfiguration.
- Seite **System**: CPU, GPU (`nvidia-smi`), RAM, Datenträger, Netzwerk über den Adapter der Internetverbindung; CPU-Temperatur und Lüfter aus dem HWiNFO-Shared-Memory. `hwinfo-einrichten.bat` stellt HWiNFO sparsam ein und startet es alle 11 Stunden neu.
- Seite **Blog-Updates** (RSS/Atom, Feed wird zur Blog-Adresse gesucht), neuester Beitrag je Blog.
- Seitenrotation alle 15 Sekunden, Autostart, `DOKUMENTATION.md`.

### Behoben
- Bild stand auf dem Kopf: Ausrichtung `reverse_landscape`.
- Netzwerkwerte falsch, weil die Hersteller-App den Loopback-Adapter maß.
- Ab- und Aufblenden beim Seitenwechsel entfernt: Helligkeitsbefehle zwischen Bilddaten erzeugten Bildfehler.
- Helligkeit von 50 auf 90 angehoben.
- Ganzes Bild wird bei jedem Seitenwechsel und alle 5 Minuten neu gesendet. Ein Streifen an fester Stelle bei einfarbigen Testbildern liegt an Display oder Kabel, nicht an der App.

[Unreleased]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.13.0...HEAD
[2.13.0]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.12.1...v2.13.0
[2.6.0]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.5.0...v2.6.0
[2.3.0]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v2.2.0...v2.3.0
[1.2]: https://github.com/PapaFuchs84/ScreenBuddy/compare/v1.1...v1.2
[1.1]: https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v1.1
