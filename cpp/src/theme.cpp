// © 2026 FuchsLabs
#include "theme.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <set>
#include <system_error>

#include "brand.h"
#include "util.h"

namespace fl::theme {

namespace fs = std::filesystem;

Design design(Style style) {
    switch (style) {
    case Style::Cupertino: return {style, 12, 10, 16, true, false, false};
    case Style::Fluent: return {style, 8, 4, 12, false, false, true};
    case Style::Material: return {style, 20, 1000, 16, false, true, false};
    case Style::Vice: return {style, 16, 12, 14, false, false, false};
    case Style::Taktik: return {style, 1, 2, 12, false, false, false};
    default: return {};
    }
}
Palette profile_palette(Style style, bool dark) {
    if (style == Style::Cupertino) return dark
        ? Palette{{0,0,0},{28,28,30},{56,56,58},{17,136,255},{100,170,255},{242,242,247},{174,174,178},{48,209,88},{255,105,97}}
        : Palette{{242,242,247},{255,255,255},{138,138,141},{0,102,214},{0,86,179},{28,28,30},{96,96,99},{32,124,55},{215,0,21}};
    if (style == Style::Fluent) return dark
        ? Palette{{32,32,32},{44,44,44},{80,80,80},{96,205,255},{96,205,255},{255,255,255},{194,194,194},{108,203,95},{255,153,164}}
        : Palette{{243,243,243},{255,255,255},{138,138,138},{0,95,184},{0,95,184},{26,26,26},{97,97,97},{16,124,16},{196,43,28}};
    if (style == Style::Vice) return dark
        ? Palette{{42,33,71},{59,45,95},{122,104,168},{240,164,124},{232,121,159},{255,246,252},{220,207,232},{143,220,174},{255,143,163}}
        : Palette{{255,244,249},{255,255,255},{174,140,190},{176,52,104},{150,40,98},{42,33,71},{104,84,130},{30,120,70},{190,30,60}};
    if (style == Style::Taktik) return dark
        ? Palette{{16,24,30},{25,36,44},{68,89,106},{255,145,66},{255,145,66},{238,243,244},{169,188,196},{143,214,127},{255,117,102}}
        : Palette{{236,240,242},{255,255,255},{120,140,152},{178,80,14},{178,80,14},{16,24,30},{70,90,102},{40,110,40},{180,40,30}};
    if (style == Style::Material) return dark
        ? Palette{{20,18,24},{33,31,38},{73,69,79},{208,188,255},{208,188,255},{230,225,229},{202,196,208},{129,199,132},{242,184,181}}
        : Palette{{254,247,255},{243,237,247},{139,135,144},{103,80,164},{103,80,164},{29,27,32},{73,69,79},{45,122,49},{179,38,30}};
    return builtin(dark);
}
const char* style_name(Style style) {
    switch (style) {
    case Style::Cupertino: return "cupertino";
    case Style::Fluent: return "fluent";
    case Style::Material: return "material";
    case Style::Vice: return "vice";
    case Style::Taktik: return "taktik";
    default: return "fuchslabs";
    }
}
std::optional<Style> parse_style(const std::string& value) {
    for (auto s : {Style::FuchsLabs, Style::Cupertino, Style::Fluent, Style::Material, Style::Vice, Style::Taktik})
        if (value == style_name(s)) return s;
    return std::nullopt;
}

// ---------------------------------------------------------------- Palette
Color* Palette::slot(const std::string& k) {
    if (k == "bg") return &bg;
    if (k == "card") return &card;
    if (k == "line") return &line;
    if (k == "header") return &header;
    if (k == "accent") return &accent;
    if (k == "text") return &text;
    if (k == "muted") return &muted;
    if (k == "success") return &success;
    if (k == "danger") return &danger;
    return nullptr;
}
const Color* Palette::slot(const std::string& k) const { return const_cast<Palette*>(this)->slot(k); }
bool Palette::operator==(const Palette& o) const {
    for (const char* k : COLOR_KEYS) if (!(*slot(k) == *o.slot(k))) return false;
    return true;
}

Palette builtin(bool dark) {
    Palette p{};
    if (dark) {
        p.bg = brand::GRUND_D; p.card = brand::FLAECHE_D; p.line = brand::LINIE_D; p.header = brand::AKTION;
        p.accent = brand::AKTION_D; p.text = brand::TEXT_D; p.muted = brand::TEXT2_D;
        p.success = brand::OK_D; p.danger = brand::FEHLER_D;
    } else {
        p.bg = brand::GRUND; p.card = brand::FLAECHE; p.line = brand::LINIE; p.header = brand::AKTION;
        p.accent = brand::AKTION; p.text = brand::TEXT; p.muted = brand::TEXT2;
        p.success = brand::OK; p.danger = brand::FEHLER;
    }
    return p;
}
// ---------------------------------------------------------------- Kontrast
static double lum(Color c) {
    double v[3] = {c.r / 255.0, c.g / 255.0, c.b / 255.0};
    for (auto& x : v) x = x <= 0.03928 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
    return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
}
double contrast(Color a, Color b) {
    double la = lum(a), lb = lum(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}
Color readable_on(Color bg) { return contrast(brand::NAVY, bg) >= contrast(brand::WHITE, bg) ? brand::NAVY : brand::WHITE; }

static Color mixc(Color a, Color b, double t) {
    auto m = [&](uint8_t x, uint8_t y) { return (uint8_t)std::clamp((int)std::lround(x + (y - x) * t), 0, 255); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b)};
}

namespace {
struct Rule { const char* fg; const char* bg; double min; };
// Text und Akzentschrift auf Hintergrund und Karte; Linien werden nicht geprüft (reine Zier)
constexpr Rule RULES[] = {{"text", "bg", MIN_TEXT},    {"text", "card", MIN_TEXT},   {"muted", "bg", MIN_TEXT},
                          {"muted", "card", MIN_TEXT}, {"accent", "bg", MIN_TEXT},   {"accent", "card", MIN_BAR},
                          {"success", "card", MIN_BAR}, {"danger", "card", MIN_BAR}};
}  // namespace

std::vector<Warning> contrast_warnings(const Palette& p) {
    std::vector<Warning> out;
    for (const auto& r : RULES) {
        double c = contrast(*p.slot(r.fg), *p.slot(r.bg));
        if (c + 1e-9 < r.min) out.push_back({r.fg, r.bg, std::round(c * 100) / 100, r.min});
    }
    return out;
}

// Farbe in Richtung Schwarz/Weiß schieben, bis sie ALLE Vorgaben (Hintergrund + Mindestkontrast) gleichzeitig erreicht.
// Alle Vorgaben einer Farbe gehören in einen Aufruf: getrennte Schritte können sich gegenseitig aufheben (2.9.1).
struct Need { Color bg; double min; };
static Color push(Color c, const std::vector<Need>& needs) {
    auto ok = [&](Color x) { for (const Need& n : needs) if (contrast(x, n.bg) < n.min) return false; return true; };
    if (ok(c)) return c;
    double avg = 0;
    for (const Need& n : needs) avg += lum(n.bg);
    avg /= (double)needs.size();
    const Color first = avg > 0.4 ? Color{0, 0, 0} : Color{255, 255, 255};
    const Color second = avg > 0.4 ? Color{255, 255, 255} : Color{0, 0, 0};
    for (Color target : {first, second})
        for (int i = 1; i <= 50; ++i) {
            Color x = mixc(c, target, i / 50.0);
            if (ok(x)) return x;
        }
    return first;
}

Palette correct_contrast(const Palette& in, std::vector<std::string>* changed) {
    Palette p = in;
    // Pro Farbe genau ein Aufruf mit allen Regeln aus RULES (Text/Nebentext/Akzent/Status gegen Hintergrund und Karte)
    for (const char* key : {"text", "muted", "accent", "success", "danger"}) {
        std::vector<Need> needs;
        for (const auto& r : RULES)
            if (std::string(r.fg) == key) needs.push_back({*p.slot(r.bg), r.min});
        Color* col = p.slot(key);
        Color n = push(*col, needs);
        if (!(n == *col)) { *col = n; if (changed) changed->push_back(key); }
    }
    // Kopfzeile (Balken): nur Hintergrund der Karten zählt; Fuchs-Orange auf Creme erreicht das nicht und bleibt Marke
    return p;
}

// ---------------------------------------------------------------- Windows
WindowsSettings read_windows_settings() {
    WindowsSettings w;
    DWORD v = 1, size = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS)
        w.light = v != 0;
    DWORD acc = 0;
    size = sizeof(acc);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, nullptr,
                     &acc, &size) == ERROR_SUCCESS) {
        w.accent = {(uint8_t)(acc & 0xFF), (uint8_t)((acc >> 8) & 0xFF), (uint8_t)((acc >> 16) & 0xFF)};  // 0xAABBGGRR
        w.has_accent = true;
    } else {
        size = sizeof(acc);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"ColorizationColor", RRF_RT_REG_DWORD,
                         nullptr, &acc, &size) == ERROR_SUCCESS) {
            w.accent = {(uint8_t)((acc >> 16) & 0xFF), (uint8_t)((acc >> 8) & 0xFF), (uint8_t)(acc & 0xFF)};  // 0xAARRGGBB
            w.has_accent = true;
        }
    }
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
        auto col = [](int idx) { COLORREF c = GetSysColor(idx); return Color{GetRValue(c), GetGValue(c), GetBValue(c)}; };
        w.high_contrast = true;
        w.hc_bg = col(COLOR_WINDOW);
        w.hc_text = col(COLOR_WINDOWTEXT);
        w.hc_accent = col(COLOR_HOTLIGHT);
        w.hc_muted = col(COLOR_GRAYTEXT);
        w.light = lum(w.hc_bg) > 0.4;
    }
    return w;
}

Palette windows_palette(const WindowsSettings& w) {
    Palette p = builtin(!w.light);
    if (w.high_contrast) {
        // Systemfarben, damit Windows-Kontrastdesigns (auch Farbenblind-Varianten) auf dem Display ankommen.
        p.bg = w.hc_bg; p.card = w.hc_bg; p.line = w.hc_text; p.text = w.hc_text; p.muted = w.hc_muted;
        p.accent = w.hc_accent; p.header = w.hc_accent; p.success = w.hc_accent; p.danger = w.hc_text;
        return correct_contrast(p);
    }
    if (w.light) {
        p.bg = {243, 243, 243}; p.card = {255, 255, 255}; p.line = {222, 222, 222};
        p.text = {26, 26, 26}; p.muted = {96, 96, 96};
    } else {
        p.bg = {32, 32, 32}; p.card = {43, 43, 43}; p.line = {64, 64, 64};
        p.text = {255, 255, 255}; p.muted = {170, 170, 170};
    }
    if (w.has_accent) p.accent = w.accent;
    else p.accent = w.light ? brand::AKTION : brand::AKTION_D;
    // Kopfzeile und Logo bleiben in der ScreenBuddy-Farbe; nur die Akzentfarbe kommt von Windows
    return correct_contrast(p);
}

// ---------------------------------------------------------------- Auflösen
namespace {
struct Entry { const char* key; Style style; bool dark; };
constexpr Entry ENTRIES[] = {
    {"hell", Style::FuchsLabs, false},     {"dunkel", Style::FuchsLabs, true},
    {"material-hell", Style::Material, false}, {"material-dunkel", Style::Material, true},
    {"cupertino-hell", Style::Cupertino, false}, {"cupertino-dunkel", Style::Cupertino, true},
    {"fluent-hell", Style::Fluent, false}, {"fluent-dunkel", Style::Fluent, true},
    {"vice-hell", Style::Vice, false},     {"vice-dunkel", Style::Vice, true},
    {"taktik-hell", Style::Taktik, false}, {"taktik-dunkel", Style::Taktik, true},
};
const Entry* find_entry(const std::string& key) {
    for (const auto& e : ENTRIES) if (key == e.key) return &e;
    return nullptr;
}
}  // namespace

std::string theme_key(Style style, bool dark) {
    for (const auto& e : ENTRIES) if (e.style == style && e.dark == dark) return e.key;
    return DEFAULT_ID;
}
std::vector<std::string> all_keys() {
    std::vector<std::string> out;
    for (const auto& e : ENTRIES) out.push_back(e.key);
    out.push_back(WINDOWS_ID);
    return out;
}
std::string normalize_key(const std::string& k) {
    if (k == WINDOWS_ID || find_entry(k)) return k;
    if (k == "material-orange") return "material-dunkel";
    if (k == "material") return "material-dunkel";
    if (k == "cupertino" || k == "fluent") return k + "-hell";
    if (k == VICE_ID) return "vice-dunkel";
    if (k == TAKTIK_ID) return "taktik-dunkel";
    return "";
}
bool valid_theme_key(const std::string& k) { return !normalize_key(k).empty(); }
Style key_style(const std::string& key) { const Entry* e = find_entry(key); return e ? e->style : Style::FuchsLabs; }
bool key_dark(const std::string& key) { const Entry* e = find_entry(key); return e && e->dark; }

bool parse_hex(const std::string& s, Color& out) {
    if (s.size() != 7 || s[0] != '#') return false;
    uint8_t v[3];
    for (int i = 0; i < 3; ++i) {
        int n = 0;
        for (int k = 1; k <= 2; ++k) {
            char c = s[1 + i * 2 + (k - 1)];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            n = n * 16 + d;
        }
        v[i] = (uint8_t)n;
    }
    out = {v[0], v[1], v[2]};
    return true;
}
std::string to_hex(Color c) { return strprintf("#%02X%02X%02X", c.r, c.g, c.b); }

ojson sanitize_overrides(const ojson& in) {
    ojson out = ojson::object();
    if (!in.is_object()) return out;
    for (const auto& [key, colors] : in.items()) {
        if (!valid_theme_key(key) || normalize_key(key) != key || !colors.is_object()) continue;
        ojson one = ojson::object();
        for (const char* ck : COLOR_KEYS) {
            if (!colors.contains(ck) || !colors[ck].is_string()) continue;
            Color c;
            if (parse_hex(colors[ck].get<std::string>(), c)) one[ck] = to_hex(c);
        }
        if (!one.empty()) out[key] = one;
    }
    return out;
}

static void apply_overrides(Palette& p, const ojson& overrides, const std::string& key) {
    if (!overrides.is_object() || !overrides.contains(key) || !overrides[key].is_object()) return;
    for (const char* ck : COLOR_KEYS) {
        Color c;
        if (overrides[key].contains(ck) && overrides[key][ck].is_string() && parse_hex(overrides[key][ck].get<std::string>(), c))
            *p.slot(ck) = c;
    }
}

Resolved resolve(const std::string& wanted, const ojson& overrides, const WindowsSettings* ws) {
    Resolved r;
    std::string key = normalize_key(wanted);
    if (key == WINDOWS_ID) {
        WindowsSettings w = ws ? *ws : read_windows_settings();
        r.windows = true;
        r.dark = !w.light;
        r.base = r.dark ? "dunkel" : "hell";
        r.colors = windows_palette(w);
        apply_overrides(r.colors, overrides, key);
        // Balken in der Akzentfarbe, gegen Hintergrund und Karte mindestens 3:1
        r.bar = push(w.high_contrast ? r.colors.header : r.colors.accent, {{r.colors.bg, MIN_BAR}, {r.colors.card, MIN_BAR}});
        return r;
    }
    const Entry* e = find_entry(key);
    if (!e) {
        r = resolve(DEFAULT_ID, overrides, ws);
        r.found = false;
        return r;
    }
    r.style = e->style;
    r.dark = e->dark;
    r.base = r.dark ? "dunkel" : "hell";
    r.colors = e->style == Style::FuchsLabs ? builtin(r.dark) : correct_contrast(profile_palette(e->style, r.dark));
    apply_overrides(r.colors, overrides, key);
    r.bar = r.colors.header;
    return r;
}

// ---------------------------------------------------------------- Migration alter Einstellungen
// Aus den früheren eigenen Theme-Dateien (themes/<id>.json) nur lesen, nie ändern oder löschen.
static bool read_old_custom(const std::string& id, std::string& key, ojson& colors) {
    if (id.empty() || id.size() > 40) return false;
    for (char c : id) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    std::error_code ec;
    const fs::path file = install_dir() / L"themes" / widen(id + ".json");
    if (!fs::is_regular_file(file, ec) || fs::file_size(file, ec) > 8192) return false;
    std::ifstream in(file, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    ojson j = ojson::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("colors") || !j["colors"].is_object()) return false;
    const bool dark = j.value("base", std::string("hell")) == "dunkel";
    Style style = Style::FuchsLabs;
    if (j.contains("style") && j["style"].is_string()) {
        if (auto s = parse_style(j["style"].get<std::string>())) style = *s;
    } else if (j.contains("name") && j["name"].is_string()) {
        const std::string n = j["name"].get<std::string>();
        style = n == "Cupertino-Stil" ? Style::Cupertino : n == "Fluent-Stil" ? Style::Fluent : n == "Material-Stil" ? Style::Material : n == "Vice-Sunset" ? Style::Vice : Style::FuchsLabs;
    }
    key = theme_key(style, dark);
    const Palette base = style == Style::FuchsLabs ? builtin(dark) : correct_contrast(profile_palette(style, dark));
    colors = ojson::object();
    for (const char* ck : COLOR_KEYS) {
        Color c;
        if (j["colors"].contains(ck) && j["colors"][ck].is_string() && parse_hex(j["colors"][ck].get<std::string>(), c) && !(c == *base.slot(ck)))
            colors[ck] = to_hex(c);
    }
    return true;
}

bool migrate_config(ojson& cfg) {
    if (!cfg.contains("display") || !cfg["display"].is_object()) return false;
    ojson& d = cfg["display"];
    bool changed = false;
    ojson overrides = sanitize_overrides(d.contains("theme_colors") ? d["theme_colors"] : ojson::object());
    const std::string old = d.contains("theme") && d["theme"].is_string() ? d["theme"].get<std::string>() : std::string();
    std::string key = normalize_key(old);
    if (old == "eigen") {
        // Frühere „Eigene Farben“: Vorlage hell/dunkel plus die eingetragenen Farben
        key = d.value("color_base", std::string("hell")) == "dunkel" ? "dunkel" : "hell";
        ojson one = ojson::object();
        auto get = [&](const char* k) { Color c; std::string v = d.value(std::string("color_") + k, std::string()); return parse_hex(v, c) ? std::optional<Color>(c) : std::nullopt; };
        for (const char* ck : {"bg", "card", "header", "accent", "text", "muted"})
            if (auto c = get(ck)) one[ck] = to_hex(*c);
        if (get("bg") || get("muted")) {
            const Palette base = builtin(key == "dunkel");
            one["line"] = to_hex(mixc(get("bg").value_or(base.bg), get("muted").value_or(base.muted), 0.2));
        }
        if (!one.empty() && !overrides.contains(key)) overrides[key] = one;
    } else if (old.rfind("custom:", 0) == 0) {
        ojson colors;
        if (read_old_custom(old.substr(7), key, colors)) { if (!colors.empty() && !overrides.contains(key)) overrides[key] = colors; }
        else key = DEFAULT_ID;
    } else if (key.empty()) {
        key = DEFAULT_ID;
    }
    overrides = sanitize_overrides(overrides);   // feste Reihenfolge, damit ein zweiter Lauf nichts mehr ändert
    if (!old.empty() ? old != key : !d.contains("theme")) { d["theme"] = key; changed = true; }
    if (!d.contains("theme_colors") || d["theme_colors"] != overrides) { d["theme_colors"] = overrides; changed = true; }
    return changed;
}

}  // namespace fl::theme