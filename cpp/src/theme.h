// © 2026 FuchsLabs
// Farbdesigns: FuchsLabs-CI (Rute), Material, Cupertino, Fluent, Vice Sunset, Taktik-HUD je hell/dunkel, "An Windows anpassen".
// Reine Logik ohne Zeichnen; nur read_windows_settings() fragt Windows ab.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "config.h"
#include "gfx.h"

namespace fl::theme {

inline constexpr const char* WINDOWS_ID = "windows";
inline constexpr const char* DEFAULT_ID = "dunkel";     // FuchsLabs dunkel (Rute)
inline constexpr const char* VICE_ID = "vice-sunset";   // nur noch als alter Schlüssel (→ vice-dunkel)
inline constexpr const char* TAKTIK_ID = "taktik-hud";  // nur noch als alter Schlüssel (→ taktik-dunkel)
// Die neun Farben eines Themes (Reihenfolge = Reihenfolge im JSON und im Editor)
inline constexpr const char* COLOR_KEYS[9] = {"bg", "card", "line", "header", "accent", "text", "muted", "success", "danger"};

struct Palette {
    Color bg, card, line, header, accent, text, muted, success, danger;
    Color* slot(const std::string& key);
    const Color* slot(const std::string& key) const;
    bool operator==(const Palette& o) const;
};

enum class Style { FuchsLabs, Cupertino, Fluent, Material, Vice, Taktik };
struct Design {
    Style style = Style::FuchsLabs;
    float card_radius = 8, button_radius = 8, spacing = 12;
    bool grouped = false, tonal = false, underline_selection = false;
};
Design design(Style style);
Palette profile_palette(Style style, bool dark);
std::optional<Style> parse_style(const std::string& value);
const char* style_name(Style style);

// FuchsLabs-CI
Palette builtin(bool dark);

// ---------------------------------------------------------------- Windows
struct WindowsSettings {
    bool light = true;              // AppsUseLightTheme
    bool has_accent = false;
    Color accent{0, 120, 212};
    bool high_contrast = false;     // Kontrastdesign aktiv
    Color hc_bg{0, 0, 0}, hc_text{255, 255, 255}, hc_accent{255, 255, 0}, hc_muted{192, 192, 192};
};
WindowsSettings read_windows_settings();   // Registry + SystemParametersInfo; Fallback: hell, kein Akzent
// Hell/Dunkel plus Akzentfarbe von Windows. Kopfzeile bleibt Fuchs-Orange (nur accent wird ersetzt);
// Kontrastdesign nutzt die Systemfarben. Das Ergebnis ist bereits kontrastkorrigiert.
Palette windows_palette(const WindowsSettings& w);

// ---------------------------------------------------------------- Kontrast
inline constexpr double MIN_TEXT = 4.5;   // Text auf Hintergrund und Karten
inline constexpr double MIN_BAR = 3.0;    // Balken/Akzent als Fläche
struct Warning {
    std::string a, b;     // Farbschlüssel, z. B. "text", "bg"
    double ratio, needed;
};
std::vector<Warning> contrast_warnings(const Palette& p);
// Passt Farben minimal an (heller/dunkler), bis alle Mindestkontraste erreicht sind. Hintergrund bleibt unverändert.
Palette correct_contrast(const Palette& p, std::vector<std::string>* changed = nullptr);
double contrast(Color a, Color b);
Color readable_on(Color bg);            // Navy oder Weiß, je nach Kontrast

// ---------------------------------------------------------------- Auflösen
// Schlüssel: "hell" | "dunkel" (FuchsLabs), "<stil>-hell" | "<stil>-dunkel" (material, cupertino, fluent, vice, taktik), "windows".
// Alte Schlüssel (material-orange, cupertino, fluent, vice-sunset, taktik-hud, custom:<id>, eigen) werden von migrate_config umgesetzt.
struct Resolved {
    Style style = Style::FuchsLabs;
    Palette colors{};
    Color bar{};            // Balken/Schalter: bei Windows die korrigierte Akzentfarbe (≥ 3:1), sonst die Kopfzeilenfarbe
    bool dark = false;
    std::string base = "hell";
    bool windows = false;
    bool found = true;
};
// overrides: {"<schlüssel>": {"bg": "#RRGGBB", …}} = eigene Farbanpassungen je Theme und Modus (display.theme_colors)
Resolved resolve(const std::string& theme_key, const ojson& overrides = ojson(), const WindowsSettings* ws = nullptr);
bool valid_theme_key(const std::string& key);            // auch alte Schlüssel
std::string normalize_key(const std::string& key);       // alter/neuer Schlüssel → neuer Schlüssel, "" = unbekannt
std::string theme_key(Style style, bool dark);
std::vector<std::string> all_keys();                      // alle gültigen Schlüssel inkl. windows
Style key_style(const std::string& key);
bool key_dark(const std::string& key);
bool parse_hex(const std::string& s, Color& out);        // strikt #RRGGBB
std::string to_hex(Color c);
ojson sanitize_overrides(const ojson& in);               // nur bekannte Schlüssel und gültige Farben

// Alte Einstellungen (theme = material-orange/…/custom:<id>/eigen samt color_*) → neue Schlüssel und display.theme_colors;
// true = cfg geändert. Eigene Theme-Dateien im Ordner themes werden nur gelesen, nie verändert.
bool migrate_config(ojson& cfg);

}  // namespace fl::theme
