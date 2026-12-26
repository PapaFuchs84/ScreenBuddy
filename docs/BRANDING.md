# Branding „Rute“ / Branding "Rute"

**Deutsch**

ScreenBuddy und die Android-App „ScreenBuddy Companion“ folgen der FuchsLabs-Markenrichtlinie „Rute“ (gültig seit 25.12.2026).

| Was | Wert |
|---|---|
| App-Farbe (Kachel, App-Kopf) | `#0092AB`, Schweif `#81DAEE` |
| Aktion hell / dunkel | `#007992` / `#41CBE5`, Text darauf `#FFFFFF` / `#001F26` |
| Zarte Fläche hell / dunkel | `#D2EEF4` (Text `#03424D`) / `#17383F` (Text `#C1E6EE`) |
| Icon-Motiv | großer Monitor mit Kurve, davor ein kleines Zusatzdisplay mit Info-Zeilen, dahinter der Fuchsschweif |
| Schrift | Commissioner, Titel `FLAR 100`, Text `FLAR 0`, Zahlen `tnum` |
| Rollenfarben hell/dunkel | siehe Richtlinie (`cpp/src/brand.h`, `android/app/src/main/res/values*/colors.xml`, `:root` in `cpp/res/webui.html`) |

Die App-Farbe wurde nach „Neue App“ der Richtlinie aus einem freien Farbwinkel abgeleitet (OKLCH-Winkel 213°).

**Quellen und Generatoren**

- `branding/*.svg`: Logo, Zeichen, Icon (zeichengenau aus der Richtlinie bzw. dem freigegebenen Entwurf).
- `python branding/tools/build_assets.py`: Wortmarken-Fassungen, PNG-Größen, ICO (benötigt Microsoft Edge).
- `python branding/tools/gen_marks.py`: erzeugt `cpp/src/brand_marks.inc` (Zeichnung für Fenster, Infobereich, Installer) aus den SVGs.
- Die Android-Symbole (`ic_launcher_fg.png`, `ic_launcher.png`) und die Store-Logos unter `packaging/windows/` werden aus `branding/png/screenbuddy-icon-1024.png` bzw. `screenbuddy-android-fg.svg` erzeugt.

Offen: Store-Screenshots und Bilder der Anleitung zeigen noch das alte Design und werden beim nächsten Release neu aufgenommen.

**English**

ScreenBuddy and the Android app "ScreenBuddy Companion" follow the FuchsLabs brand guideline "Rute" (effective 2026-12-25). App colour (tile, app header) `#0092AB`, tail `#81DAEE`; action `#007992` light / `#41CBE5` dark. Icon: a large monitor with a curve, a small extra display with info lines in front, the fox tail behind. Typeface: Commissioner. Sources and generators are in `branding/` (see the list above). Open: Store screenshots and guide images still show the old design and will be retaken for the next release.