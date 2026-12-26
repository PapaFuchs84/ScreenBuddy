# Themes / Farbdesigns

[Menü und Themes / Menu and themes](NAVIGATION.md) · [English](NAVIGATION.en.md)

**Deutsch** · [English below](#english)

## Überblick (ab 2.20)

Es gibt **sechs Themes**, jedes in **Hell** und **Dunkel**. Ein Theme legt Farben und Aufbau (Fensterprofil) zusammen fest. Es gibt keinen Theme-Store und keinen Theme-Editor mehr.

| Theme | Charakter |
| --- | --- |
| **FuchsLabs** (Standard, Dunkel) | Markenfarben „Rute“, Petrol-Türkis |
| **Material** | Material-Aufbau, große Zeilen, Karten |
| **Cupertino** | Sidebar, schwebende Werkzeugleiste, gruppierte Listen |
| **Fluent** | Seitensuche, Breadcrumb, dichte Statuskacheln |
| **Vice Sunset** | Neon-Verlauf, Bangers-Schrift; Hell ist eine ruhigere Variante |
| **Taktik-HUD** | Militär-HUD mit Szenenbild; Hell ist eine helle Variante |
| **An Windows anpassen** | übernimmt Hell/Dunkel, Akzentfarbe und Kontrastdesign von Windows |

Auswahl unter **Einstellungen → Design**: Theme wählen, dann Hell oder Dunkel. Bei „An Windows anpassen“ bestimmt Windows den Modus.

## Farben anpassen

Jedes Theme lässt sich **je Modus** (Hell/Dunkel) individuell einfärben: Hintergrund, Karten, Linien, Kopfzeile und Balken, Akzentschrift, Schrift, Nebentext, Erfolg/online sowie Fehler/Warnung. Leere Felder nehmen die Farbe des Themes.

- Live-Vorschau der aktuellen Seite, Warnung bei zu wenig Kontrast (WCAG 4,5:1 für Text, 3:1 für Balken), „Kontrast korrigieren“ und „Auf Theme zurücksetzen“.
- Gespeichert wird je Theme und Modus unter `display.theme_colors`, zum Beispiel:

```toml
[display]
theme = "material-dunkel"
theme_colors = { "material-dunkel" = { bg = "#101820", accent = "#41CBE5" } }
```

## Schlüssel in `display.theme`

`hell`, `dunkel` (FuchsLabs), `material-hell`, `material-dunkel`, `cupertino-hell`, `cupertino-dunkel`, `fluent-hell`, `fluent-dunkel`, `vice-hell`, `vice-dunkel`, `taktik-hell`, `taktik-dunkel`, `windows`.

## Umstieg alter Einstellungen

Beim ersten Start werden alte Werte automatisch umgesetzt (nichts geht verloren):

- `material-orange`, `material` → `material-dunkel`; `cupertino`, `fluent` → `-hell`; `vice-sunset` → `vice-dunkel`; `taktik-hud` → `taktik-dunkel`.
- `eigen` (Eigene Farben) → `hell` oder `dunkel` mit den eingetragenen Farben als Anpassung.
- `custom:<id>` (eigene Themes aus Editor oder Store) → Stil und Modus des Themes plus seine Farben als Anpassung. Die alte Datei unter `themes/` wird nur gelesen, nie gelöscht. Ist sie nicht mehr da, gilt FuchsLabs Dunkel.
- Die Abfrage „Neuen Standard setzen?“ entfällt.

## Für Entwickler

Auflösung: `theme::resolve(key, overrides)`; die Palette wird nach dem Anpassen auf Kontrast geprüft und korrigiert. Die Signatur-Bibliothek `fl-plugin-sign` kann Theme-Listen weiter bauen (Altbestand im Store-Repo), die App lädt sie nicht mehr.

<a id="english"></a>

## English

### Overview (from 2.20)

There are **six themes**, each in **Light** and **Dark**. A theme sets colours and layout profile together. The theme store and the theme editor are gone.

| Theme | Character |
| --- | --- |
| **FuchsLabs** (default, dark) | "Rute" brand colours, petrol teal |
| **Material** | Material layout, large rows, cards |
| **Cupertino** | sidebar, floating toolbar, grouped lists |
| **Fluent** | page search, breadcrumb, dense status tiles |
| **Vice Sunset** | neon gradient, Bangers type; light is a calmer variant |
| **Tactical HUD** | military HUD with scene image; light is a bright variant |
| **Match Windows** | follows Windows light/dark, accent colour and high contrast |

Choose under **Settings → Design**: pick the theme, then Light or Dark. With "Match Windows" the system decides the mode.

### Adjusting colours

Every theme can be recoloured **per mode**: background, cards, lines, header and bars, accent text, text, secondary text, success/online and error/warning. Empty fields use the theme colour.

- Live preview of the current page, low-contrast warning (WCAG 4.5:1 text, 3:1 bars), "Fix contrast" and "Reset to theme".
- Stored per theme and mode in `display.theme_colors` (see the example above).

### Keys in `display.theme`

`hell`, `dunkel` (FuchsLabs), `material-hell|dunkel`, `cupertino-hell|dunkel`, `fluent-hell|dunkel`, `vice-hell|dunkel`, `taktik-hell|dunkel`, `windows`.

### Migration of old settings

Old values are converted on first start, nothing is lost: legacy keys map to the new ones (`material-orange` → `material-dunkel`, `cupertino`/`fluent` → `-hell`, `vice-sunset` → `vice-dunkel`, `taktik-hud` → `taktik-dunkel`); `eigen` and `custom:<id>` become the matching base theme plus colour adjustments. Old theme files are only read, never deleted. The "set new default?" prompt is removed.
