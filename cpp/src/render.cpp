// © 2026 FuchsLabs
#include "render.h"
#include "page_samples.h"
#include "page_frame.h"
#include "layout_edit.h"
#include "theme.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <limits>
#include <regex>

#include "amp_logic.h"
#include "bf6.h"
#include "brand.h"
#include "ha.h"
#include "i18n.h"
#include "util.h"

namespace fl::render {

namespace {

constexpr int HEADER_H = 34, FOOTER_H = 18, AVATAR = 32, LOGO_SIZE = 20;   // LOGO_SIZE: Anbieter-Logo (Streaming)
constexpr float SYS_GAP = 6, SYS_SMALL = 62;   // Systemansicht: Abstand und Höhe der Karten RAM / Datenträger

static size_t revision = 0;
Theme g_theme;
std::mutex g_mutex;
int row_height() { return g_theme.style == theme::Style::Cupertino ? 48 : g_theme.style == theme::Style::Material ? 52 : 44; }

Color mix(Color a, Color b, double t) {
    auto m = [t](uint8_t x, uint8_t y) { return (uint8_t)std::nearbyint(x + (y - x) * t); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b)};
}

int pyround_i(double v) { return (int)std::nearbyint(v); }
int floordiv(double a, double b) { return (int)std::floor(a / b); }

std::string num(std::optional<double> v, int decimals = 0, const std::string& unit = "") {
    if (!v) return "–";
    return format_num(*v, decimals) + (unit.empty() ? "" : " " + unit);
}

const std::map<std::string, std::string> STATUS_LABEL = {
    {"online", "Online"}, {"idle", "Abwesend"}, {"dnd", "Bitte nicht stören"}, {"offline", "Offline"}};

struct Preset {
    Color bg, card, header, accent, text, muted;
};
const std::map<std::string, Preset> PRESETS = {
    {"hell", {brand::GRUND, brand::FLAECHE, brand::AKTION, brand::AKTION, brand::TEXT, brand::TEXT2}},
    {"dunkel", {brand::GRUND_D, brand::FLAECHE_D, brand::AKTION, brand::AKTION_D, brand::TEXT_D, brand::TEXT2_D}},
};

// Einmal beim Laden: helles Design als Ausgangszustand
struct InitTheme {
    InitTheme() { set_theme("hell"); }
} g_init_theme;

// Covers and logos only change with the track or the source, but animated pages redraw at up to
// 60/s: keep the last few scaled copies per thread instead of a high-quality resize every frame.
// The weak pointer makes a replaced source image a miss even if its address is reused.
const Image& scaled(const ImagePtr& src, int w, int h) {
    // Up to 48 entries and 16 MB: a friends page shows many small avatars, a music page one large cover.
    struct Entry { std::weak_ptr<const Image> src; const Image* key = nullptr; int w = 0, h = 0; Image out; };
    thread_local std::vector<Entry> cache;
    thread_local size_t bytes = 0;
    for (auto& e : cache)
        if (e.key == src.get() && e.w == w && e.h == h && e.src.lock() == src) return e.out;
    Image out = resize(*src, w, h);
    const size_t need = out.px.size() * 4;
    while (!cache.empty() && (cache.size() >= 48 || bytes + need > (size_t(16) << 20))) {
        bytes -= cache.front().out.px.size() * 4;
        cache.erase(cache.begin());
    }
    bytes += need;
    cache.push_back({src, src.get(), w, h, std::move(out)});
    return cache.back().out;
}

// thumbnail() semantics (keep aspect ratio, only shrink) through the same cache.
const Image& fitted(const ImagePtr& src, int max_w, int max_h) {
    if (src->w <= max_w && src->h <= max_h) return *src;
    const double r = std::min((double)max_w / src->w, (double)max_h / src->h);
    return scaled(src, std::max(1, (int)std::lround(src->w * r)), std::max(1, (int)std::lround(src->h * r)));
}
}  // namespace

const std::map<std::string, int> STATUS_ORDER = {{"online", 0}, {"idle", 1}, {"dnd", 2}, {"offline", 3}};

const Theme& theme() { return g_theme; }
std::mutex& mutex() { return g_mutex; }

std::string hex_color(Color c) { return strprintf("#%02X%02X%02X", c.r, c.g, c.b); }

static inline bool is_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
static inline uint8_t hex_val(char c) {
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
    if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
    return 0;
}

std::optional<Color> parse_color(const std::string& in) {
    std::string s = trim(in);
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 6) return std::nullopt;
    for (char c : s) if (!is_hex(c)) return std::nullopt;
    uint8_t r = (uint8_t)((hex_val(s[0]) << 4) | hex_val(s[1]));
    uint8_t g = (uint8_t)((hex_val(s[2]) << 4) | hex_val(s[3]));
    uint8_t b = (uint8_t)((hex_val(s[4]) << 4) | hex_val(s[5]));
    return Color{r, g, b};
}

double contrast(Color a, Color b) {
    // Kontrastverhältnis nach WCAG (1 … 21); ab 4,5 gut lesbar
    auto lum = [](Color c) {
        double v[3] = {c.r / 255.0, c.g / 255.0, c.b / 255.0};
        for (auto& x : v) x = x <= 0.03928 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
        return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
    };
    double la = lum(a), lb = lum(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

void set_theme(const std::string& name, const std::map<std::string, std::string>& custom) {
    ++revision;
    struct BarSync { Theme& t; ~BarSync() { t.bar = t.orange; } } bar_sync{g_theme};
    Theme& t = g_theme;
    t.style = theme::Style::FuchsLabs;
    t.orange = brand::ORANGE;
    t.head_text = brand::WHITE;
    if (name == "dunkel") {
        t.bg = brand::GRUND_D; t.card = brand::FLAECHE_D; t.line = brand::LINIE_D;
        t.accent = brand::AKTION_D; t.text = brand::TEXT_D; t.muted = brand::TEXT2_D;
        t.status = {{"online", {35, 165, 90}}, {"idle", {240, 178, 50}}, {"dnd", {242, 63, 67}}, {"offline", {128, 132, 142}}};
        t.warn = {240, 178, 50}; t.hot = {242, 63, 67}; t.down = {35, 165, 90};
    } else {
        t.bg = brand::GRUND; t.card = brand::FLAECHE; t.line = brand::LINIE;
        t.accent = brand::AKTION; t.text = brand::TEXT; t.muted = brand::TEXT2;
        t.status = {{"online", {22, 140, 72}}, {"idle", {200, 140, 0}}, {"dnd", {215, 45, 50}}, {"offline", {140, 140, 140}}};
        t.warn = {146, 92, 0}; t.hot = {215, 45, 50}; t.down = {22, 140, 72};
    }
    std::map<std::string, Color> c;
    for (auto& [k, v] : custom) {
        if (v.empty()) continue;
        if (auto col = parse_color(v)) c[k] = *col;  // ungültige Farbe: Vorlage behalten
    }
    auto get = [&](const char* k, Color def) { auto it = c.find(k); return it == c.end() ? def : it->second; };
    t.bg = get("bg", t.bg); t.card = get("card", t.card); t.orange = get("header", t.orange);
    t.accent = get("accent", t.accent); t.text = get("text", t.text); t.muted = get("muted", t.muted);
    if (c.count("bg") || c.count("muted")) t.line = mix(t.bg, t.muted, 0.2);
    if (c.count("header"))  // Kopfzeilenschrift: Navy oder Weiß, je nachdem was besser lesbar ist
        t.head_text = contrast(brand::NAVY, t.orange) >= contrast(brand::WHITE, t.orange) ? brand::NAVY : brand::WHITE;
}

size_t theme_revision() { return revision; }
void set_resolved(const theme::Resolved& r) {
    ++revision;
    Theme& t = g_theme;
    t.style = r.style;
    const theme::Palette& p = r.colors;
    const bool dark = r.base == "dunkel";
    t.bg = p.bg; t.card = p.card; t.line = p.line; t.orange = p.header; t.accent = p.accent; t.text = p.text; t.muted = p.muted;
    t.head_text = theme::readable_on(p.header);
    t.bar = r.bar;
    t.status = dark ? std::map<std::string, Color>{{"online", p.success}, {"idle", {240, 178, 50}}, {"dnd", p.danger}, {"offline", {128, 132, 142}}}
                    : std::map<std::string, Color>{{"online", p.success}, {"idle", {180, 126, 0}}, {"dnd", p.danger}, {"offline", {136, 136, 136}}};
    // Warnfarbe nach tatsächlichem Hintergrund (Kontrastdesign: schwarz, aber Basis "hell"): helle Bernsteinfarbe auf dunklem Grund
    const Color warn_light{240, 178, 50}, warn_dark{150, 95, 0};
    t.warn = (dark || contrast(warn_light, p.bg) > contrast(warn_dark, p.bg)) ? warn_light : warn_dark;
    t.hot = p.danger; t.down = p.success;
}

void apply_theme(const ojson& dp) {
    auto str = [&](const char* k, const char* def) {
        return dp.contains(k) && dp[k].is_string() ? dp[k].get<std::string>() : std::string(def);
    };
    if (dp.contains("theme_inline") && dp["theme_inline"].is_object()) {   // ungespeicherte Vorschau des Theme-Editors
        std::string err;
        if (auto t = theme::parse(dp["theme_inline"], err)) { set_resolved(theme::resolve_custom(*t)); return; }
    }
    const std::string key = str("theme", "hell");
    if (key == theme::DEFAULT_ID || key == "cupertino" || key == "fluent" || key == theme::VICE_ID || key == theme::TAKTIK_ID || key == "windows" || key.rfind("custom:", 0) == 0) {
        set_resolved(theme::resolve(key, theme::Store()));
    } else if (key == "eigen") {
        std::map<std::string, std::string> custom;
        for (const char* k : {"bg", "card", "header", "accent", "text", "muted"}) custom[k] = str((std::string("color_") + k).c_str(), "");
        set_theme(str("color_base", "hell"), custom);
    } else {
        set_theme(key);
    }
}

ojson presets_json() {
    ojson out = ojson::object();
    for (auto& [name, p] : PRESETS)
        out[name] = {{"bg", hex_color(p.bg)}, {"card", hex_color(p.card)}, {"header", hex_color(p.header)},
                     {"accent", hex_color(p.accent)}, {"text", hex_color(p.text)}, {"muted", hex_color(p.muted)}};
    return out;
}

std::string clean_text(const std::string& text) {
    std::u32string out;
    for (char32_t o : to_u32(text)) {
        if (o >= 0x1F000 || (o >= 0x2600 && o <= 0x27BF) || (o >= 0xFE00 && o <= 0xFE0F) || o == 0x200D) continue;
        out += o;
    }
    return collapse_spaces(from_u32(out));
}

std::string fmt_rate(std::optional<double> bps, const std::string& unit) {
    if (!bps) return "–";
    struct Step { const char* name; double div; };
    static const Step bytes[] = {{"B/s", 1}, {"KB/s", 1e3}, {"MB/s", 1e6}, {"GB/s", 1e9}};
    static const Step bits[] = {{"bit/s", 1}, {"kbit/s", 1e3}, {"Mbit/s", 1e6}, {"Gbit/s", 1e9}};
    const Step* steps = unit == "byte" ? bytes : bits;
    double v = unit == "byte" ? *bps : *bps * 8;
    Step st = steps[0];
    for (int i = 0; i < 4; ++i) {
        st = steps[i];
        if (v < st.div * 1000) break;
    }
    double x = v / st.div;
    if (x >= 100 || st.div == 1) return strprintf("%.0f %s", x, st.name);
    return format_num(x, 1) + " " + st.name;
}

std::vector<Box> tile_layout(int w, int h, int pages) {
    int cols = 1;
    if (w > h) cols = std::max(1, std::min({pages, 4, pyround_i((double)w / h / 1.5)}));
    int gap = cols == 1 ? 0 : std::max(2, pyround_i(h / 160.0));
    int tw = (w - gap * (cols - 1)) / cols;
    std::vector<Box> boxes;
    for (int i = 0; i < cols; ++i) boxes.push_back({i * (tw + gap), 0, i < cols - 1 ? tw : w - i * (tw + gap), h});
    return boxes;
}

Image compose(int w, int h, const std::vector<Box>& boxes, const std::vector<Image>& frames) {
    if (frames.size() == 1) return frames[0];
    Image img(w, h, g_theme.line);
    for (size_t i = 0; i < frames.size() && i < boxes.size(); ++i) paste(img, frames[i], boxes[i].x, boxes[i].y);
    return img;
}
Image compose(int w, int h, const std::vector<Box>& boxes, std::vector<Image>&& frames) {
    if (frames.size() == 1) return std::move(frames[0]);   // single tile: no 4-16 MB copy per frame
    return compose(w, h, boxes, static_cast<const std::vector<Image>&>(frames));
}

namespace {
// o[i] = per channel (a*(256-t) + b*t) >> 8 for t in 0..256 – bit-identical to the scalar packed
// lerp used below (each 16-bit lane stays <= 65280). SSE2 mixes four pixels per step.
// a == nullptr uses the constant colour c instead of a[i].
void lerp_span(const uint32_t* a, uint32_t c, const uint32_t* b, uint32_t* o, size_t n, uint32_t t) {
    const __m128i zero = _mm_setzero_si128();
    const __m128i tv = _mm_set1_epi16(short(t)), uv = _mm_set1_epi16(short(256 - t));
    const __m128i cv = _mm_set1_epi32(int(c));
    const __m128i c_lo = _mm_mullo_epi16(_mm_unpacklo_epi8(cv, zero), uv), c_hi = _mm_mullo_epi16(_mm_unpackhi_epi8(cv, zero), uv);
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        const __m128i bv = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i));
        __m128i lo = _mm_mullo_epi16(_mm_unpacklo_epi8(bv, zero), tv), hi = _mm_mullo_epi16(_mm_unpackhi_epi8(bv, zero), tv);
        if (a) {
            const __m128i av = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a + i));
            lo = _mm_add_epi16(lo, _mm_mullo_epi16(_mm_unpacklo_epi8(av, zero), uv));
            hi = _mm_add_epi16(hi, _mm_mullo_epi16(_mm_unpackhi_epi8(av, zero), uv));
        } else {
            lo = _mm_add_epi16(lo, c_lo);
            hi = _mm_add_epi16(hi, c_hi);
        }
        _mm_storeu_si128(reinterpret_cast<__m128i*>(o + i), _mm_packus_epi16(_mm_srli_epi16(lo, 8), _mm_srli_epi16(hi, 8)));
    }
    const uint32_t u = 256 - t;
    for (; i < n; ++i) {
        const uint32_t x = a ? a[i] : c, y = b[i];
        const uint32_t rb = (((x & 0x00FF00FFu) * u + (y & 0x00FF00FFu) * t) >> 8) & 0x00FF00FFu;
        const uint32_t ag = ((((x >> 8) & 0x00FF00FFu) * u + ((y >> 8) & 0x00FF00FFu) * t)) & 0xFF00FF00u;
        o[i] = rb | ag;
    }
}
}  // namespace

Color transition_shade(Color hud_bg, Color hud_text) {
    const Color black{0, 0, 0};
    if (contrast(hud_bg, black) < 3.5) return hud_bg;            // dark HUD: power down into its own background
    return contrast(hud_text, black) < 3.5 ? mix(hud_text, black, .35) : Color{8, 12, 22};
}

Image page_transition(const Image& from, const Image& to, double progress, PageTransition style, int direction,
                      Color accent, Color accent2, Color shade) {
    if (from.w != to.w || from.h != to.h || to.empty()) return to;
    if (progress <= 0) return from;
    if (progress >= 1) return to;
    const double p = progress;
    const size_t w = size_t(to.w);
    Image out;
    out.w = to.w; out.h = to.h; out.px.resize(to.px.size());
    if (style == PageTransition::Slide) {
        const double eased = p < .5 ? 4 * p * p * p : 1 - std::pow(-2 * p + 2, 3) / 2;   // ease-in-out cubic
        const size_t d = std::min(w, size_t(std::lround(eased * to.w)));
        for (int y = 0; y < to.h; ++y) {
            const uint32_t* a = &from.px[size_t(y) * w];
            const uint32_t* b = &to.px[size_t(y) * w];
            uint32_t* o = &out.px[size_t(y) * w];
            if (direction >= 0) { std::copy(a + d, a + w, o); std::copy(b, b + d, o + (w - d)); }
            else { std::copy(b + (w - d), b + w, o); std::copy(a, a + (w - d), o + d); }
        }
        return out;
    }
    const auto lerp = [](uint32_t x, uint32_t y, uint32_t t) {   // t 0..256 towards y
        const uint32_t u = 256 - t;
        const uint32_t rb = (((x & 0x00FF00FFu) * u + (y & 0x00FF00FFu) * t) >> 8) & 0x00FF00FFu;
        const uint32_t ag = ((((x >> 8) & 0x00FF00FFu) * u + ((y >> 8) & 0x00FF00FFu) * t)) & 0xFF00FF00u;
        return rb | ag;
    };
    if (style == PageTransition::Fade) {
        const double eased = p < .5 ? 4 * p * p * p : 1 - std::pow(-2 * p + 2, 3) / 2;
        const uint32_t t = uint32_t(std::lround(eased * 256));
        lerp_span(from.px.data(), 0, to.px.data(), out.px.data(), to.px.size(), t);
        return out;
    }
    // HUD scan in the Hardware-HUD look: the outgoing page powers down behind a grid of scan rows,
    // a neon scan beam with ruler ticks and corner brackets sweeps across, circuit traces pulse
    // out of the beam into the incoming page and leave a short afterglow. The beam accelerates
    // in and settles out (ease-in-out quint) like the HUD sweep. Work is row based: plain copy on
    // the new side, one blend per pixel on the old side, per-pixel effects only near the beam.
    const int W = to.w, H = to.h;
    const double eased = p < .5 ? 16 * p * p * p * p * p : 1 - std::pow(-2 * p + 2, 5) / 2;
    const double scan = direction >= 0 ? (1 - eased) * W : eased * W;   // x of the scan beam
    const int line = std::clamp(int(std::lround(scan)), 0, W);
    const int back = direction >= 0 ? 1 : -1;            // +x points from the beam into the new page
    const auto argb = [](Color c) { return 0xFF000000u | uint32_t(c.r) << 16 | uint32_t(c.g) << 8 | c.b; };
    const uint32_t a1 = argb(accent), a2 = argb(accent2), sh = argb(shade);
    const uint32_t core = lerp(a1, 0xFFFFFFFFu, 90);   // hot core that still reads as the accent colour
    const double unit = std::max(1.0, std::min(W / 480.0, H / 320.0));   // HUD scale
    const int glow = std::max(5, int(std::lround(W * .012)));             // half width of the beam glow
    const int trail = std::max(28, int(std::lround(W * .11)));            // afterglow on the new page
    // Old page dims towards the HUD shade; strongest in the middle of the sweep, never fully dark.
    const uint32_t dim = uint32_t(std::lround(256 * (1 - .46 * std::min(1.0, eased * 1.8))));
    const uint32_t dim_scan = dim * 7 / 10;
    const int grid = std::max(16, int(std::lround(24 * unit)));
    const int x0 = std::max(0, line - trail - glow - 2), x1 = std::min(W, line + trail + glow + 2);
    // Per-column weights of the beam band (computed once per frame).
    std::vector<uint16_t> glow_w(size_t(x1 - x0)), after_w(size_t(x1 - x0));
    for (int x = x0; x < x1; ++x) {
        const double d = (x + .5 - scan) * back;          // >0: new page side
        const double ad = std::abs(d);
        double g = ad < glow ? (1 - ad / glow) : 0; g *= g;
        glow_w[size_t(x - x0)] = uint16_t(std::lround(256 * g));
        const double t = d > 0 && d < trail ? 1 - d / trail : 0;
        after_w[size_t(x - x0)] = uint16_t(std::lround(72 * t * t * (1 - .5 * eased)));
    }
    // Ruler ticks ahead of the beam (minor every tick_every rows, major every fourth).
    const int tick_every = std::max(12, int(std::lround(18 * unit)));
    const int tick_minor = std::max(4, int(std::lround(7 * unit))), tick_major = tick_minor * 2 + 2;
    // Corner brackets on the beam, a rail behind it and circuit traces into the new page.
    const int br_len = std::max(10, int(std::lround(26 * unit))), br_th = std::max(2, int(std::lround(2 * unit)));
    const int br_pad = std::max(3, int(std::lround(6 * unit)));
    const int rail = line + back * std::max(4, glow * 2);
    constexpr int TRACES = 6;
    int trace_y[TRACES], trace_len[TRACES];
    double trace_head[TRACES];
    for (int i = 0; i < TRACES; ++i) {
        const double jitter = std::sin(i * 12.9898) * .5 + .5;
        trace_y[i] = int(H * (i + .35 + .3 * jitter) / TRACES);
        // Traces grow out of the beam and retract in the last third so the new page lands clean.
        trace_len[i] = int(trail * (1.1 + 1.6 * jitter) * std::min({1.0, p * 4, (1 - p) * 3}));
        trace_head[i] = std::fmod(p * (2.2 + 1.3 * jitter) + jitter, 1.0);   // pulse position 0..1 along the trace
    }
    const int trace_th = std::max(2, int(std::lround(1.4 * unit)));
    const int head_len = std::max(4, int(std::lround(9 * unit)));
    for (int y = 0; y < H; ++y) {
        const uint32_t* a = &from.px[size_t(y) * w];
        const uint32_t* b = &to.px[size_t(y) * w];
        uint32_t* o = &out.px[size_t(y) * w];
        // 1) New page side: straight copy.  2) Old page side: powered down HUD grid.
        const int new_lo = direction >= 0 ? line : 0, new_hi = direction >= 0 ? W : line;
        const int old_lo = direction >= 0 ? 0 : line, old_hi = direction >= 0 ? line : W;
        if (new_hi > new_lo) std::memcpy(o + new_lo, b + new_lo, size_t(new_hi - new_lo) * 4);
        const bool grid_row = y % grid == 0;
        const uint32_t row_dim = (y % 3 == 0) ? dim_scan : dim;
        if (grid_row) for (int x = old_lo; x < old_hi; ++x) o[x] = lerp(lerp(sh, a[x], row_dim), a1, 40);
        else {
            if (old_hi > old_lo) lerp_span(nullptr, sh, a + old_lo, o + old_lo, size_t(old_hi - old_lo), row_dim);
            const int gx0 = old_lo + (grid - old_lo % grid) % grid;
            for (int x = gx0; x < old_hi; x += grid) o[x] = lerp(o[x], a1, 34);
        }
        // 3) Beam band: afterglow on the new side, neon glow and white-hot core.
        for (int x = x0; x < x1; ++x) {
            uint32_t px = o[x];
            const uint32_t aw = after_w[size_t(x - x0)], gw = glow_w[size_t(x - x0)];
            if (aw) px = lerp(px, (y & 1) ? a1 : a2, aw);
            if (gw) px = lerp(px, a1, gw);
            o[x] = px;
        }
        for (int x = std::max(0, line - 1); x < std::min(W, line + 1); ++x) o[x] = core;
        if (rail >= 0 && rail < W && (y >> 2) % 3 != 2) o[rail] = lerp(o[rail], a2, 190);   // dashed rail
        // 4) Ruler ticks on the old side of the beam.
        if (y % tick_every < 2) {
            const int len = (y / tick_every) % 4 == 0 ? tick_major : tick_minor;
            for (int k = glow / 2; k < glow / 2 + len; ++k) {
                const int x = line - back * k;
                if (x >= 0 && x < W) o[x] = lerp(o[x], a2, 220);
            }
        }
        // 5) Corner brackets at the top and bottom of the beam.
        const bool top = y >= br_pad && y < br_pad + br_th, bottom = y >= H - br_pad - br_th && y < H - br_pad;
        const bool stem = (y >= br_pad && y < br_pad + br_len) || (y >= H - br_pad - br_len && y < H - br_pad);
        if (top || bottom)
            for (int k = 0; k < br_len; ++k) { const int x = line - back * (glow + k); if (x >= 0 && x < W) o[x] = lerp(o[x], a2, 235); }
        else if (stem)
            for (int k = 0; k < br_th; ++k) { const int x = line - back * (glow + br_len - 1 - k); if (x >= 0 && x < W) o[x] = lerp(o[x], a2, 235); }
        // 6) Circuit traces with travelling pulses on the new side.
        for (int i = 0; i < TRACES; ++i) {
            if (y < trace_y[i] || y >= trace_y[i] + trace_th || trace_len[i] <= 0) continue;
            const int start = line + back * glow, len = trace_len[i];
            const int head = int(trace_head[i] * len);
            for (int k = 0; k < len; ++k) {
                const int x = start + back * k;
                if (x < 0 || x >= W) break;
                const double fade = 1 - double(k) / len;
                uint32_t px = lerp(o[x], a1, uint32_t(40 + 170 * fade));
                if (k >= head && k < head + head_len) px = lerp(px, core, 240);
                o[x] = px;
            }
            const int node = start + back * len;   // end node
            for (int k = -trace_th - 1; k <= trace_th + 1; ++k) { const int x = node + k; if (x >= 0 && x < W) o[x] = lerp(o[x], a2, 220); }
        }
    }
    return out;
}
float scale_for(int w, int h) {
    return w >= h ? std::min(w / 480.f, h / 320.f) : std::min(w / 320.f, h / 480.f);
}

std::string ago(std::optional<std::time_t> d, std::time_t now) {
    if (!d) return "";
    if (!now) now = std::time(nullptr);
    long long mins = (long long)std::floor((double)(now - *d) / 60.0);
    if (mins < 1) return "gerade eben";
    if (mins < 60) return strprintf("vor %lld min", mins);
    if (mins < 48 * 60) return strprintf("vor %lld h", mins / 60);
    return strprintf("vor %lld Tagen", mins / 1440);
}

// ---------- Grundseite (Discord/Freunde) ----------
Renderer::Renderer(int w_, int h_, std::string title_, float forced_scale) : W(w_), H(h_), title(std::move(title_)) {
    s = forced_scale > 0 ? forced_scale : scale_for(W, H);
    if (s == 1) { w = (float)W; h = (float)H; }
    else { w = (float)pyround_i(W / s); h = (float)pyround_i(H / s); }
    f_title = font(17, true);
    if (g_theme.style == theme::Style::Vice) { f_title = font(21, false); f_title.family = L"Bangers"; }   // eingebettete Comic-Schrift
    f_small = font(12);
    f_name = font(16, true);
    f_act = font(13);
    f_big = font(18, true);
}

Font Renderer::font(int size, bool bold) const { Font result{(float)std::max(6, pyround_i(size * s)), bold};
    if (g_theme.style != theme::Style::FuchsLabs && g_theme.style != theme::Style::Taktik) result.family = g_theme.style == theme::Style::Material ? L"Roboto" : g_theme.style == theme::Style::Fluent ? L"Segoe UI Variable" : L"Segoe UI";
    return result; }

int Renderer::rows_per_page() const { return std::max(1, ((int)h - HEADER_H - FOOTER_H) / row_height()); }

int Renderer::row_at(int w_px, int h_px, int y_px) {
    float sc = scale_for(w_px, h_px);
    float lh = sc == 1 ? (float)h_px : (float)pyround_i(h_px / sc);
    float ly = y_px / sc, top = HEADER_H + 2;
    int per = std::max(1, ((int)lh - HEADER_H - FOOTER_H) / row_height());
    if (ly < top || ly >= lh - FOOTER_H || ly >= top + per * row_height()) return -1;
    return (int)((ly - top) / row_height());
}

int Renderer::pages(size_t items) const {
    int per = rows_per_page();
    return std::max(1, (int)((items + per - 1) / per));
}

std::string Renderer::fit(Canvas& d, const std::string& text, const Font& f, float max_w) {
    std::string t = tr(clean_text(text));
    if (d.textlength(t, f) <= max_w) return t;
    std::u32string u = to_u32(t);
    // längster Anfang, der mit "…" passt (Breite wächst mit der Länge, deshalb Halbierungssuche)
    size_t lo = 0, hi = u.size();
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        if (d.textlength(from_u32(u.substr(0, mid)) + "…", f) <= max_w) lo = mid;
        else hi = mid - 1;
    }
    return from_u32(u.substr(0, lo)) + "…";
}

void Renderer::message(Canvas& d, const std::string& text) {
    // Mehrzeilige, zentrierte Hinweis- oder Fehlermeldung (bis zu 4 Zeilen)
    auto words = split(clean_text(tr(text)), " ");
    std::vector<std::string> lines;
    std::string cur;
    for (auto& wd : words) {
        if (wd.empty()) continue;
        std::string test = trim(cur + " " + wd);
        if (d.textlength(test, f_big) <= w - 40) cur = test;
        else { lines.push_back(cur); cur = wd; }
    }
    lines.push_back(cur);
    if (lines.size() > 4) lines.resize(4);
    float y = h / 2 - (lines.size() - 1) * 14.f;
    for (auto& ln : lines) {
        d.text(w / 2, y, ln, f_big, g_theme.muted, "mm");
        y += 28;
    }
}

Image Renderer::welcome(const std::string& wtitle, const std::string& text) {
    const Theme& t = g_theme;
    Canvas d(W, H, s, t.bg);
    int band = (int)(h * 0.42);
    d.rectangle(0, 0, w, (float)band, t.orange);
    int fw = (int)(band * 0.62);
    Font f_mark = font(30, true);
    d.text(w / 2 + fw / 2.f + 4, band / 2.f, "FuchsLabs", f_mark, t.head_text, "mm");
    float tw = d.textlength("FuchsLabs", f_mark);
    d.fox((float)(int)(w / 2 - tw / 2 - fw / 2.f - 4), (float)((band - fw) / 2), pyround_i(fw * s), false);
    auto words = split(clean_text(tr(text)), " ");
    std::vector<std::string> lines;
    std::string cur;
    for (auto& wd : words) {
        if (wd.empty()) continue;
        std::string test = trim(cur + " " + wd);
        if (d.textlength(test, f_act) <= w - 40) cur = test;
        else { lines.push_back(cur); cur = wd; }
    }
    lines.push_back(cur);
    if (lines.size() > 4) lines.resize(4);
    float y = band + (h - band) / 2 - lines.size() * 10.f - 4;
    d.text(w / 2, y, wtitle, f_big, t.text, "mm");
    for (size_t i = 0; i < lines.size(); ++i) d.text(w / 2, y + 30 + i * 20.f, lines[i], f_act, t.muted, "mm");
    return d.finish();
}

// Vice Sunset: Dämmerungs-Verlauf (Rosé -> Pfirsich -> Sand), gestreifte Sonne, Palmen-Silhouetten. Eigene Formen, keine fremden Marken.
static void vice_header_scene(Canvas& d, float w, float h) {
    const auto mix = [](Color a, Color b, float k) { return Color{uint8_t(a.r + (b.r - a.r) * k + .5f), uint8_t(a.g + (b.g - a.g) * k + .5f), uint8_t(a.b + (b.b - a.b) * k + .5f)}; };
    const Color pink{232, 121, 159}, peach{240, 164, 124}, sand{243, 217, 164}, ink{43, 21, 66};
    const int strips = std::max(1, int(w) / 4);
    for (int i = 0; i < strips; ++i) {   // waagerechter Verlauf in 4-px-Streifen
        const float k = float(i) / float(std::max(1, strips - 1));
        d.rectangle(float(i * 4), 0, float(i * 4 + 4), h, k < .6f ? mix(pink, peach, k / .6f) : mix(peach, sand, (k - .6f) / .4f));
    }
    // Sonne: nur der Teil oberhalb der Horizontlinie (h - 2); nichts darunter, auch nicht in den Inhalt unter der Leiste.
    const float cx = w * .55f, cy = h - 2.f, r = h * .62f;
    const Color sun{255, 226, 140}, band = mix(peach, pink, .5f);
    const auto half_at = [&](float y) { const float dy = cy - y; return std::sqrt(std::max(0.f, r * r - dy * dy)); };
    for (float y = cy - r; y < cy; y += 1.f) {   // Halbscheibe in 1-px-Zeilen
        const float hw = half_at(y + .5f);
        if (hw > 0) d.rectangle(cx - hw, y, cx + hw, std::min(y + 1.f, cy), sun);
    }
    for (int i = 0; i < 4; ++i) {   // Streifen, an der Scheibe beschnitten
        const float y0 = cy - r * .55f + i * r * .22f, y1 = std::min(y0 + 1.5f + i * .8f, cy);
        if (y0 >= cy) continue;
        const float hw = half_at(y0 + .5f * (y1 - y0));
        if (hw > 0) d.rectangle(cx - hw, y0, cx + hw, y1, band);
    }
    const auto palm = [&](float x, float sc) {   // Stamm + drei Wedel
        d.line({{x, h}, {x + 1.5f * sc, h - 11 * sc}, {x + 1.f * sc, h - 18 * sc}}, ink, std::max(1.f, 1.6f * sc));
        const float tx = x + 1.f * sc, ty = h - 18 * sc;
        d.line({{tx, ty}, {tx - 9 * sc, ty + 1 * sc}, {tx - 14 * sc, ty + 6 * sc}}, ink, 1.6f);
        d.line({{tx, ty}, {tx + 9 * sc, ty + 1 * sc}, {tx + 14 * sc, ty + 6 * sc}}, ink, 1.6f);
        d.line({{tx, ty}, {tx - 5 * sc, ty - 6 * sc}, {tx - 9 * sc, ty - 5 * sc}}, ink, 1.6f);
        d.line({{tx, ty}, {tx + 5 * sc, ty - 6 * sc}, {tx + 9 * sc, ty - 5 * sc}}, ink, 1.6f);
    };
    palm(w * .38f, .9f); palm(w * .72f, 1.f); palm(w * .8f, .7f);
    d.rectangle(0, h - 2, w, h - 1, ink);
}

void Renderer::header(Canvas& d, std::time_t now, const std::string& info) {
    header_clock(d, clock_hhmm(now ? now : std::time(nullptr)), info);
}

void Renderer::header_clock(Canvas& d, const std::string& clock, const std::string& info) {
    // Orange Kopfzeile mit Creme-Fuchs; Schrift in Navy (bzw. Weiß bei dunkler eigener Kopfzeilenfarbe)
    const Theme& t = g_theme;
    const bool vice = t.style == theme::Style::Vice;
    const bool taktik = t.style == theme::Style::Taktik;
    if (taktik) {
        const int head_h = std::clamp(pyround_i(HEADER_H * s), 1, H);
        if (head_h < H) d.image(*taktik_scene_background(W, H - head_h), 0, (float)HEADER_H);
        d.image(*taktik_scene_header(W, head_h), 0, 0);
    }
    if (!taktik) d.rectangle(0, 0, w, HEADER_H - 1, t.style == theme::Style::FuchsLabs ? t.orange : t.bg);
    if (vice) vice_header_scene(d, w, HEADER_H - 1);
    if (t.style != theme::Style::FuchsLabs && !vice && !taktik) d.line({{8, HEADER_H - 1}, {w - 8, HEADER_H - 1}}, t.line, 1);
    const Color vink{43, 21, 66};
    float x = t.style == theme::Style::FuchsLabs ? 8.f : theme::design(t.style).spacing;
    d.fox(x, (float)((HEADER_H - ICON) / 2), pyround_i(ICON * s), false);
    x += ICON + 6;
    const float clock_w = d.textlength(clock, f_title);
    if (taktik) d.rounded_rectangle(w - 8 - clock_w - 12, 5, w - 4, HEADER_H - 5, 2, t.bg);
    d.text(w - 8, HEADER_H / 2, clock, f_title, taktik ? t.accent : vice ? vink : t.style == theme::Style::FuchsLabs ? t.head_text : t.muted, "rm");
    float cx = w - 8 - clock_w - 12;
    const float info_w = info.empty() ? 0 : d.textlength(tr(info), f_small);
    if (taktik && info_w > 0) d.rounded_rectangle(cx - info_w - 5, 8, cx + 4, 26, 2, t.bg);
    float title_width = cx - x - (info.empty() ? 0 : info_w + 10);
    d.text(x, HEADER_H / 2, fit(d, tr(title), f_title, std::max(0.f, title_width)), f_title, taktik ? Color{255,255,255} : vice ? vink : t.style == theme::Style::FuchsLabs ? t.head_text : t.text, "lm");
    d.text(cx, HEADER_H / 2, info, f_small, taktik ? Color{238,243,244} : vice ? vink : t.style == theme::Style::FuchsLabs ? t.head_text : t.muted, "rm");
}

void Renderer::footer(Canvas& d, const std::string& left) {
    const Theme& t = g_theme;
    float fy = h - FOOTER_H;
    d.line({{0, fy}, {w, fy}}, t.line, 1);
    if (!left.empty()) d.text(8, fy + FOOTER_H / 2, left, f_small, t.muted, "lm");
    d.text(w - 8, fy + FOOTER_H / 2, "FuchsLabs", f_small, t.accent, "rm");
}

std::vector<Friend> sort_friends(std::vector<Friend> friends) {
    std::stable_sort(friends.begin(), friends.end(), [](const Friend& a, const Friend& b) {
        auto oa = STATUS_ORDER.count(a.status) ? STATUS_ORDER.at(a.status) : 9;
        auto ob = STATUS_ORDER.count(b.status) ? STATUS_ORDER.at(b.status) : 9;
        if (oa != ob) return oa < ob;
        return casefold(a.name) < casefold(b.name);
    });
    return friends;
}

std::vector<plugins::zones::PlacedBlock> Renderer::friend_layout() const {
    // Wie Renderer::row_at: dieselbe Kopfkante, Zeilenhöhe und Zeilenzahl.
    float body_top = HEADER_H + 2;
    std::vector<plugins::zones::PlacedBlock> rows;
    for (int i = 0; i < rows_per_page(); ++i)
        rows.push_back({"freunde.zeile." + std::to_string(i), "freunde",
                        {0, body_top + i * row_height(), w, (float)row_height()},
                        plugins::zones::Density::regular});
    return rows;
}

class Renderer::FriendRowBlock : public plugins::zones::Block {
public:
    FriendRowBlock(Renderer& renderer, const Friend& f, int index)
        : renderer_(renderer), friend_(f), id_("freunde.zeile." + std::to_string(index)) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        return {renderer_.h > renderer_.w ? 320.f : 480.f, (float)row_height()};
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override;
    void draw_arranged(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density density) const;
private:
    float badges(Canvas& d, const std::vector<std::string>& platforms, float right, float cy) const;
    void avatar(Canvas& d, const Friend& f, float x, float y, bool faded) const;
    Renderer& renderer_;
    const Friend& friend_;
    std::string id_;
};

class Renderer::FriendHintBlock : public plugins::zones::Block {
public:
    FriendHintBlock(Renderer& renderer, const std::string& text) : renderer_(renderer), text_(text) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 480.f : 320.f};
    }
    void draw(Canvas& d, const plugins::zones::Rect&, plugins::zones::Density) const override {
        renderer_.message(d, text_);
    }
private:
    Renderer& renderer_;
    std::string text_;
    std::string id_ = "freunde.hinweis";
};

Image Renderer::render_friends(std::vector<Friend> friends, int page, bool connected, const std::string& msg,
                               std::time_t now) {
    const Theme& t = g_theme;
    friends = sort_friends(std::move(friends));
    int online = (int)std::count_if(friends.begin(), friends.end(), [](auto& f) { return f.status != "offline"; });
    int n = pages(friends.size());
    page = ((page % n) + n) % n;
    std::vector<FriendRowBlock> rows;
    std::vector<Platzierung> blocks;
    FriendHintBlock hint(*this, !connected ? (msg.empty() ? "Keine Verbindung zu Discord …" : msg)
                                         : "Gerade ist niemand online");
    if (!connected || friends.empty()) {
        // message behält seine bisherige mehrzeilige Zentrierung auf der Vollfläche.
        blocks.push_back({&hint, {hint.id(), "freunde", {0, 0, w, h}, plugins::zones::Density::regular}});
    } else {
        int per = rows_per_page();
        const auto areas = friend_layout();
        rows.reserve(per);
        for (int i = 0; i < per && page * per + i < (int)friends.size(); ++i) {
            rows.emplace_back(*this, friends[page * per + i], i);
            blocks.push_back({&rows.back(), areas[i]});
        }
    }
    const std::string left = n > 1 ? strprintf("Seite %d/%d", page + 1, n) : "";
    const std::string info = std::to_string(online) + " online";
    return draw_framed({W, H, s, t.bg, [this, now, &info](Canvas& d) { header(d, now, info); },
                        [this, &left](Canvas& d) { footer(d, left); }}, blocks);
}

float Renderer::FriendRowBlock::badges(Canvas& d, const std::vector<std::string>& platforms, float right, float cy) const {
    // Kleine Plattform-Marken (D/S/X/P) rechts oben in der Zeile; Rückgabe: belegte Breite
    static const std::map<std::string, std::pair<std::string, Color>> BADGE = {
        {"discord", {"D", {88, 101, 242}}}, {"steam", {"S", {35, 98, 148}}}, {"xbox", {"X", {16, 124, 16}}},
        {"psn", {"P", {0, 67, 156}}}};
    float x = right;
    for (auto it = platforms.rbegin(); it != platforms.rend(); ++it) {
        auto b = BADGE.count(*it) ? BADGE.at(*it) : std::make_pair(std::string("?"), g_theme.muted);
        d.rounded_rectangle(x - 16, cy - 8, x, cy + 8, 4, b.second);
        d.text(x - 8, cy, b.first, renderer_.f_small, brand::WHITE, "mm");
        x -= 20;
    }
    return right - x + 8;
}

void Renderer::FriendRowBlock::avatar(Canvas& d, const Friend& f, float x, float y, bool faded) const {
    // offline: wie Version 1.x stark ausgeblendet (45 % Deckkraft zweimal überlagert ≈ 20 %)
    const Theme& t = g_theme;
    float op = faded ? 0.45f * 0.45f : 1.f;
    int size = pyround_i(AVATAR * renderer_.s);
    if (f.avatar && !f.avatar->empty()) {
        d.round_image(scaled(f.avatar, size, size), x, y, size, op);   // pre-scaled: round_image then only copies
        return;
    }
    // Platzhalter: Initiale auf Orange
    float px = std::nearbyint(x * renderer_.s), py = std::nearbyint(y * renderer_.s);
    d.ellipse(px / renderer_.s, py / renderer_.s, (px + size - 1) / renderer_.s, (py + size - 1) / renderer_.s, faded ? mix(t.bg, t.orange, op) : t.orange);
    std::wstring wn = widen(f.name.empty() ? "?" : f.name);
    std::wstring ch = wn.substr(0, (wn.size() > 1 && IS_HIGH_SURROGATE(wn[0])) ? 2 : 1);
    CharUpperBuffW(ch.data(), (DWORD)ch.size());
    Font fi{(float)(int)(size * 0.55), true};
    d.text((px + size / 2.f) / renderer_.s, (py + size / 2.f) / renderer_.s, narrow(ch), fi, faded ? mix(t.bg, t.head_text, op) : t.head_text,
           "mm");
}

void Renderer::FriendRowBlock::draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const {
    const auto& f = friend_;
    float y = area.y;
    const Theme& t = g_theme;
    float ax = 10, ay = y + (row_height() - AVATAR) / 2;
    const float l1 = y + row_height() / 2.f - 9, l2 = l1 + 18;   // zwei Zeilen vertikal zentriert (44: 13/31)
    avatar(d, f, ax, ay, f.status == "offline");
    // Statuspunkt unten rechts am Avatar, wie in Discord
    float r = 6, cx = ax + AVATAR - 4, cy = ay + AVATAR - 4;
    d.ellipse(cx - r - 2, cy - r - 2, cx + r + 2, cy + r + 2, t.bg);
    Color col = t.status.count(f.status) ? t.status.at(f.status) : t.status.at("offline");
    if (f.mobile && f.status != "offline") {  // Handy-Symbol statt Punkt
        d.rounded_rectangle(cx - 4, cy - r, cx + 4, cy + r, 2, col);
        d.rectangle(cx - 2, cy - r + 2, cx + 2, cy + r - 4, t.bg);
    } else {
        d.ellipse(cx - r, cy - r, cx + r, cy + r, col);
        if (f.status == "idle") d.ellipse(cx - r - 1, cy - r - 1, cx + 1, cy + 1, t.bg);
        else if (f.status == "dnd") d.rectangle(cx - 4, cy - 1, cx + 4, cy + 1, t.bg);
        else if (f.status == "offline") d.ellipse(cx - 3, cy - 3, cx + 3, cy + 3, t.bg);
    }
    float tx = ax + AVATAR + 12;
    float max_w = renderer_.w - tx - 10;
    if (f.platforms.size() > 1 || (f.platforms.size() == 1 && f.platforms[0] != "discord"))
        max_w -= badges(d, f.platforms, renderer_.w - 10, l1);
    Color name_col = f.status != "offline" ? t.text : t.muted;
    std::string line2 = !f.activity.empty() ? f.activity : (STATUS_LABEL.count(f.status) ? STATUS_LABEL.at(f.status) : "");
    if (!line2.empty()) {
        d.text(tx, l1, renderer_.fit(d, f.name, renderer_.f_name, max_w), renderer_.f_name, name_col, "lm");
        Color act_col = starts_with_any(f.activity, {"Spielt", "Streamt"}) ? t.accent : t.muted;
        d.text(tx, l2, renderer_.fit(d, line2, renderer_.f_act, max_w), renderer_.f_act, act_col, "lm");
    } else {
        d.text(tx, y + row_height() / 2, renderer_.fit(d, f.name, renderer_.f_name, max_w), renderer_.f_name, name_col, "lm");
    }
    d.line({{tx, y + row_height() - 1}, {renderer_.w - 10, y + row_height() - 1}}, t.line, 1);
}

void Renderer::FriendRowBlock::draw_arranged(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density density) const {
    const auto& f = friend_;
    float x=area.x, y=area.y;
    const Theme& t = g_theme;
    float ax=x+10, ay=y+(area.height-AVATAR)/2;
    const float l1 = y + area.height / 2.f - 9, l2 = l1 + 18;   // zwei Zeilen vertikal zentriert (44: 13/31)
    // Kompakt in schmalen Zonen: Statusfarbe, Name und Aktivität ohne Avatar.
    if(density==plugins::zones::Density::compact && area.width<240) {
        const Color status=g_theme.status.count(f.status)?g_theme.status.at(f.status):g_theme.status.at("offline");
        d.ellipse(x+8,y+8,x+16,y+16,status);
        d.text(x+22,y+13,renderer_.fit(d,f.name,renderer_.f_name,area.width-30),renderer_.f_name,t.text,"lm");
        const auto detail=f.activity.empty()?(STATUS_LABEL.count(f.status)?STATUS_LABEL.at(f.status):f.status):f.activity;
        d.text(x+8,y+31,renderer_.fit(d,detail,renderer_.f_act,area.width-16),renderer_.f_act,t.muted,"lm");
        d.line({{x+8,y+area.height-1},{x+area.width-8,y+area.height-1}},t.line,1);
        return;
    }
    avatar(d, f, ax, ay, f.status == "offline");
    // Statuspunkt unten rechts am Avatar, wie in Discord
    float r = 6, cx = ax + AVATAR - 4, cy = ay + AVATAR - 4;
    d.ellipse(cx - r - 2, cy - r - 2, cx + r + 2, cy + r + 2, t.bg);
    Color col = t.status.count(f.status) ? t.status.at(f.status) : t.status.at("offline");
    if (f.mobile && f.status != "offline") {  // Handy-Symbol statt Punkt
        d.rounded_rectangle(cx - 4, cy - r, cx + 4, cy + r, 2, col);
        d.rectangle(cx - 2, cy - r + 2, cx + 2, cy + r - 4, t.bg);
    } else {
        d.ellipse(cx - r, cy - r, cx + r, cy + r, col);
        if (f.status == "idle") d.ellipse(cx - r - 1, cy - r - 1, cx + 1, cy + 1, t.bg);
        else if (f.status == "dnd") d.rectangle(cx - 4, cy - 1, cx + 4, cy + 1, t.bg);
        else if (f.status == "offline") d.ellipse(cx - 3, cy - 3, cx + 3, cy + 3, t.bg);
    }
    float tx = ax + AVATAR + 12;
    float max_w = x+area.width-tx-10;
    if (f.platforms.size() > 1 || (f.platforms.size() == 1 && f.platforms[0] != "discord"))
        max_w -= badges(d, f.platforms, x+area.width-10, l1);
    Color name_col = f.status != "offline" ? t.text : t.muted;
    std::string line2 = !f.activity.empty() ? f.activity : (STATUS_LABEL.count(f.status) ? STATUS_LABEL.at(f.status) : "");
    if (!line2.empty()) {
        d.text(tx, l1, renderer_.fit(d, f.name, renderer_.f_name, max_w), renderer_.f_name, name_col, "lm");
        Color act_col = starts_with_any(f.activity, {"Spielt", "Streamt"}) ? t.accent : t.muted;
        d.text(tx, l2, renderer_.fit(d, line2, renderer_.f_act, max_w), renderer_.f_act, act_col, "lm");
    } else {
        d.text(tx, y + area.height / 2, renderer_.fit(d, f.name, renderer_.f_name, max_w), renderer_.f_name, name_col, "lm");
    }
    d.line({{tx, y + area.height - 1}, {x+area.width-10, y + area.height - 1}}, t.line, 1);
}

// Rasterweg ausschließlich nach einer echten Änderung; Standard bleibt oben unverändert.
plugins::zones::Plan Renderer::friend_arrangement(const builtin::Overlay& overlay) const {
    const auto& model=h>w?overlay.portrait.value_or(overlay.model):overlay.model;
    const auto layout=plugins::edit::geometry(model);
    if(!layout) return {};
    return builtin::tile_plan(plugins::zones::plan({8,HEADER_H+2,w-16,h-FOOTER_H-HEADER_H-2},*layout,
                               builtin::inputs(*builtin::find("friends"),model),6),overlay);
}
bool Renderer::uses_friends_arrangement(const builtin::Overlay& overlay) const {
    return !builtin::is_standard(*builtin::find("friends"),h>w?overlay.portrait.value_or(overlay.model):overlay.model,h>w);
}
int Renderer::friend_arranged_rows(const builtin::Overlay& overlay) const {
    if(!uses_friends_arrangement(overlay)) return rows_per_page();
    for(const auto& b:friend_arrangement(overlay).blocks) if(b.id=="freunde.liste" && b.visible())
        return std::clamp(int(b.area.height/(*b.density==plugins::zones::Density::compact?44.f:66.f)),1,rows_per_page());
    return 0;
}
int Renderer::friend_pages(size_t items,const builtin::Overlay& overlay) const {
    const int per=friend_arranged_rows(overlay);
    return per?std::max(1,int((items+per-1)/per)):1;
}
class Renderer::FriendListBlock : public plugins::zones::Block {
public:
    FriendListBlock(Renderer& r,const std::vector<Friend>& friends,int page,int per,std::time_t now)
        :r_(r),friends_(friends),page_(page),per_(per),now_(now) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("friends")->blocks.front().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density density) const override {
        const size_t start=size_t(page_)*per_,count=start<friends_.size()?std::min(size_t(per_),friends_.size()-start):0;
        for(size_t i=0;i<count;++i) {
            const float top=area.y+std::floor(area.height*i/per_);
            const float bottom=area.y+std::floor(area.height*(i+1)/per_);
            FriendRowBlock row(r_,friends_[start+i],int(i));
            row.draw_arranged(d,{area.x,top,area.width,bottom-top},density);
        }
    }
private:
    Renderer& r_;const std::vector<Friend>& friends_;int page_,per_;std::time_t now_;
    std::string id_="freunde.liste";
};
class Renderer::FriendArrangedHintBlock : public plugins::zones::Block {
public:
    FriendArrangedHintBlock(Renderer& r,const char* text):r_(r),text_(text) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("friends")->blocks.back().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density) const override {
        d.text(area.x+area.width/2,area.y+area.height/2,r_.fit(d,text_,r_.f_act,area.width-8),r_.f_act,g_theme.muted,"mm");
    }
private:
    Renderer& r_;const char* text_;std::string id_="freunde.hinweis";
};
BuiltinDrawOut Renderer::render_friends_arranged(std::vector<Friend> friends,bool connected,const std::string& message,
                                           const builtin::Overlay& overlay,int page,std::time_t now) {
    const auto& c=*builtin::find("friends");
    if(!builtin::validate(c,overlay).empty() || !uses_friends_arrangement(overlay)) return {render_friends(friends,page,connected,message,now),{}};
    friends=sort_friends(std::move(friends));
    const auto plan=friend_arrangement(overlay);
    const int per=friend_arranged_rows(overlay),count=friend_pages(friends.size(),overlay);
    page=std::clamp(page,0,count-1);
    FriendListBlock list(*this,friends,page,per,now);
    FriendArrangedHintBlock hint(*this,!connected?(message.empty()?"Keine Verbindung zu Discord …":message.c_str()):"Gerade ist niemand online");
    const bool ready=connected && !friends.empty();
    std::vector<Platzierung> blocks;
    for(const auto& b:plan.blocks) if((ready && b.id==list.id()) || (!ready && b.id==hint.id())) blocks.push_back({ready?static_cast<const plugins::zones::Block*>(&list):&hint,b});
    const auto foot=count>1 && ready?"Seite "+std::to_string(page+1)+"/"+std::to_string(count):"";
    std::vector<std::string> failed;
    BuiltinDrawOut out;
    out.image=draw_arranged({W,H,s,g_theme.bg,[this,now,&friends](Canvas& d){header(d,now,std::to_string(std::count_if(friends.begin(),friends.end(),[](const auto& p){return p.status!="offline";}))+" online");},
                            [this,&foot](Canvas& d){footer(d,foot);}},blocks,&failed);
    if(ready && per && failed.empty()) for(const auto& b:plan.blocks) if(b.id==list.id() && b.visible()) {
        const size_t start=size_t(page)*per,n=start<friends.size()?std::min(size_t(per),friends.size()-start):0;
        for(size_t i=0;i<n;++i) {
            const int left=pyround_i(b.area.x*s),right=pyround_i((b.area.x+b.area.width)*s);
            const int top=pyround_i((b.area.y+std::floor(b.area.height*i/per))*s);
            const int bottom=pyround_i((b.area.y+std::floor(b.area.height*(i+1)/per))*s);
            out.targets.push_back({{left,top,right-left,bottom-top},start+i});
        }
    }
    return out;
}



// ---------- Battlefield 6 ----------
std::vector<Bf6Player> sort_players(std::vector<Bf6Player> p) {
    std::stable_sort(p.begin(), p.end(), [](const Bf6Player& a, const Bf6Player& b) {
        if (a.rank.has_value() != b.rank.has_value()) return a.rank.has_value();
        int ra = a.rank.value_or(0), rb = b.rank.value_or(0);
        if (ra != rb) return ra > rb;
        double ka = a.kd.value_or(0), kb = b.kd.value_or(0);
        if (ka != kb) return ka > kb;
        return casefold(a.name) < casefold(b.name);
    });
    return p;
}

Bf6Renderer::Bf6Renderer(int w_, int h_, std::string t) : Renderer(w_, h_, std::move(t)) {
    f_stat = font(15, true);
    f_pos = font(14, true);
}

std::vector<plugins::zones::PlacedBlock> Bf6Renderer::layout() const {
    // Wie Renderer::row_at: dieselbe Kopfkante, Zeilenhöhe und Zeilenzahl.
    float body_top = HEADER_H + 2;
    std::vector<plugins::zones::PlacedBlock> rows;
    for (int i = 0; i < rows_per_page(); ++i)
        rows.push_back({"bf6.zeile." + std::to_string(i), "bf6",
                        {0, body_top + i * row_height(), w, (float)row_height()},
                        plugins::zones::Density::regular});
    return rows;
}

class Bf6Renderer::RowBlock : public plugins::zones::Block {
public:
    RowBlock(Bf6Renderer& renderer, const Bf6Player& player, int index, int pos)
        : renderer_(renderer), player_(player), pos_(pos), id_("bf6.zeile." + std::to_string(index)) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        return {renderer_.h > renderer_.w ? 320.f : 480.f, (float)row_height()};
    }
    void draw_arranged(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density density) const {
        auto& r = renderer_;
        const auto& p = player_;
        int pos = pos_;
        float x=area.x, y=area.y;
        const Theme& t = g_theme;
        float cy = y + area.height / 2;
        const float l1 = cy - 9, l2 = cy + 9;   // zwei Zeilen vertikal zentriert (44: 13/31)
        // Kompakt: Name und wichtigste Werte auch in schmalen Zonen lesbar halten.
        if(density==plugins::zones::Density::compact) {
            d.text(x+8,y+13,r.fit(d,std::to_string(pos)+". "+p.name,r.f_name,area.width-16),r.f_name,t.text,"lm");
            std::string detail=p.error.empty()?(p.kd?strprintf("K/D %.2f",*p.kd):"K/D –"):p.error;
            if(p.error.empty() && p.rank) detail+=" · Rang "+std::to_string(*p.rank);
            if(p.stale) detail+=" · "+tr(bf6::stale_text(p.as_of, std::time(nullptr)));
            d.text(x+8,y+31,r.fit(d,detail,r.f_act,area.width-16),r.f_act,p.error.empty()?t.accent:t.status.at("dnd"),"lm");
            d.line({{x+8,y+area.height-1},{x+area.width-8,y+area.height-1}},t.line,1);
            return;
        }
        Color pos_col = pos <= 3 && p.error.empty() ? t.accent : t.muted;
        d.text(x + 24, cy, std::to_string(pos) + ".", r.f_pos, pos_col, "rm");
        float ix = x + 30;
        if (p.rank_icon && !p.rank_icon->empty()) {
            int n = pyround_i((AVATAR + 4) * r.s);
            const Image& icon = fitted(p.rank_icon, n, n);
            float iw = icon.w / r.s, ih = icon.h / r.s;  // logische Größe
            d.image(icon, ix + (float)floordiv(AVATAR + 4 - iw, 2), cy - (float)floordiv(ih, 2));
        } else if (p.rank) {
            d.ellipse_outline(ix + 2, cy - 16, ix + 34, cy + 16, t.orange, 2);
            d.text(ix + 18, cy, std::to_string(*p.rank), r.f_small, t.text, "mm");
        }
        float tx = ix + AVATAR + 12;
        // Rechte Spalte: K/D groß, Siegquote und Spielstunden klein.
        std::string detail;
        if (p.win_pct) detail = tr(strprintf("%.0f %% Siege", *p.win_pct));
        if (p.hours && std::isfinite(*p.hours) && *p.hours >= 0)
            detail += (detail.empty() ? "" : " · ") + strprintf("%.0f h", *p.hours);
        float stat_w = std::max(92.f, d.textlength(tr(detail), r.f_act) + 8), sx = x + area.width - 10;
        if (p.kd) d.text(sx, l1, strprintf("K/D %.2f", *p.kd), r.f_stat, t.text, "rm");
        if (!detail.empty()) d.text(sx, l2, detail, r.f_act, t.muted, "rm");
        float max_w = sx - stat_w - tx;
        d.text(tx, l1, r.fit(d, p.name, r.f_name, max_w), r.f_name, p.error.empty() ? t.text : t.muted, "lm");
        std::string line2;
        Color col;
        if (!p.error.empty()) {
            line2 = p.error;
            col = t.status.at("dnd");
        } else {
            line2 = p.rank ? "Rang " + std::to_string(*p.rank) : "Rang unbekannt";
            if (!p.rank_name.empty() && !p.stale) line2 += " · " + p.rank_name;  // bei alten Werten hat das Datum Vorrang
            col = t.accent;
            if (p.stale) {
                line2 += " · " + bf6::stale_text(p.as_of, std::time(nullptr));
                col = t.muted;
            }
        }
        d.text(tx, l2, r.fit(d, line2, r.f_act, max_w), r.f_act, col, "lm");
        d.line({{tx, y + area.height - 1}, {x + area.width - 10, y + area.height - 1}}, t.line, 1);
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        auto& r = renderer_;
        const auto& p = player_;
        int pos = pos_;
        float y = area.y;
        const Theme& t = g_theme;
        float cy = y + row_height() / 2;
        const float l1 = cy - 9, l2 = cy + 9;   // zwei Zeilen vertikal zentriert (44: 13/31)
        Color pos_col = pos <= 3 && p.error.empty() ? t.accent : t.muted;
        d.text(24, cy, std::to_string(pos) + ".", r.f_pos, pos_col, "rm");
        float ix = 30;
        if (p.rank_icon && !p.rank_icon->empty()) {
            int n = pyround_i((AVATAR + 4) * r.s);
            const Image& icon = fitted(p.rank_icon, n, n);
            float iw = icon.w / r.s, ih = icon.h / r.s;  // logische Größe
            d.image(icon, ix + (float)floordiv(AVATAR + 4 - iw, 2), cy - (float)floordiv(ih, 2));
        } else if (p.rank) {
            d.ellipse_outline(ix + 2, cy - 16, ix + 34, cy + 16, t.orange, 2);
            d.text(ix + 18, cy, std::to_string(*p.rank), r.f_small, t.text, "mm");
        }
        float tx = ix + AVATAR + 12;
        // Rechte Spalte: K/D groß, Siegquote und Spielstunden klein.
        std::string detail;
        if (p.win_pct) detail = tr(strprintf("%.0f %% Siege", *p.win_pct));
        if (p.hours && std::isfinite(*p.hours) && *p.hours >= 0)
            detail += (detail.empty() ? "" : " · ") + strprintf("%.0f h", *p.hours);
        float stat_w = std::max(92.f, d.textlength(tr(detail), r.f_act) + 8), sx = r.w - 10;
        if (p.kd) d.text(sx, l1, strprintf("K/D %.2f", *p.kd), r.f_stat, t.text, "rm");
        if (!detail.empty()) d.text(sx, l2, detail, r.f_act, t.muted, "rm");
        float max_w = sx - stat_w - tx;
        d.text(tx, l1, r.fit(d, p.name, r.f_name, max_w), r.f_name, p.error.empty() ? t.text : t.muted, "lm");
        std::string line2;
        Color col;
        if (!p.error.empty()) {
            line2 = p.error;
            col = t.status.at("dnd");
        } else {
            line2 = p.rank ? "Rang " + std::to_string(*p.rank) : "Rang unbekannt";
            if (!p.rank_name.empty() && !p.stale) line2 += " · " + p.rank_name;  // bei alten Werten hat das Datum Vorrang
            col = t.accent;
            if (p.stale) {
                line2 += " · " + bf6::stale_text(p.as_of, std::time(nullptr));
                col = t.muted;
            }
        }
        d.text(tx, l2, r.fit(d, line2, r.f_act, max_w), r.f_act, col, "lm");
        d.line({{tx, y + row_height() - 1}, {r.w - 10, y + row_height() - 1}}, t.line, 1);
    }
private:
    Bf6Renderer& renderer_;
    const Bf6Player& player_;
    int pos_;
    std::string id_;
};

class Bf6Renderer::HintBlock : public plugins::zones::Block {
public:
    HintBlock(Bf6Renderer& renderer, const char* text) : renderer_(renderer), text_(text) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 480.f : 320.f};
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        d.text(area.width / 2, area.height / 2, text_, renderer_.f_big, g_theme.muted, "mm");
    }
private:
    Bf6Renderer& renderer_;
    const char* text_;
    std::string id_ = "bf6.hinweis";
};

Image Bf6Renderer::render(std::vector<Bf6Player> players, int page, std::optional<std::time_t> updated, std::time_t now) {
    const Theme& t = g_theme;
    players = sort_players(std::move(players));
    int found = (int)std::count_if(players.begin(), players.end(), [](auto& p) { return p.error.empty(); });
    int n = pages(players.size());
    page = ((page % n) + n) % n;
    std::vector<RowBlock> rows;
    std::vector<Platzierung> blocks;
    HintBlock hint(*this, players.empty() ? "Keine Spieler in config.toml" : "Lade Battlefield-Profile …");
    if (players.empty() || !updated) {
        // Vollfläche erhält die bisherige Mitte w/2, h/2 wie bei RSS.
        blocks.push_back({&hint, {hint.id(), "bf6", {0, 0, w, h}, plugins::zones::Density::regular}});
    } else {
        int per = rows_per_page();
        const auto areas = layout();
        rows.reserve(per);
        for (int i = 0; i < per && page * per + i < (int)players.size(); ++i) {
            rows.emplace_back(*this, players[page * per + i], i, page * per + i + 1);
            blocks.push_back({&rows.back(), areas[i]});
        }
    }
    std::string left = updated ? "Stand " + clock_hhmm(*updated) : "";
    if (n > 1) left = strprintf("Seite %d/%d", page + 1, n) + (left.empty() ? "" : " · " + left);
    const std::string info = std::to_string(found) + " Spieler";
    return draw_framed({W, H, s, t.bg, [this, now, &info](Canvas& d) { header(d, now, info); },
                        [this, &left](Canvas& d) { footer(d, left); }}, blocks);
}

// Rasterweg ausschließlich nach einer echten Änderung; Standard bleibt oben unverändert.
plugins::zones::Plan Bf6Renderer::arrangement(const builtin::Overlay& overlay) const {
    const auto& model=h>w?overlay.portrait.value_or(overlay.model):overlay.model;
    const auto layout=plugins::edit::geometry(model);
    if(!layout) return {};
    return builtin::tile_plan(plugins::zones::plan({8,HEADER_H+2,w-16,h-FOOTER_H-HEADER_H-2},*layout,
                               builtin::inputs(*builtin::find("bf6"),model),6),overlay);
}
bool Bf6Renderer::uses_arrangement(const builtin::Overlay& overlay) const {
    return !builtin::is_standard(*builtin::find("bf6"),h>w?overlay.portrait.value_or(overlay.model):overlay.model,h>w);
}
int Bf6Renderer::arranged_rows(const builtin::Overlay& overlay) const {
    if(!uses_arrangement(overlay)) return rows_per_page();
    for(const auto& b:arrangement(overlay).blocks) if(b.id=="bf6.rangliste" && b.visible())
        return std::clamp(int(b.area.height/(*b.density==plugins::zones::Density::compact?44.f:66.f)),1,rows_per_page());
    return 0;
}
int Bf6Renderer::pages(size_t items,const builtin::Overlay& overlay) const {
    const int per=arranged_rows(overlay);
    return per?std::max(1,int((items+per-1)/per)):1;
}
class Bf6Renderer::ListBlock : public plugins::zones::Block {
public:
    ListBlock(Bf6Renderer& r,const std::vector<Bf6Player>& players,int page,int per,std::time_t now)
        :r_(r),players_(players),page_(page),per_(per),now_(now) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("bf6")->blocks.front().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density density) const override {
        const size_t start=size_t(page_)*per_,count=start<players_.size()?std::min(size_t(per_),players_.size()-start):0;
        for(size_t i=0;i<count;++i) {
            const float top=area.y+std::floor(area.height*i/per_);
            const float bottom=area.y+std::floor(area.height*(i+1)/per_);
            RowBlock row(r_,players_[start+i],int(i),int(start+i+1));
            row.draw_arranged(d,{area.x,top,area.width,bottom-top},density);
        }
    }
private:
    Bf6Renderer& r_;const std::vector<Bf6Player>& players_;int page_,per_;std::time_t now_;
    std::string id_="bf6.rangliste";
};
class Bf6Renderer::ArrangedHintBlock : public plugins::zones::Block {
public:
    ArrangedHintBlock(Bf6Renderer& r,const char* text):r_(r),text_(text) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("bf6")->blocks.back().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density) const override {
        d.text(area.x+area.width/2,area.y+area.height/2,r_.fit(d,text_,r_.f_act,area.width-8),r_.f_act,g_theme.muted,"mm");
    }
private:
    Bf6Renderer& r_;const char* text_;std::string id_="bf6.hinweis";
};
BuiltinDrawOut Bf6Renderer::render_arranged(std::vector<Bf6Player> players,std::optional<std::time_t> updated,
                                           const builtin::Overlay& overlay,int page,std::time_t now) {
    const auto& c=*builtin::find("bf6");
    if(!builtin::validate(c,overlay).empty() || !uses_arrangement(overlay)) return {render(players,page,updated,now),{}};
    players=sort_players(std::move(players));
    const auto plan=arrangement(overlay);
    const int per=arranged_rows(overlay),count=pages(players.size(),overlay);
    page=std::clamp(page,0,count-1);
    ListBlock list(*this,players,page,per,now);
    ArrangedHintBlock hint(*this,players.empty()?"Keine Spieler in config.toml":"Lade Battlefield-Profile …");
    const bool ready=updated && !players.empty();
    std::vector<Platzierung> blocks;
    for(const auto& b:plan.blocks) if((ready && b.id==list.id()) || (!ready && b.id==hint.id())) blocks.push_back({ready?static_cast<const plugins::zones::Block*>(&list):&hint,b});
    const auto foot=(count>1 && ready?"Seite "+std::to_string(page+1)+"/"+std::to_string(count)+" · ":"")+(updated?"Stand "+clock_hhmm(*updated):"");
    std::vector<std::string> failed;
    BuiltinDrawOut out;
    out.image=draw_arranged({W,H,s,g_theme.bg,[this,now,&players](Canvas& d){header(d,now,std::to_string(std::count_if(players.begin(),players.end(),[](const auto& p){return p.error.empty();}))+" Spieler");},
                            [this,&foot](Canvas& d){footer(d,foot);}},blocks,&failed);
    if(ready && per && failed.empty()) for(const auto& b:plan.blocks) if(b.id==list.id() && b.visible()) {
        const size_t start=size_t(page)*per,n=start<players.size()?std::min(size_t(per),players.size()-start):0;
        for(size_t i=0;i<n;++i) {
            const int left=pyround_i(b.area.x*s),right=pyround_i((b.area.x+b.area.width)*s);
            const int top=pyround_i((b.area.y+std::floor(b.area.height*i/per))*s);
            const int bottom=pyround_i((b.area.y+std::floor(b.area.height*(i+1)/per))*s);
            out.targets.push_back({{left,top,right-left,bottom-top},start+i});
        }
    }
    return out;
}


// ---------- System ----------
SysRenderer::SysRenderer(int w_, int h_, std::string t, std::string unit)
    : Renderer(w_, h_, std::move(t)), net_unit(std::move(unit)) {
    f_card = font(14, true);
    f_huge = font(30, true);
    f_val = font(15, true);
    f_lbl = font(12);
}

Color SysRenderer::temp_col(std::optional<double> t) const {
    const Theme& th = g_theme;
    return t && *t >= 85 ? th.hot : t && *t >= 75 ? th.warn : th.text;
}

std::array<SysRenderer::Region, 5> SysRenderer::regions(float width, float height, theme::Style style) {
    // Material/Cupertino: unterer Abstand zur Fußzeile wie der seitliche Rand (8 px), nicht nur 4 px.
    const bool airy = style == theme::Style::Material || style == theme::Style::Cupertino;
    const float top = HEADER_H + 4.f, bottom = height - FOOTER_H - (airy ? 8.f : 4.f);
    const float body = std::max(0.f, bottom - top);
    if (style == theme::Style::Cupertino) {
        std::array<Region, 5> result{};
        const float x = 12.f, row = body / 5.f, cw = std::max(0.f, width - 24.f);
        for (size_t i = 0; i < result.size(); ++i)
            result[i] = {x, top + float(i) * row, cw, row,
                         i < 2 ? -1 : int(i) - 2};
        return result;
    }
    if (style == theme::Style::Material) {
        const float x = 8.f, gap = 8.f, cw = std::max(0.f, width - 16.f);
        const float hero = std::min(94.f, body * .38f);
        const float lower_top = top + hero + gap;
        const float lower_h = std::max(0.f, bottom - lower_top);
        const float gpu_w = std::floor((cw - gap) * .45f);
        const float right = x + gpu_w + gap, right_w = std::max(0.f, cw - gpu_w - gap);
        const float small = std::max(0.f, (lower_h - 2.f * gap) / 3.f);
        return {{{x, top, cw, hero, -1}, {x, lower_top, gpu_w, lower_h, -1},
                 {right, lower_top, right_w, small, ZONE_RAM},
                 {right, lower_top + small + gap, right_w, small, ZONE_DISK},
                 {right, lower_top + 2.f * (small + gap), right_w, small, ZONE_NET}}};
    }
    // Preserve the original FuchsLabs layout exactly. Fluent keeps the compact
    // dashboard composition, with its own margins. Keep the property-card height
    // large enough to separate its detail line from the progress bar.
    const bool fluent = style == theme::Style::Fluent;
    const float gap = fluent ? 8.f : SYS_GAP;
    const float small = SYS_SMALL;
    const float left_w = float(floordiv(width - 3.f * gap, 2));
    const float right = 2.f * gap + left_w, right_w = width - right - gap;
    const float half = float(floordiv(body - gap, 2));
    const float net_top = top + 2.f * (small + gap);
    return {{{gap, top, left_w, half, -1},
             {gap, top + half + gap, left_w, body - half - gap, -1},
             {right, top, right_w, small, ZONE_RAM},
             {right, top + small + gap, right_w, small, ZONE_DISK},
             {right, net_top, right_w, bottom - net_top, ZONE_NET}}};
}

int SysRenderer::zone_at(int w_px, int h_px, int x_px, int y_px) {
    if (w_px <= 0 || h_px <= 0 || x_px < 0 || y_px < 0 || x_px >= w_px || y_px >= h_px) return -1;
    const float sc = scale_for(w_px, h_px);
    const float logical_w = sc == 1 ? float(w_px) : float(pyround_i(w_px / sc));
    const float logical_h = sc == 1 ? float(h_px) : float(pyround_i(h_px / sc));
    const float x = x_px / sc, y = y_px / sc;
    for (const auto& area : regions(logical_w, logical_h, g_theme.style))
        if (x >= area.x && x < area.x + area.w && y >= area.y && y < area.y + area.h)
            return area.zone;
    return -1;
}

class SysRenderer::CardBlock : public plugins::zones::Block {
public:
    CardBlock(SysRenderer& renderer, const SysSnapshot& snap, size_t index, bool group = false, float group_bottom = 0)
        : renderer_(renderer), snap_(snap), index_(index), group_(group), group_bottom_(group_bottom),
          id_(group ? "system.gruppe" : ids_[index]) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        const auto areas = regions(portrait ? 320.f : 480.f, portrait ? 480.f : 320.f, g_theme.style);
        return {areas[index_].w, group_ ? areas.back().y + areas.back().h - areas.front().y : areas[index_].h};
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        auto& r = renderer_;
        const Region a{area.x, area.y, area.width, area.height, -1};
        if (group_) {
            d.rounded_rectangle(a.x, a.y, a.x + a.w, group_bottom_, 14, g_theme.card);
        } else if (g_theme.style == theme::Style::Cupertino) {
            r.grouped_row(d, a, snap_, index_);
        } else if (g_theme.style == theme::Style::Material) {
            r.expressive_card(d, a, snap_, index_);
        } else {
            r.system_card(d, a, snap_, index_);
        }
        if (g_theme.style == theme::Style::Taktik) {
            constexpr float arm = 10, width = 2;
            const Color accent = g_theme.accent;
            d.line({{a.x,a.y + 1},{a.x + arm,a.y + 1}},accent,width);
            d.line({{a.x + 1,a.y},{a.x + 1,a.y + arm}},accent,width);
            d.line({{a.x + a.w - arm,a.y + a.h - 1},{a.x + a.w,a.y + a.h - 1}},accent,width);
            d.line({{a.x + a.w - 1,a.y + a.h - arm},{a.x + a.w - 1,a.y + a.h}},accent,width);
        }
    }
private:
    inline static const std::array<std::string, 5> ids_ = {
        "system.cpu", "system.gpu", "system.ram", "system.datentraeger", "system.netz"};
    SysRenderer& renderer_;
    const SysSnapshot& snap_;
    size_t index_;
    bool group_;
    float group_bottom_;
    std::string id_;
};

Image SysRenderer::render(const SysSnapshot& sn, std::time_t now) {
    const Theme& t = g_theme;
    const auto areas = regions(w, h, t.style);
    std::vector<CardBlock> cards;
    std::vector<Platzierung> blocks;
    cards.reserve(6);
    if (t.style == theme::Style::Cupertino) {
        const auto& first = areas.front(); const auto& last = areas.back();
        cards.emplace_back(*this, sn, 0, true, last.y + last.h);
        // Endkante unverändert: keine zusätzliche Subtraktion/Addition für die Gruppenhöhe.
        blocks.push_back({&cards.back(), {cards.back().id(), "system",
            {first.x, first.y, first.w, last.y + last.h - first.y}, plugins::zones::Density::regular}});
    }
    for (size_t i = 0; i < areas.size(); ++i) {
        cards.emplace_back(*this, sn, i);
        const auto& a = areas[i];
        blocks.push_back({&cards.back(), {cards.back().id(), "system",
            {a.x, a.y, a.w, a.h}, plugins::zones::Density::regular}});
    }
    return draw_framed({W, H, s, t.bg,
        [this, now, &sn](Canvas& d) { header(d, now, sn.hwinfo ? "" : "ohne HWiNFO"); },
        [this](Canvas& d) { footer(d, ""); }}, blocks);
}

// Nur geänderte Anordnungen verwenden Raster, Clip und Fehlerisolierung.
bool SysRenderer::uses_arrangement(const builtin::Overlay& overlay) const {
    return !builtin::is_standard(*builtin::find("system"),h>w?overlay.portrait.value_or(overlay.model):overlay.model,h>w);
}
plugins::zones::Plan SysRenderer::arrangement(const builtin::Overlay& overlay) const {
    const auto& model=h>w?overlay.portrait.value_or(overlay.model):overlay.model;
    auto layout=plugins::edit::geometry(model);
    if(!layout) return {};
    return builtin::tile_plan(plugins::zones::plan({8,HEADER_H+2.f,w-16,h-HEADER_H-FOOTER_H-2.f},*layout,
                               builtin::inputs(*builtin::find("system"),model),6),overlay);
}
class SysRenderer::ArrangedCardBlock : public plugins::zones::Block {
public:
    ArrangedCardBlock(SysRenderer& r,const SysSnapshot& snap,size_t index):r_(r),snap_(snap),index_(index) {}
    const std::string& id() const override {return builtin::find("system")->blocks[index_].id;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("system")->blocks[index_].thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& a,plugins::zones::Density density) const override {
        const auto& t=g_theme;const auto& sn=snap_;
        Region region{a.x,a.y,a.width,a.height,-1};
        if(density==plugins::zones::Density::regular) {
            if(index_==4) r_.net_card(d,a.x,a.y,a.width,a.height,sn);
            else if(t.style==theme::Style::Cupertino) r_.grouped_row(d,region,sn,index_);
            else if(t.style==theme::Style::Material) r_.expressive_card(d,region,sn,index_);
            else r_.system_card(d,region,sn,index_);
            return;
        }
        if(t.style!=theme::Style::Cupertino)
            d.rounded_rectangle(a.x,a.y,a.x+a.width,a.y+a.height,theme::design(t.style).card_radius,t.card);
        const std::array<std::string,5> labels={"CPU","GPU","RAM",tr("Datenträger"),tr("Netzwerk")};
        const std::array<std::optional<double>,5> values={sn.cpu_pct,sn.gpu_pct,sn.ram_pct,sn.disk_pct,{}};
        d.text(a.x+8,a.y+12,r_.fit(d,labels[index_],r_.f_lbl,a.width-16),r_.f_lbl,t.accent,"lm");
        if(index_==4) {
            d.text(a.x+8,a.y+32,r_.fit(d,fmt_rate(sn.net_down,r_.net_unit),r_.f_lbl,a.width-16),r_.f_lbl,t.down,"lm");
            d.text(a.x+8,a.y+50,r_.fit(d,fmt_rate(sn.net_up,r_.net_unit),r_.f_lbl,a.width-16),r_.f_lbl,t.bar,"lm");
        } else {
            const auto temp=index_==0?sn.cpu_temp:index_==1?sn.gpu_temp:index_==3?sn.disk_temp:std::optional<double>{};
            d.text(a.x+8,a.y+32,num(values[index_],0,"%"),r_.f_val,t.text,"lm");
            if(temp) d.text(a.x+a.width-8,a.y+49,r_.fit(d,num(temp,0,"°C"),r_.f_lbl,a.width-16),r_.f_lbl,r_.temp_col(temp),"rm");
            r_.bar(d,a.x+8,a.y+a.height-7,a.width-16,values[index_],3);
        }
    }
private:
    SysRenderer& r_;const SysSnapshot& snap_;size_t index_;
};
BuiltinDrawOut SysRenderer::render_arranged(const SysSnapshot& snap,const builtin::Overlay& overlay,std::time_t now) {
    const auto& catalog=*builtin::find("system");
    if(!builtin::validate(catalog,overlay).empty() || !uses_arrangement(overlay)) return {render(snap,now),{}};
    const auto plan=arrangement(overlay);
    std::vector<ArrangedCardBlock> cards;cards.reserve(catalog.blocks.size());
    for(size_t i=0;i<catalog.blocks.size();++i) cards.emplace_back(*this,snap,i);
    std::vector<CardBlock> groups;groups.reserve(plan.zones.size());
    std::vector<Platzierung> blocks;
    if(g_theme.style==theme::Style::Cupertino) for(const auto& zone:plan.zones) {
        if(std::none_of(plan.blocks.begin(),plan.blocks.end(),[&](const auto& b){return b.zone==zone.id && b.visible();})) continue;
        const auto& a=zone.area;groups.emplace_back(*this,snap,0,true,a.y+a.height);
        blocks.push_back({&groups.back(),{"system.gruppe",zone.id,a,plugins::zones::Density::regular}});
    }
    for(const auto& b:plan.blocks) for(const auto& card:cards) if(b.id==card.id()) blocks.push_back({&card,b});
    std::vector<std::string> failed;BuiltinDrawOut out;
    out.image=draw_arranged({W,H,s,g_theme.bg,[this,now,&snap](Canvas& d){header(d,now,snap.hwinfo?"":"ohne HWiNFO");},
                            [this](Canvas& d){footer(d,"");}},blocks,&failed);
    for(const auto& b:plan.blocks) if(b.visible() && std::find(failed.begin(),failed.end(),b.id)==failed.end()) {
        for(size_t i=2;i<catalog.blocks.size();++i) if(b.id==catalog.blocks[i].id) {
            const int left=pyround_i(b.area.x*s),right=pyround_i((b.area.x+b.area.width)*s);
            const int top=pyround_i(b.area.y*s),bottom=pyround_i((b.area.y+b.area.height)*s);
            out.targets.push_back({{left,top,right-left,bottom-top},i-2});
        }
    }
    return out;
}

void SysRenderer::system_card(Canvas& d, const Region& area, const SysSnapshot& sn, size_t index) {
    const Theme& t = g_theme;
    if (index == 0) {
        const auto& cpu = area;
        usage_card(d, cpu.x, cpu.y, cpu.w, cpu.h, "CPU", sn.cpu_name, sn.cpu_pct,
                   {{"Temp", num(sn.cpu_temp, 0, "°C"), temp_col(sn.cpu_temp)},
                    {"Takt", num(sn.cpu_ghz, 2, "GHz"), t.text},
                    {"Lüfter", num(sn.cpu_fan, 0, "RPM"), t.text}});
    } else if (index == 1) {
        const auto& gpu = area;
        std::string vram = sn.gpu_mem_used && sn.gpu_mem_total && *sn.gpu_mem_total
                               ? num(*sn.gpu_mem_used / 1024, 1) + "/" + num(*sn.gpu_mem_total / 1024, 0) + " GB" : "–";
        usage_card(d, gpu.x, gpu.y, gpu.w, gpu.h, "GPU", sn.gpu_name, sn.gpu_pct,
                   {{"Temp", num(sn.gpu_temp, 0, "°C"), temp_col(sn.gpu_temp)},
                    {"Lüfter", num(sn.gpu_fan, 0, "%"), t.text}, {"VRAM", vram, t.text}});
    } else if (index == 2) {
        const auto& ram_area = area;
        std::string ram = sn.ram_used ? num(sn.ram_used, 1) + " / " + num(sn.ram_total, 0) + " GB" : "–";
        bar_card(d, ram_area.x, ram_area.y, ram_area.w, ram_area.h, "RAM", ram, sn.ram_pct);
    } else if (index == 3) {
        const auto& disk_area = area;
        std::string disk = sn.disk_label + " " + (sn.disk_temp ? num(sn.disk_temp, 0, "°C") : tr("belegt"));
        bar_card(d, disk_area.x, disk_area.y, disk_area.w, disk_area.h, "Datenträger", disk, sn.disk_pct);
    } else {
        const auto& net = area;
        net_card(d, net.x, net.y, net.w, net.h, sn);
    }
}

void SysRenderer::grouped_row(Canvas& d, const Region& a, const SysSnapshot& sn, size_t i) {
    const Theme& t = g_theme;
    const std::string vram = sn.gpu_mem_used && sn.gpu_mem_total && *sn.gpu_mem_total
        ? num(*sn.gpu_mem_used / 1024, 1) + "/" + num(*sn.gpu_mem_total / 1024, 0) + " GB" : "–";
    const std::array<std::string, 5> labels = {"CPU", "GPU", "RAM", "Datenträger", "Netzwerk"};
    const std::array<std::string, 5> names = {sn.cpu_name, sn.gpu_name,
        sn.ram_used ? num(sn.ram_used, 1) + " / " + num(sn.ram_total, 0) + " GB" : "–",
        sn.disk_label, sn.net_name};
    const std::array<std::string, 5> details = {
        "Temp " + num(sn.cpu_temp, 0, "°C") + " · " + tr("Takt") + " " + num(sn.cpu_ghz, 2, "GHz") + " · " + tr("Lüfter") + " " + num(sn.cpu_fan, 0, "RPM"),
        "Temp " + num(sn.gpu_temp, 0, "°C") + " · " + tr("Lüfter") + " " + num(sn.gpu_fan, 0, "%") + " · VRAM " + vram,
        tr("belegt") + " · " + num(sn.ram_used, 1, "GB"),
        sn.disk_temp ? "Temp " + num(sn.disk_temp, 0, "°C") : tr("belegt"),
        "Download " + fmt_rate(sn.net_down, net_unit) + " · Upload " + fmt_rate(sn.net_up, net_unit)};
    const std::array<std::optional<double>, 5> values = {sn.cpu_pct, sn.gpu_pct, sn.ram_pct, sn.disk_pct, std::nullopt};
    const Font label = font(13, true), detail = font(11), value = font(18, true);
    const float right = a.x + a.w - 12;
    const float label_y = a.y + 14, detail_y = a.y + 33;
    const std::string reading = i == 4 ? fmt_rate(sn.net_down, net_unit) : num(values[i], 0, "%");
    const float reading_left = right - d.textlength(reading, value);
    const float name_x = a.x + 112;
    d.text(a.x + 12, label_y, labels[i], label, t.text, "lm");
    d.text(name_x, label_y, fit(d, names[i], detail, std::max(0.f, reading_left - name_x - 12)), detail, t.muted, "lm");
    d.text(right, label_y, reading, value, i == 0 ? temp_col(sn.cpu_temp) : i == 1 ? temp_col(sn.gpu_temp) : t.text, "rm");
    d.text(a.x + 12, detail_y, fit(d, details[i], detail, a.w - 24), detail, t.muted, "lm");
    if (values[i]) bar(d, a.x + 12, a.y + a.h - 7, a.w - 24, values[i], 3);
    if (i + 1 < labels.size()) d.line({{a.x + 12, a.y + a.h}, {right, a.y + a.h}}, t.line, 1);
}

void SysRenderer::expressive_card(Canvas& d, const Region& area, const SysSnapshot& sn, size_t index) {
    const Theme& t = g_theme;
    const Font tiny = font(11), value = font(14, true), hero = font(32, true);
    if (index == 0) {
        const auto& cpu = area;
        card(d, cpu.x, cpu.y, cpu.w, cpu.h, "CPU", sn.cpu_name);
        d.text(cpu.x + 14, cpu.y + 53, num(sn.cpu_pct, 0, "%"), hero, t.text, "lm");
        bar(d, cpu.x + 14, cpu.y + cpu.h - 14, 98, sn.cpu_pct, 5);
        const std::array<RowVal, 3> cpu_details = {{{"Temp", num(sn.cpu_temp, 0, "°C"), temp_col(sn.cpu_temp)},
            {"Takt", num(sn.cpu_ghz, 2, "GHz"), t.text}, {"Lüfter", num(sn.cpu_fan, 0, "RPM"), t.text}}};
        const float column = (cpu.w - 142) / 3;
        for (size_t i = 0; i < cpu_details.size(); ++i) {
            const float x = cpu.x + 132 + float(i) * column;
            d.text(x, cpu.y + 42, cpu_details[i].label, tiny, t.muted, "lm");
            d.text(x, cpu.y + 64, fit(d, cpu_details[i].value, value, column - 8), value, cpu_details[i].col, "lm");
        }
    } else if (index == 1) {
        const auto& gpu = area;
        d.rounded_rectangle(gpu.x, gpu.y, gpu.x + gpu.w, gpu.y + gpu.h, 20, t.card);
        d.text(gpu.x + 12, gpu.y + 15, "GPU", f_card, t.accent, "lm");
        d.text(gpu.x + 12, gpu.y + 35, fit(d, sn.gpu_name, tiny, gpu.w - 24), tiny, t.muted, "lm");
        d.text(gpu.x + 12, gpu.y + 63, num(sn.gpu_pct, 0, "%"), font(24, true), t.text, "lm");
        bar(d, gpu.x + 12, gpu.y + 83, gpu.w - 24, sn.gpu_pct, 5);
        d.text(gpu.x + 12, gpu.y + 105, "Temp " + num(sn.gpu_temp, 0, "°C"), tiny, temp_col(sn.gpu_temp), "lm");
        d.text(gpu.x + gpu.w - 12, gpu.y + 105, num(sn.gpu_fan, 0, "%") + " " + tr("Lüfter"), tiny, t.muted, "rm");
        const std::string vram = sn.gpu_mem_used && sn.gpu_mem_total && *sn.gpu_mem_total
            ? num(*sn.gpu_mem_used / 1024, 1) + "/" + num(*sn.gpu_mem_total / 1024, 0) + " GB" : "–";
        d.text(gpu.x + 12, gpu.y + 129, fit(d, "VRAM " + vram, tiny, gpu.w - 24), tiny, t.muted, "lm");
    } else {
        auto compact = [&](const Region& a, const std::string& title, const std::string& description, std::optional<double> pct) {
            d.rounded_rectangle(a.x, a.y, a.x + a.w, a.y + a.h, 12, t.card);
            d.text(a.x + 10, a.y + 12, title, font(12, true), t.accent, "lm");
            d.text(a.x + a.w - 10, a.y + 12, num(pct, 0, "%"), value, t.text, "rm");
            d.text(a.x + 10, a.y + 29, fit(d, description, tiny, a.w - 20), tiny, t.muted, "lm");
            bar(d, a.x + 10, a.y + a.h - 7, a.w - 20, pct, 3);
        };
        if (index == 2) compact(area, "RAM", sn.ram_used ? num(sn.ram_used, 1) + " / " + num(sn.ram_total, 0) + " GB" : "–", sn.ram_pct);
        else if (index == 3) compact(area, "Datenträger", sn.disk_label + (sn.disk_temp ? " · " + num(sn.disk_temp, 0, "°C") : ""), sn.disk_pct);
        else {
            const auto& net = area;
            d.rounded_rectangle(net.x, net.y, net.x + net.w, net.y + net.h, 12, t.card);
            d.text(net.x + 10, net.y + 12, "Netzwerk", font(12, true), t.accent, "lm");
            d.text(net.x + net.w - 10, net.y + 12, fit(d, sn.net_name, tiny, net.w - 100), tiny, t.muted, "rm");
            // The compact network cell prioritizes both live rates over the old chart.
            arrow(d, net.x + 15, net.y + 32, true, t.down);
            d.text(net.x + 28, net.y + 32, fit(d, fmt_rate(sn.net_down, net_unit), tiny, net.w / 2 - 36), tiny, t.text, "lm");
            arrow(d, net.x + net.w / 2 + 10, net.y + 32, false, t.bar);
            d.text(net.x + net.w - 10, net.y + 32, fit(d, fmt_rate(sn.net_up, net_unit), tiny, net.w / 2 - 30), tiny, t.text, "rm");
        }
    }
}

void SysRenderer::card(Canvas& d, float x, float y, float cw, float ch, const std::string& ctitle, const std::string& sub) {
    const Theme& t = g_theme;
    d.rounded_rectangle(x, y, x + cw, y + ch, theme::design(t.style).card_radius, t.card);
    d.text(x + 10, y + 13, ctitle, f_card, t.accent, "lm");
    if (!sub.empty()) {
        float tx = x + 16 + d.textlength(ctitle, f_card);
        d.text(tx, y + 13, fit(d, sub, f_lbl, x + cw - 10 - tx), f_lbl, t.muted, "lm");
    }
}

void SysRenderer::bar(Canvas& d, float x, float y, float bw, std::optional<double> pct, float bh) {
    const Theme& t = g_theme;
    float r = (float)floordiv(bh, 2);
    d.rounded_rectangle(x, y, x + bw, y + bh, r, t.bg);
    if (pct && *pct) {
        Color c = *pct >= 90 ? t.hot : t.bar;
        d.rounded_rectangle(x, y, x + std::max(bh, (float)(int)(bw * std::min(*pct, 100.0) / 100)), y + bh, r, c);
    }
}

void SysRenderer::usage_card(Canvas& d, float x, float y, float cw, float ch, const std::string& ctitle,
                             const std::string& sub, std::optional<double> pct, const std::vector<RowVal>& rows) {
    const Theme& t = g_theme;
    card(d, x, y, cw, ch, ctitle, sub);
    d.text(x + 10, y + 50, num(pct, 0, "%"), f_huge, t.text, "lm");
    bar(d, x + 10, y + 74, 84, pct);
    float cx = x + 104;
    float step = (float)floordiv(ch - 30, (double)rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        float ry = y + 30 + step * i + (float)floordiv(step, 2);
        d.text(cx, ry, rows[i].label, f_lbl, t.muted, "lm");
        d.text(x + cw - 10, ry, rows[i].value, f_val, rows[i].col, "rm");
    }
}

void SysRenderer::bar_card(Canvas& d, float x, float y, float cw, float ch, const std::string& ctitle,
                           const std::string& detail, std::optional<double> pct) {
    const Theme& t = g_theme;
    card(d, x, y, cw, ch, ctitle);
    d.text(x + cw - 10, y + 13, num(pct, 0, "%"), f_val, t.text, "rm");
    d.text(x + 10, y + 36, detail, f_lbl, t.muted, "lm");
    bar(d, x + 10, y + ch - 16, cw - 20, pct);
}

void SysRenderer::arrow(Canvas& d, float cx, float cy, bool down, Color c) {
    // Pfeile als Formen: die CI-Schrift hat keine Pfeilzeichen
    float sg = down ? 1.f : -1.f;  // Schaft zeigt von der Spitze weg, Spitze in Pfeilrichtung
    d.line({{cx, cy - 6 * sg}, {cx, cy}}, c, 3);
    d.polygon({{cx - 6, cy}, {cx + 6, cy}, {cx, cy + 7 * sg}}, c);
}

void SysRenderer::net_card(Canvas& d, float x, float y, float cw, float ch, const SysSnapshot& sn) {
    const Theme& t = g_theme;
    card(d, x, y, cw, ch, "Netzwerk", sn.net_name);
    arrow(d, x + 16, y + 36, true, t.down);
    d.text(x + cw - 10, y + 36, fmt_rate(sn.net_down, net_unit), f_val, t.text, "rm");
    arrow(d, x + 16, y + 56, false, t.bar);
    d.text(x + cw - 10, y + 56, fmt_rate(sn.net_up, net_unit), f_val, t.text, "rm");
    // Verlauf der letzten 60 s (Download grün, Upload orange)
    float gx0 = x + 10, gx1 = x + cw - 10, gy0 = y + 70, gy1 = y + ch - 8;
    if (gy1 - gy0 < 10) return;
    double peak = 1.0;
    for (double v : sn.down_hist) peak = std::max(peak, v);
    for (double v : sn.up_hist) peak = std::max(peak, v);
    for (auto [hist, c] : {std::make_pair(&sn.down_hist, t.down), std::make_pair(&sn.up_hist, t.bar)}) {
        if (hist->size() < 2) continue;
        size_t n = hist->size();
        std::vector<PointF> pts;
        for (size_t i = 0; i < n; ++i)
            pts.push_back({gx1 - (float)(n - 1 - i) * (gx1 - gx0) / 59, gy1 - (float)((*hist)[i] / peak) * (gy1 - gy0)});
        d.line(pts, c, 2);
    }
}

// ---------- Blogs ----------
RssRenderer::RssRenderer(int w_, int h_, std::string t) : Renderer(w_, h_, std::move(t)) {
    f_post = font(17, true);
    f_src = font(13, true);
}

static std::string short_title(const std::string& title) {
    // Werbe-/Rubrik-Präfixe wie "heise+ |" oder "Anzeige:" weglassen
    static const std::wregex rx(LR"(^\s*(\S{1,12}\s*\|\s*|Anzeige:\s*|Deal:\s*))");
    return narrow(std::regex_replace(widen(title), rx, L"", std::regex_constants::format_first_only));
}

std::vector<std::string> RssRenderer::wrap(Canvas& d, const std::string& text, const Font& f, float max_w, int lines) {
    std::vector<std::string> words;
    for (auto& wd : split(clean_text(text), " "))
        if (!wd.empty()) words.push_back(wd);
    std::vector<std::string> out;
    std::string cur;
    for (size_t i = 0; i < words.size(); ++i) {
        std::string test = trim(cur + " " + words[i]);
        if (d.textlength(test, f) <= max_w) { cur = test; continue; }
        out.push_back(cur);
        cur = words[i];
        if ((int)out.size() == lines - 1) {
            std::vector<std::string> rest(words.begin() + i, words.end());
            out.push_back(fit(d, join(rest, " "), f, max_w));
            return out;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::array<plugins::zones::PlacedBlock, RssRenderer::MAX_ROWS> RssRenderer::layout(float w, float h) {
    float top = HEADER_H + 2, bot = h - FOOTER_H;
    float rh = (float)floordiv(bot - top, MAX_ROWS);
    std::array<plugins::zones::PlacedBlock, MAX_ROWS> rows;
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i] = {"rss.zeile." + std::to_string(i), "rss", {0, top + i * rh, w, rh},
                   plugins::zones::Density::regular};
    return rows;
}

int RssRenderer::row_at(int w_px, int h_px, int y_px) {
    // Dieselbe feste Anordnung wie beim Zeichnen; Division und Randprüfung bleiben erhalten.
    float sc = scale_for(w_px, h_px);
    float lh = sc == 1 ? (float)h_px : (float)pyround_i(h_px / sc);
    float lw = sc == 1 ? (float)w_px : (float)pyround_i(w_px / sc);
    const auto rows = layout(lw, lh);
    float top = rows[0].area.y, bot = lh - FOOTER_H, ly = y_px / sc;
    float rh = rows[0].area.height;
    if (ly < top || ly >= bot || rh <= 0) return -1;
    int row = (int)((ly - top) / rh);
    return row < MAX_ROWS ? row : -1;
}

class RssRenderer::RowBlock : public plugins::zones::Block {
public:
    RowBlock(RssRenderer& renderer, const Post& post, size_t index, size_t count, std::time_t now)
        : renderer_(renderer), post_(post), index_(index), count_(count), now_(now),
          id_("rss.zeile." + std::to_string(index)) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 106.f : 66.f};
    }
    void draw_arranged(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density density) const {
        auto& r=renderer_; const auto& t=g_theme;
        const float x=area.x, y=area.y, right=x+area.width;
        const auto age=ago(post_.published,now_);
        d.text(right-10,y+12,age,r.f_act,t.muted,"rm");
        const float available=area.width-30-d.textlength(age,r.f_act);
        d.text(x+10,y+12,r.fit(d,post_.source,r.f_src,available),r.f_src,t.accent,"lm");
        if(density==plugins::zones::Density::compact)
            d.text(x+10,y+31,r.fit(d,short_title(post_.title),r.f_post,area.width-20),r.f_post,t.text,"lm");
        else {
            const auto lines=r.wrap(d,short_title(post_.title),r.f_post,area.width-20);
            for(size_t j=0;j<lines.size();++j) d.text(x+10,y+32+j*20.f,lines[j],r.f_post,t.text,"lm");
        }
        if(index_<count_-1) d.line({{x+10,y+area.height-1},{right-10,y+area.height-1}},t.line,1);
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        auto& r = renderer_;
        const Theme& t = g_theme;
        const Post& p = post_;
        float w = area.width, y = area.y, rh = area.height;
        std::string age = ago(p.published, now_);
        d.text(w - 10, y + 12, age, r.f_act, t.muted, "rm");
        float src_w = w - 30 - d.textlength(age, r.f_act);
        d.text(10, y + 12, r.fit(d, p.source, r.f_src, src_w), r.f_src, t.accent, "lm");
        auto ls = r.wrap(d, short_title(p.title), r.f_post, w - 20);
        for (size_t j = 0; j < ls.size(); ++j) d.text(10, y + 32 + j * 20.f, ls[j], r.f_post, t.text, "lm");
        if (index_ < count_ - 1) d.line({{10, y + rh - 1}, {w - 10, y + rh - 1}}, t.line, 1);
    }
private:
    RssRenderer& renderer_;
    const Post& post_;
    size_t index_, count_;
    std::time_t now_;
    std::string id_;
};

class RssRenderer::HintBlock : public plugins::zones::Block {
public:
    HintBlock(RssRenderer& renderer, const char* text) : renderer_(renderer), text_(text) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 480.f : 320.f};
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        d.text(area.width / 2, area.height / 2, text_, renderer_.f_big, g_theme.muted, "mm");
    }
private:
    RssRenderer& renderer_;
    const char* text_;
    std::string id_ = "rss.hinweis";
};

Image RssRenderer::render(const std::vector<Post>& posts, std::optional<std::time_t> updated, std::time_t now) {
    const Theme& t = g_theme;
    std::vector<RowBlock> rows;
    std::vector<Platzierung> blocks;
    HintBlock hint(*this, !updated ? "Lade Feeds …" : "Keine Beiträge gefunden");
    if (!updated || posts.empty()) {
        // Vollfläche erhält die bisherige Mitte w/2, h/2 ohne neue Rechenausdrücke.
        blocks.push_back({&hint, {hint.id(), "rss", {0, 0, w, h}, plugins::zones::Density::regular}});
    } else {
        size_t n = std::min(posts.size(), (size_t)MAX_ROWS);
        const auto areas = layout(w, h);
        rows.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            rows.emplace_back(*this, posts[i], i, n, now);
            blocks.push_back({&rows.back(), areas[i]});
        }
    }
    const std::string foot = updated ? "Stand " + clock_hhmm(*updated) : "";
    return draw_framed({W, H, s, t.bg, [this, now](Canvas& d) { header(d, now, ""); },
                        [this, &foot](Canvas& d) { footer(d, foot); }}, blocks);
}

// Rasterweg ausschließlich nach einer echten Änderung; Standard bleibt oben unverändert.
plugins::zones::Plan RssRenderer::arrangement(const builtin::Overlay& overlay) const {
    const auto& model=h>w?overlay.portrait.value_or(overlay.model):overlay.model;
    const auto layout=plugins::edit::geometry(model);
    if(!layout) return {};
    return builtin::tile_plan(plugins::zones::plan({8,HEADER_H+2,w-16,h-FOOTER_H-HEADER_H-2},*layout,
                               builtin::inputs(*builtin::find("rss"),model),6),overlay);
}
bool RssRenderer::uses_arrangement(const builtin::Overlay& overlay) const {
    return !builtin::is_standard(*builtin::find("rss"),h>w?overlay.portrait.value_or(overlay.model):overlay.model,h>w);
}
int RssRenderer::arranged_rows(const builtin::Overlay& overlay) const {
    if(!uses_arrangement(overlay)) return MAX_ROWS;
    for(const auto& b:arrangement(overlay).blocks) if(b.id=="rss.liste" && b.visible())
        return std::clamp(int(b.area.height/(*b.density==plugins::zones::Density::compact?44.f:66.f)),1,MAX_ROWS);
    return 0;
}
int RssRenderer::pages(size_t items,const builtin::Overlay& overlay) const {
    const int per=arranged_rows(overlay);
    return per?std::max(1,int((items+per-1)/per)):1;
}
class RssRenderer::ListBlock : public plugins::zones::Block {
public:
    ListBlock(RssRenderer& r,const std::vector<Post>& posts,int page,int per,std::time_t now)
        :r_(r),posts_(posts),page_(page),per_(per),now_(now) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("rss")->blocks.front().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density density) const override {
        const size_t start=size_t(page_)*per_,count=start<posts_.size()?std::min(size_t(per_),posts_.size()-start):0;
        for(size_t i=0;i<count;++i) {
            const float top=area.y+std::floor(area.height*i/per_);
            const float bottom=area.y+std::floor(area.height*(i+1)/per_);
            RowBlock row(r_,posts_[start+i],i,count,now_);
            row.draw_arranged(d,{area.x,top,area.width,bottom-top},density);
        }
    }
private:
    RssRenderer& r_;const std::vector<Post>& posts_;int page_,per_;std::time_t now_;
    std::string id_="rss.liste";
};
class RssRenderer::ArrangedHintBlock : public plugins::zones::Block {
public:
    ArrangedHintBlock(RssRenderer& r,const char* text):r_(r),text_(text) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("rss")->blocks.back().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density) const override {
        d.text(area.x+area.width/2,area.y+area.height/2,r_.fit(d,text_,r_.f_act,area.width-8),r_.f_act,g_theme.muted,"mm");
    }
private:
    RssRenderer& r_;const char* text_;std::string id_="rss.hinweis";
};
BuiltinDrawOut RssRenderer::render_arranged(const std::vector<Post>& posts,std::optional<std::time_t> updated,
                                           const builtin::Overlay& overlay,int page,std::time_t now) {
    const auto& c=*builtin::find("rss");
    if(!builtin::validate(c,overlay).empty() || !uses_arrangement(overlay)) return {render(posts,updated,now),{}};
    const auto plan=arrangement(overlay);
    const int per=arranged_rows(overlay),count=pages(posts.size(),overlay);
    page=std::clamp(page,0,count-1);
    ListBlock list(*this,posts,page,per,now);
    ArrangedHintBlock hint(*this,!updated?"Lade Feeds …":"Keine Beiträge gefunden");
    const bool ready=updated && !posts.empty();
    std::vector<Platzierung> blocks;
    for(const auto& b:plan.blocks) if((ready && b.id==list.id()) || (!ready && b.id==hint.id())) blocks.push_back({ready?static_cast<const plugins::zones::Block*>(&list):&hint,b});
    const auto foot=(count>1 && ready?"Seite "+std::to_string(page+1)+"/"+std::to_string(count)+" · ":"")+(updated?"Stand "+clock_hhmm(*updated):"");
    std::vector<std::string> failed;
    BuiltinDrawOut out;
    out.image=draw_arranged({W,H,s,g_theme.bg,[this,now](Canvas& d){header(d,now,"");},
                            [this,&foot](Canvas& d){footer(d,foot);}},blocks,&failed);
    if(ready && per && failed.empty()) for(const auto& b:plan.blocks) if(b.id==list.id() && b.visible()) {
        const size_t start=size_t(page)*per,n=start<posts.size()?std::min(size_t(per),posts.size()-start):0;
        for(size_t i=0;i<n;++i) {
            const int left=pyround_i(b.area.x*s),right=pyround_i((b.area.x+b.area.width)*s);
            const int top=pyround_i((b.area.y+std::floor(b.area.height*i/per))*s);
            const int bottom=pyround_i((b.area.y+std::floor(b.area.height*(i+1)/per))*s);
            out.targets.push_back({{left,top,right-left,bottom-top},start+i});
        }
    }
    return out;
}

// ---------- Streaming-Neustarts ----------
StreamRenderer::StreamRenderer(int w_, int h_, std::string t) : Renderer(w_, h_, std::move(t)) {
    f_item = font(16, true);
    f_kind = font(13, true);
}

std::array<plugins::zones::PlacedBlock, StreamRenderer::MAX_ROWS> StreamRenderer::layout(float w, float h) {
    float top = HEADER_H + 2, bot = h - FOOTER_H;
    float rh = (float)floordiv(bot - top, MAX_ROWS);
    std::array<plugins::zones::PlacedBlock, MAX_ROWS> rows;
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i] = {"streaming.zeile." + std::to_string(i), "streaming", {0, top + i * rh, w, rh},
                   plugins::zones::Density::regular};
    return rows;
}

int StreamRenderer::row_at(int w_px, int h_px, int y_px) {
    float sc = scale_for(w_px, h_px);
    float lh = sc == 1 ? (float)h_px : (float)pyround_i(h_px / sc);
    float lw = sc == 1 ? (float)w_px : (float)pyround_i(w_px / sc);
    const auto rows = layout(lw, lh);
    float top = rows[0].area.y, bot = lh - FOOTER_H, y = y_px / sc;
    float rh = rows[0].area.height;
    if (y < top || y >= bot || rh <= 0) return -1;
    int row = (int)((y - top) / rh);
    return row < MAX_ROWS ? row : -1;
}

class StreamRenderer::RowBlock : public plugins::zones::Block {
public:
    RowBlock(StreamRenderer& renderer, const StreamItem& item, size_t index, size_t count,
             const StreamLogos* logos, const std::string& lang)
        : renderer_(renderer), item_(item), index_(index), count_(count), logos_(logos), lang_(lang),
          id_("streaming.zeile." + std::to_string(index)) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 71.f : 44.f};
    }
    void draw_arranged(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density density) const {
        auto& r = renderer_;
        const Theme& t = g_theme;
        const StreamItem& it = item_;
        const StreamLogos* logos = logos_;
        const std::string& lang = lang_;
        const Font& f_act = r.f_act;
        const Font& f_item = r.f_item;
        const Font& f_kind = r.f_kind;
        const float x = area.x, w = area.width, y = area.y, rh = area.height, s = r.s;
        const std::string date = tmdb::format_date(it.date, lang);
        const bool compact=density==plugins::zones::Density::compact;
        if(!compact) d.text(x + w - 10, y + 14, date, f_act, t.muted, "rm");
        const float title_w = compact?w-20:w-30-d.textlength(date,f_act);
        d.text(x + 10, y + 14, r.fit(d, it.title, f_item, title_w), f_item, t.text, "lm");
        const std::string kind = tr(it.series ? "Serie" : "Film");
        d.text(x + 10, y + 32, kind, f_kind, t.accent, "lm");
        const float kx = x + 10 + d.textlength(kind, f_kind) + 10;
        // Anbieter: Logos (höchstens MAX_LOGOS, Rest „+n“); fehlt ein Logo, steht an seiner Stelle das Kürzel
        const int shown = tmdb::logos_shown(it.providers.size());
        float lx = kx;
        for (int k = 0; k < shown; ++k) {
            const StreamLogos::const_iterator none = logos ? logos->end() : StreamLogos::const_iterator();
            StreamLogos::const_iterator li = none;
            if (logos && (size_t)k < it.provider_ids.size()) li = logos->find(it.provider_ids[k]);
            if (logos && li != none && li->second && !li->second->empty()) {
                const int px = pyround_i(LOGO_SIZE * s);
                d.image(scaled(li->second, px, px), lx, y + 32 - LOGO_SIZE / 2.f);
                lx += LOGO_SIZE + 4;
            } else {
                const std::string& ab = it.providers[k];
                d.text(lx, y + 32, ab, f_act, t.muted, "lm");
                lx += d.textlength(ab, f_act) + 8;
            }
        }
        const std::string more = tmdb::logos_overflow(it.providers.size());
        if (!more.empty()) d.text(lx, y + 32, more, f_act, t.muted, "lm");
        if (index_ < count_ - 1) d.line({{x + 10, y + rh - 1}, {x + w - 10, y + rh - 1}}, t.line, 1);
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        auto& r = renderer_;
        const Theme& t = g_theme;
        const StreamItem& it = item_;
        const StreamLogos* logos = logos_;
        const std::string& lang = lang_;
        const Font& f_act = r.f_act;
        const Font& f_item = r.f_item;
        const Font& f_kind = r.f_kind;
        const float w = area.width, y = area.y, rh = area.height, s = r.s;
        const std::string date = tmdb::format_date(it.date, lang);
        d.text(w - 10, y + 14, date, f_act, t.muted, "rm");
        const float title_w = w - 30 - d.textlength(date, f_act);
        d.text(10, y + 14, r.fit(d, it.title, f_item, title_w), f_item, t.text, "lm");
        const std::string kind = tr(it.series ? "Serie" : "Film");
        d.text(10, y + 32, kind, f_kind, t.accent, "lm");
        const float kx = 10 + d.textlength(kind, f_kind) + 10;
        // Anbieter: Logos (höchstens MAX_LOGOS, Rest „+n“); fehlt ein Logo, steht an seiner Stelle das Kürzel
        const int shown = tmdb::logos_shown(it.providers.size());
        float lx = kx;
        for (int k = 0; k < shown; ++k) {
            const StreamLogos::const_iterator none = logos ? logos->end() : StreamLogos::const_iterator();
            StreamLogos::const_iterator li = none;
            if (logos && (size_t)k < it.provider_ids.size()) li = logos->find(it.provider_ids[k]);
            if (logos && li != none && li->second && !li->second->empty()) {
                const int px = pyround_i(LOGO_SIZE * s);
                d.image(scaled(li->second, px, px), lx, y + 32 - LOGO_SIZE / 2.f);
                lx += LOGO_SIZE + 4;
            } else {
                const std::string& ab = it.providers[k];
                d.text(lx, y + 32, ab, f_act, t.muted, "lm");
                lx += d.textlength(ab, f_act) + 8;
            }
        }
        const std::string more = tmdb::logos_overflow(it.providers.size());
        if (!more.empty()) d.text(lx, y + 32, more, f_act, t.muted, "lm");
        if (index_ < count_ - 1) d.line({{10, y + rh - 1}, {w - 10, y + rh - 1}}, t.line, 1);
    }
private:
    StreamRenderer& renderer_;
    const StreamItem& item_;
    size_t index_, count_;
    const StreamLogos* logos_;
    std::string lang_, id_;
};

class StreamRenderer::HintBlock : public plugins::zones::Block {
public:
    HintBlock(StreamRenderer& renderer, StreamState state) : renderer_(renderer), state_(state) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 480.f : 320.f};
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density) const override {
        const Theme& t = g_theme;
        const float w = area.width, h = area.height;
        const Font& f_big = renderer_.f_big;
        const Font& f_act = renderer_.f_act;
        if (state_ == StreamState::NoKey) {
            d.text(w / 2, h / 2 - 12, "Kein Key", f_big, t.muted, "mm");
            d.text(w / 2, h / 2 + 14, "TMDB-Key in den Einstellungen eintragen", f_act, t.muted, "mm");
        } else if (state_ == StreamState::Loading) {
            d.text(w / 2, h / 2, "Lade Daten …", f_big, t.muted, "mm");
        } else if (state_ == StreamState::Error) {
            d.text(w / 2, h / 2, "Keine Daten", f_big, t.muted, "mm");
        } else {
            d.text(w / 2, h / 2, "Keine Neustarts gefunden", f_big, t.muted, "mm");
        }
    }
private:
    StreamRenderer& renderer_;
    StreamState state_;
    std::string id_ = "streaming.hinweis";
};

std::string StreamRenderer::footer_text(StreamState state, std::optional<std::time_t> updated) {
    // Pflichtangabe der Datenquellen bleibt unabhängig von den Inhaltsblöcken erhalten.
    return updated && state == StreamState::Ok ? "TMDB / JustWatch · Stand " + clock_hhmm(*updated) : "TMDB / JustWatch";
}

Image StreamRenderer::render(StreamState state, const std::vector<StreamItem>& items, std::optional<std::time_t> updated,
                             std::time_t now, const StreamLogos* logos) {
    const Theme& t = g_theme;
    std::vector<RowBlock> rows;
    std::vector<Platzierung> blocks;
    HintBlock hint(*this, state);
    if (state == StreamState::NoKey || state == StreamState::Loading || state == StreamState::Error || items.empty()) {
        // Vollfläche erhält wie bei RSS die bisherige Mitte und alle Textversätze.
        blocks.push_back({&hint, {hint.id(), "streaming", {0, 0, w, h}, plugins::zones::Density::regular}});
    } else {
        const size_t n = std::min(items.size(), (size_t)MAX_ROWS);
        const auto areas = layout(w, h);
        const std::string lang = i18n::lang();
        rows.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            rows.emplace_back(*this, items[i], i, n, logos, lang);
            blocks.push_back({&rows.back(), areas[i]});
        }
    }
    const std::string foot = footer_text(state, updated);
    return draw_framed({W, H, s, t.bg, [this, now](Canvas& d) { header(d, now, ""); },
                        [this, &foot](Canvas& d) { footer(d, foot); }}, blocks);
}

// Rasterweg ausschließlich nach einer echten Änderung; Standard bleibt oben unverändert.
plugins::zones::Plan StreamRenderer::arrangement(const builtin::Overlay& overlay) const {
    const auto& model=h>w?overlay.portrait.value_or(overlay.model):overlay.model;
    const auto layout=plugins::edit::geometry(model);
    if(!layout) return {};
    return builtin::tile_plan(plugins::zones::plan({8,HEADER_H+2,w-16,h-FOOTER_H-HEADER_H-2},*layout,
                               builtin::inputs(*builtin::find("streaming"),model),6),overlay);
}
bool StreamRenderer::uses_arrangement(const builtin::Overlay& overlay) const {
    return !builtin::is_standard(*builtin::find("streaming"),h>w?overlay.portrait.value_or(overlay.model):overlay.model,h>w);
}
int StreamRenderer::arranged_rows(const builtin::Overlay& overlay) const {
    if(!uses_arrangement(overlay)) return MAX_ROWS;
    for(const auto& b:arrangement(overlay).blocks) if(b.id=="streaming.liste" && b.visible())
        return std::clamp(int(b.area.height/(*b.density==plugins::zones::Density::compact?44.f:66.f)),1,MAX_ROWS);
    return 0;
}
int StreamRenderer::pages(size_t items,const builtin::Overlay& overlay) const {
    const int per=arranged_rows(overlay);
    return per?std::max(1,int((items+per-1)/per)):1;
}
class StreamRenderer::ListBlock : public plugins::zones::Block {
public:
    ListBlock(StreamRenderer& r,const std::vector<StreamItem>& items,int page,int per,const StreamLogos* logos)
        :r_(r),items_(items),page_(page),per_(per),logos_(logos) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("streaming")->blocks.front().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density density) const override {
        const size_t start=size_t(page_)*per_,count=start<items_.size()?std::min(size_t(per_),items_.size()-start):0;
        for(size_t i=0;i<count;++i) {
            const float top=area.y+std::floor(area.height*i/per_);
            const float bottom=area.y+std::floor(area.height*(i+1)/per_);
            RowBlock row(r_,items_[start+i],i,count,logos_,i18n::lang());
            row.draw_arranged(d,{area.x,top,area.width,bottom-top},density);
        }
    }
private:
    StreamRenderer& r_;const std::vector<StreamItem>& items_;int page_,per_;const StreamLogos* logos_;
    std::string id_="streaming.liste";
};
class StreamRenderer::ArrangedHintBlock : public plugins::zones::Block {
public:
    ArrangedHintBlock(StreamRenderer& r,const char* text):r_(r),text_(text) {}
    const std::string& id() const override{return id_;}
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        return builtin::find("streaming")->blocks.back().thresholds.min[size_t(density)];
    }
    void draw(Canvas& d,const plugins::zones::Rect& area,plugins::zones::Density) const override {
        d.text(area.x+area.width/2,area.y+area.height/2,r_.fit(d,text_,r_.f_act,area.width-8),r_.f_act,g_theme.muted,"mm");
    }
private:
    StreamRenderer& r_;const char* text_;std::string id_="streaming.hinweis";
};
BuiltinDrawOut StreamRenderer::render_arranged(StreamState state,const std::vector<StreamItem>& items,std::optional<std::time_t> updated,
                                           const builtin::Overlay& overlay,int page,std::time_t now,const StreamLogos* logos) {
    const auto& c=*builtin::find("streaming");
    if(!builtin::validate(c,overlay).empty() || !uses_arrangement(overlay)) return {render(state,items,updated,now,logos),{}};
    const auto plan=arrangement(overlay);
    const int per=arranged_rows(overlay),count=pages(items.size(),overlay);
    page=std::clamp(page,0,count-1);
    ListBlock list(*this,items,page,per,logos);
    ArrangedHintBlock hint(*this,state==StreamState::NoKey?"Kein Key":state==StreamState::Loading?"Lade Daten …":state==StreamState::Error?"Keine Daten":"Keine Neustarts gefunden");
    const bool ready=state==StreamState::Ok && !items.empty();
    std::vector<Platzierung> blocks;
    for(const auto& b:plan.blocks) if((ready && b.id==list.id()) || (!ready && b.id==hint.id())) blocks.push_back({ready?static_cast<const plugins::zones::Block*>(&list):&hint,b});
    const auto foot=(count>1 && ready?"Seite "+std::to_string(page+1)+"/"+std::to_string(count)+" · ":"")+footer_text(state,updated);
    std::vector<std::string> failed;
    BuiltinDrawOut out;
    out.image=draw_arranged({W,H,s,g_theme.bg,[this,now](Canvas& d){header(d,now,"");},
                            [this,&foot](Canvas& d){footer(d,foot);}},blocks,&failed);
    if(ready && per && failed.empty()) for(const auto& b:plan.blocks) if(b.id==list.id() && b.visible()) {
        const size_t start=size_t(page)*per,n=start<items.size()?std::min(size_t(per),items.size()-start):0;
        for(size_t i=0;i<n;++i) {
            const int left=pyround_i(b.area.x*s),right=pyround_i((b.area.x+b.area.width)*s);
            const int top=pyround_i((b.area.y+std::floor(b.area.height*i/per))*s);
            const int bottom=pyround_i((b.area.y+std::floor(b.area.height*(i+1)/per))*s);
            out.targets.push_back({{left,top,right-left,bottom-top},start+i});
        }
    }
    return out;
}


// ---------- Home Assistant ----------

HaRenderer::HaRenderer(int w_, int h_, std::string t) : Renderer(w_, h_, std::move(t)) {
    f_value = font(38, true);
    f_value_small = font(28, true);
    f_unit = font(17);
    f_name_ha = font(14, true);
}

std::vector<HaRenderer::Cell> HaRenderer::cells(size_t n, float w, float h) {
    std::vector<Cell> out;
    if (!n) return out;
    n = std::min(n, (size_t)4);
    float top = HEADER_H + 4, bot = h - FOOTER_H - 4, gap = 6;
    if (w < h) {   // Hochformat: Kacheln untereinander
        float ch = (bot - top - gap * (n - 1)) / n;
        for (size_t i = 0; i < n; ++i) out.push_back({gap, top + i * (ch + gap), w - gap, top + i * (ch + gap) + ch});
        return out;
    }
    float cw2 = (w - 3 * gap) / 2, ch2 = (bot - top - gap) / 2;
    if (n == 1) out.push_back({gap, top, w - gap, bot});
    else if (n == 2) {
        for (size_t i = 0; i < 2; ++i) out.push_back({gap + i * (cw2 + gap), top, gap + i * (cw2 + gap) + cw2, bot});
    } else {
        for (size_t i = 0; i < n; ++i) {
            size_t r = i / 2, c = i % 2;
            bool wide = n == 3 && i == 2;   // dritte Kachel über die ganze Breite
            float x0 = wide ? gap : gap + c * (cw2 + gap), x1 = wide ? w - gap : x0 + cw2;
            float y0 = top + r * (ch2 + gap);
            out.push_back({x0, y0, x1, y0 + ch2});
        }
    }
    return out;
}

int HaRenderer::cell_at(int w_px, int h_px, size_t n, int x_px, int y_px) {
    float sc = scale_for(w_px, h_px);
    float lw = sc == 1 ? (float)w_px : (float)pyround_i(w_px / sc);
    float lh = sc == 1 ? (float)h_px : (float)pyround_i(h_px / sc);
    float x = x_px / sc, y = y_px / sc;
    auto cs = cells(n, lw, lh);
    for (size_t i = 0; i < cs.size(); ++i)
        if (x >= cs[i].x0 && x < cs[i].x1 && y >= cs[i].y0 && y < cs[i].y1) return (int)i;
    return -1;
}

void HaRenderer::cell(Canvas& d, const Cell& c, const HaEntity& e, bool compact) {
    const Theme& t = g_theme;
    float cw = c.x1 - c.x0, ch = c.y1 - c.y0;
    d.rounded_rectangle(c.x0, c.y0, c.x1, c.y1, 8, t.card);
    d.text(c.x0 + 10, c.y0 + 15, fit(d, e.name, f_name_ha, cw - 20), f_name_ha, t.accent, "lm");
    float cy = c.y0 + 15 + (ch - 15) / 2 + 2;
    if (!e.available) {
        d.text(c.x0 + 10, cy - 4, e.state == "nicht gefunden" ? "nicht gefunden" : "Nicht verfügbar", f_unit, t.muted, "lm");
        return;
    }
    bool is_switch = e.toggle || (ha::toggle_domain(e.id) && (e.state == "on" || e.state == "off"));
    if (is_switch) {
        // Schiebeschalter: Orange = an
        float tw = compact ? 40.f : 52.f, th = compact ? 22.f : 28.f, x = static_cast<float>(c.x0 + 12), y = cy - th / 2.f;
        d.rounded_rectangle(x, y, x + tw, y + th, th / 2, e.on ? t.bar : t.line);
        float r = th / 2 - 3, kx = e.on ? x + tw - th / 2 : x + th / 2;
        d.ellipse(kx - r, cy - r, kx + r, cy + r, e.on ? t.head_text : t.muted);
        d.text(x + tw + 12, cy, (e.on ? ha::format_value("on") : ha::format_value("off")), compact ? f_value_small : f_value, e.on ? t.text : t.muted, "lm");
        return;
    }
    std::string v = fit(d, ha::format_value(e.state), compact ? f_value_small : f_value, cw - 20);
    const Font& vf = compact ? f_value_small : f_value;
    d.text(c.x0 + 10, cy, v, vf, t.text, "lm");
    if (!e.unit.empty())
        d.text(c.x0 + 10 + d.textlength(v, vf) + 5, cy + (compact ? 4 : 6), fit(d, e.unit, f_unit, std::max(10.f, cw - 30 - d.textlength(v, vf))), f_unit, t.muted, "lm");
}

Image HaRenderer::render_entity(const HaEntity& entity,const plugins::zones::Rect& area,int density_cap) {
    Canvas canvas(W,H,s,g_theme.bg);
    if(area.width>=100 && area.height>=64 && area.x>=0 && area.y>=0 &&
       area.x+area.width<=w && area.y+area.height<=h)
        cell(canvas,{area.x,area.y,area.x+area.width,area.y+area.height},entity,
             density_cap==0 || area.width<220 || area.height<120);
    return canvas.finish();
}

Image HaRenderer::render(const std::vector<HaEntity>& entities, bool has_data, const std::string& error,
                         std::optional<std::time_t> updated, std::time_t now) {
    const Theme& t = g_theme;
    Canvas d(W, H, s, t.bg);
    header(d, now, "");
    if (entities.empty()) {
        message(d, "Keine Entitäten eingetragen");
    } else if (!has_data) {
        message(d, error.empty() ? "Lade Home Assistant …" : error);
    } else {
        auto cs = cells(entities.size(), w, h);
        bool compact = entities.size() > 2 || w < h;
        for (size_t i = 0; i < cs.size() && i < entities.size(); ++i) cell(d, cs[i], entities[i], compact);
    }
    std::string left = has_data && !error.empty() ? fit(d, error, f_small, w - 110) : updated ? "Stand " + clock_hhmm(*updated) : "";
    footer(d, left);
    return d.finish();
}
// ---------- Spotify ----------
SpotifyRenderer::SpotifyRenderer(int w_, int h_, std::string t) : Renderer(w_, h_, std::move(t)) {
    f_track = font(22, true);
    f_artist = font(16);
    f_time = font(12);
}

SpotifyRenderer::Layout SpotifyRenderer::layout(float w, float h) {
    Layout l{};
    float top = HEADER_H + 8, bot = h - FOOTER_H - 8, ch = bot - top;
    l.btn_y = bot - 24;
    if (w >= h) {   // Querformat: Cover links, Text und Tasten rechts
        float cs = std::min(ch, w * 0.42f);
        l.cover_size = cs;
        l.cover_x = 14;
        l.cover_y = top + (ch - cs) / 2;
        l.text_x = 14 + cs + 18;
        l.text_w = w - 14 - l.text_x;
        l.title_y = top + 18;
        l.bar_y = bot - 76;
        l.times_y = l.bar_y + 14;
    } else {        // Hochformat: Cover oben mittig, darunter alles untereinander
        float cs = std::min(w - 40, ch * 0.46f);
        l.cover_size = cs;
        l.cover_x = (w - cs) / 2;
        l.cover_y = top;
        l.text_x = 20;
        l.text_w = w - 40;
        l.title_y = top + cs + 24;
        l.bar_y = bot - 76;
        l.times_y = l.bar_y + 14;
    }
    float mid = l.text_x + l.text_w / 2, step = std::min(64.f, l.text_w / 3.2f);
    l.btn_x[0] = mid - step; l.btn_x[1] = mid; l.btn_x[2] = mid + step;
    l.btn_r[0] = 18; l.btn_r[1] = 24; l.btn_r[2] = 18;
    return l;
}

int SpotifyRenderer::button_at(int w_px, int h_px, int x_px, int y_px) {
    float sc = scale_for(w_px, h_px);
    float lw = sc == 1 ? (float)w_px : (float)pyround_i(w_px / sc);
    float lh = sc == 1 ? (float)h_px : (float)pyround_i(h_px / sc);
    float x = x_px / sc, y = y_px / sc;
    Layout l = layout(lw, lh);
    if (x >= l.cover_x && x < l.cover_x + l.cover_size &&
        y >= l.cover_y && y < l.cover_y + l.cover_size) return COVER;
    for (int i = 0; i < 3; ++i) {
        // großzügige Trefferfläche (mindestens 44 Punkte), damit Finger sie sicher treffen
        float r = std::max(l.btn_r[i] + 6, 24.f);
        if (std::fabs(x - l.btn_x[i]) <= r && std::fabs(y - l.btn_y) <= r) return i;
    }
    return -1;
}

// Fußtext ausschließlich aus dem Snapshot; dieselbe Priorität wie im bisherigen Zeichenweg.
static std::string spotify_footer(const spotify::Snapshot& snap) {
    using spotify::State;
    switch (snap.state) {
    case State::NotSetUp:
    case State::LoggedOut:
    case State::Connecting:
    case State::Error:
        return "Spotify";
    case State::Idle:
        if (!snap.last_played) return snap.error.empty() ? "Spotify" : snap.error;
        [[fallthrough]];
    default:
        if (snap.last_played) return tr("Zuletzt gespielt");
        return snap.error.empty() ? "Spotify" : snap.error;
    }
}

// Rechtecke für Zeichnen und Fingerziele: drei getrennte Flächen von je 48 Punkten.
static std::array<plugins::zones::Rect,3> spotify_controls(const plugins::zones::Rect& area) {
    std::array<plugins::zones::Rect,3> out;
    for(size_t i=0;i<out.size();++i) out[i]={area.x+(float(i)+.5f)*area.width/3-24,area.y+area.height/2-24,48,48};
    return out;
}

class SpotifyRenderer::ContentBlock : public plugins::zones::Block {
public:
    enum Kind { Cover, Text, Levels, Progress, Buttons, Hint };
    ContentBlock(SpotifyRenderer& renderer, Kind kind, const spotify::Snapshot& snap, double now,
                 const std::vector<float>* levels, int color, bool simulated, bool arranged = false)
        : renderer_(renderer), kind_(kind), snap_(snap), now_(now), levels_(levels), color_(color), simulated_(simulated),
          id_(std::string("spotify.") + names_[kind]), arranged_(arranged) {}
    const std::string& id() const override { return id_; }
    plugins::zones::Size min_size(plugins::zones::Density density) const override {
        if(arranged_) return builtin::find("spotify")->blocks[size_t(kind_)].thresholds.min[size_t(density)];
        if (density != plugins::zones::Density::regular) {
            float inf = std::numeric_limits<float>::infinity();
            return {inf, inf};
        }
        bool portrait = renderer_.h > renderer_.w;
        return {portrait ? 320.f : 480.f, portrait ? 480.f : 320.f};
    }
    void draw(Canvas& d, const plugins::zones::Rect& area, plugins::zones::Density density) const override {
        using spotify::State;
        auto& r = renderer_;
        const auto& snap = snap_;
        const auto* levels = levels_;
        const double now = now_;
        const int color = color_;
        const bool simulated = simulated_;
        const Theme& t = g_theme;
        const float w = area.width, h = area.height, s = r.s;
        // Vollfläche hält alle bisherigen absoluten Ausdrücke und Überlappungen bitgleich.
        // Zeichnen und Treffer beziehen ihre Geometrie weiterhin aus layout().
        Layout l = layout(w, h);
        bool wide = w >= h;
        float ty = l.title_y;
        if(arranged_) {
            l.text_x=area.x+6;l.text_w=area.width-12;l.title_y=area.y+18;ty=l.title_y;wide=true;
            l.cover_size=std::min(area.width,area.height);
            l.cover_x=area.x+(area.width-l.cover_size)/2;l.cover_y=area.y+(area.height-l.cover_size)/2;
            l.bar_y=area.y+7;l.times_y=area.y+24;
            const auto controls=spotify_controls(area);
            for(size_t i=0;i<controls.size();++i) {l.btn_x[i]=controls[i].x+24;l.btn_r[i]=i==PLAY_PAUSE?24.f:18.f;}
            l.btn_y=area.y+area.height/2;
            if(kind_==Text && density==plugins::zones::Density::compact) {
                d.text(l.text_x,area.y+area.height/2,r.fit(d,snap.title+" · "+snap.artist,r.f_artist,l.text_w),r.f_artist,snap.last_played?t.muted:t.text,"lm");
                return;
            }
            if(kind_==Levels) {ty=area.y-66;l.bar_y=area.y+area.height+14;}
            if(kind_==Hint) {
                std::string text;
                switch(snap.state) {
                case State::NotSetUp:text="Spotify ist nicht fertig eingerichtet";break;
                case State::LoggedOut:text="Bei Spotify anmelden: Einstellungen › Spotify";break;
                case State::Connecting:text=snap.error.empty()?"Verbinde mit Spotify …":snap.error;break;
                case State::Error:text=snap.error.empty()?"Spotify nicht erreichbar":snap.error;break;
                default:text="Es läuft gerade nichts – Wiedergabe in Spotify starten";break;
                }
                d.text(area.x+6,area.y+area.height/2,r.fit(d,text,r.f_time,area.width-12),r.f_time,t.muted,"lm");return;
            }
        }
        switch (kind_) {
        case Cover: {
            // Cover (oder dezenter Platzhalter)
            d.rounded_rectangle(l.cover_x, l.cover_y, l.cover_x + l.cover_size, l.cover_y + l.cover_size, 8, t.card);
            if (snap.cover && !snap.cover->empty()) {
                int px = std::max(1, pyround_i(l.cover_size * s));
                d.image(scaled(snap.cover, px, px), l.cover_x, l.cover_y);
            } else {
                d.text(l.cover_x + l.cover_size / 2, l.cover_y + l.cover_size / 2, "♪", r.font(40, true), t.muted, "mm");
            }
            break;
        }
        case Text: {
            d.text(l.text_x, ty, r.fit(d, snap.title, r.f_track, l.text_w), r.f_track, snap.last_played ? t.muted : t.text, "lm");
            d.text(l.text_x, ty + 28, r.fit(d, snap.artist, r.f_artist, l.text_w), r.f_artist, t.accent, "lm");
            if (!snap.album.empty() && (wide || ty + 52 < l.bar_y - 10))
                d.text(l.text_x, ty + 50, r.fit(d, snap.album, r.f_time, l.text_w), r.f_time, t.muted, "lm");
            break;
        }
        case Levels: {
            // Amplifier: Balken im freien Bereich zwischen Albumzeile und Fortschritt (nur Querformat, nur bei Wiedergabe)
            if (levels && !levels->empty() && wide && snap.playing) {
                const float ax = l.text_x, aw = l.text_w, ay0 = ty + 66, ay1 = l.bar_y - 14;
                const float ah = ay1 - ay0;
                if (ah >= 28) {
                    const int n = (int)levels->size();
                    const float gap = 3.f, bw = (aw - gap * (n - 1)) / n;
                    for (int i = 0; i < n; ++i) {
                        float v = std::clamp((*levels)[(size_t)i], 0.f, 1.f);
                        float bh = std::max(2.f, v * ah);
                        float x0 = ax + i * (bw + gap);
                        Color c = v > 0.85f ? t.accent : t.bar;
                        if (color == 1) {
                            uint8_t rgb[3];
                            audio::level_rgb(v, rgb);
                            c = Color{rgb[0], rgb[1], rgb[2]};
                        } else if (color == 2) {   // Verlauf im Design: Balken → Akzent → Heiß
                            auto mix = [](Color a, Color b, float k) {
                                return Color{uint8_t(a.r + (b.r - a.r) * k), uint8_t(a.g + (b.g - a.g) * k), uint8_t(a.b + (b.b - a.b) * k)};
                            };
                            c = v < 0.6f ? mix(t.bar, t.accent, v / 0.6f) : mix(t.accent, t.hot, (v - 0.6f) / 0.4f);
                        }
                        d.rounded_rectangle(x0, ay1 - bh, x0 + bw, ay1, std::min(2.f, bw / 2), c);
                    }
                    if (simulated) d.text(ax + aw, ay0 + 6, tr("simuliert"), r.font(11), t.muted, "rm");
                }
            }
            break;
        }
        case Progress: {
            // Fortschritt
            long long pos = spotify::live_progress(snap, now ? now : mono());
            float frac = snap.duration_ms > 0 ? std::min(1.f, (float)pos / snap.duration_ms) : 0.f;
            d.rounded_rectangle(l.text_x, l.bar_y, l.text_x + l.text_w, l.bar_y + 6, 3, t.line);
            if (frac > 0) d.rounded_rectangle(l.text_x, l.bar_y, l.text_x + std::max(6.f, l.text_w * frac), l.bar_y + 6, 3, t.bar);
            d.text(l.text_x, l.times_y, spotify::format_time(pos), r.f_time, t.muted, "lm");
            d.text(l.text_x + l.text_w, l.times_y, spotify::format_time(snap.duration_ms), r.f_time, t.muted, "rm");
            break;
        }
        case Buttons: {
            if (snap.controls) {   // Tasten nur, wenn Touch an ist – sonst wäre ein Tipp ohne Wirkung
                for (int i = 0; i < 3; ++i) {
                    float cx = l.btn_x[i], cy = l.btn_y, r = l.btn_r[i];
                    bool main = i == PLAY_PAUSE;
                    d.ellipse(cx - r, cy - r, cx + r, cy + r, main ? t.bar : t.card);
                    Color ink = main ? t.head_text : t.text;
                    float k = r * 0.42f;
                    if (i == PLAY_PAUSE && snap.playing) {
                        d.rectangle(cx - k * 0.8f, cy - k, cx - k * 0.2f, cy + k, ink);
                        d.rectangle(cx + k * 0.2f, cy - k, cx + k * 0.8f, cy + k, ink);
                    } else if (i == PLAY_PAUSE) {
                        d.polygon({{cx - k * 0.6f, cy - k}, {cx - k * 0.6f, cy + k}, {cx + k, cy}}, ink);
                    } else if (i == NEXT) {
                        d.polygon({{cx - k, cy - k}, {cx - k, cy + k}, {cx + k * 0.6f, cy}}, ink);
                        d.rectangle(cx + k * 0.7f, cy - k, cx + k, cy + k, ink);
                    } else {
                        d.polygon({{cx + k, cy - k}, {cx + k, cy + k}, {cx - k * 0.6f, cy}}, ink);
                        d.rectangle(cx - k, cy - k, cx - k * 0.7f, cy + k, ink);
                    }
                }
            }
            break;
        }
        case Hint: {
            switch (snap.state) {
            case State::NotSetUp: r.message(d, "Spotify ist nicht fertig eingerichtet"); break;
            case State::LoggedOut: r.message(d, "Bei Spotify anmelden: Einstellungen › Spotify"); break;
            case State::Connecting: r.message(d, snap.error.empty() ? "Verbinde mit Spotify …" : snap.error); break;
            case State::Error: r.message(d, snap.error.empty() ? "Spotify nicht erreichbar" : snap.error); break;
            default: r.message(d, "Es läuft gerade nichts – Wiedergabe in Spotify starten"); break;
            }
            break;
        }
        }
    }

private:
    inline static constexpr const char* names_[] = {"cover", "text", "pegel", "fortschritt", "tasten", "hinweis"};
    SpotifyRenderer& renderer_;
    Kind kind_;
    const spotify::Snapshot& snap_;
    double now_;
    const std::vector<float>* levels_;
    int color_;
    bool simulated_;
    std::string id_;
    bool arranged_;
};

Image SpotifyRenderer::render(const spotify::Snapshot& snap, double now, const std::vector<float>* levels, int color, bool simulated, std::time_t clock) {
    using spotify::State;
    const Theme& t = g_theme;
    std::vector<ContentBlock> content;
    std::vector<Platzierung> blocks;
    content.reserve(6);
    auto add = [&](ContentBlock::Kind kind) {
        content.emplace_back(*this, kind, snap, now, levels, color, simulated);
        const auto& block = content.back();
        blocks.push_back({&block, {block.id(), "spotify", {0, 0, w, h}, plugins::zones::Density::regular}});
    };
    switch (snap.state) {
    case State::NotSetUp:
    case State::LoggedOut:
    case State::Connecting:
    case State::Error:
        add(ContentBlock::Hint);
        break;
    case State::Idle:
        if (!snap.last_played) {
            add(ContentBlock::Hint);
            break;
        }
        [[fallthrough]];
    default:
        add(ContentBlock::Cover);
        add(ContentBlock::Text);
        add(ContentBlock::Levels);
        if (!snap.last_played) {
            add(ContentBlock::Progress);
            add(ContentBlock::Buttons);
        }
        break;
    }
    const std::string foot = spotify_footer(snap);
    return draw_framed({W, H, s, t.bg, [this, clock](Canvas& d) { header(d, clock, ""); },
                        [this, &foot](Canvas& d) { footer(d, fit(d, foot, f_small, w - 110)); }}, blocks);
}

bool SpotifyRenderer::uses_arrangement(const builtin::Overlay& overlay) const {
    return !builtin::is_standard(*builtin::find("spotify"),h>w?overlay.portrait.value_or(overlay.model):overlay.model,h>w);
}
plugins::zones::Plan SpotifyRenderer::arrangement(const builtin::Overlay& overlay) const {
    const auto& model=h>w?overlay.portrait.value_or(overlay.model):overlay.model;
    auto layout=plugins::edit::geometry(model);if(!layout) return {};
    return builtin::tile_plan(plugins::zones::plan({8,HEADER_H+2.f,w-16,h-HEADER_H-FOOTER_H-2.f},*layout,builtin::inputs(*builtin::find("spotify"),model),6),overlay);
}
BuiltinDrawOut SpotifyRenderer::render_arranged(const spotify::Snapshot& snap,const builtin::Overlay& overlay,
                                               double now,const std::vector<float>* levels,int color,bool simulated,std::time_t clock) {
    const auto& c=*builtin::find("spotify");
    if(!builtin::validate(c,overlay).empty() || !uses_arrangement(overlay)) return {render(snap,now,levels,color,simulated,clock),{}};
    const auto plan=arrangement(overlay);
    const bool live=snap.state==spotify::State::Playing || snap.state==spotify::State::Paused;
    const bool ready=live || (snap.state==spotify::State::Idle && snap.last_played);
    std::vector<ContentBlock> content;content.reserve(c.blocks.size());std::vector<Platzierung> blocks;
    // Zu viele Eingangsbalken werden nur im Raster auf die verfügbare Breite begrenzt.
    std::vector<float> bounded;
    for(const auto& b:plan.blocks) if(b.id=="spotify.pegel" && b.visible() && levels) {
        const auto n=std::min(levels->size(),size_t(std::max(1.f,std::floor((b.area.width-12+3)/5))));
        bounded.assign(levels->begin(),levels->begin()+n);
    }
    for(const auto& b:plan.blocks) for(size_t i=0;i<c.blocks.size();++i) if(b.id==c.blocks[i].id) {
        const auto kind=ContentBlock::Kind(i);
        if((!ready && kind!=ContentBlock::Hint) || (ready && kind==ContentBlock::Hint) ||
           (snap.last_played && (kind==ContentBlock::Progress || kind==ContentBlock::Buttons))) continue;
        content.emplace_back(*this,kind,snap,now,bounded.empty()?nullptr:&bounded,color,simulated,true);
        blocks.push_back({&content.back(),b});
    }
    const auto foot=spotify_footer(snap);std::vector<std::string> failed;BuiltinDrawOut out;
    out.image=draw_arranged({W,H,s,g_theme.bg,[this,clock](Canvas& d){header(d,clock,"");},
                            [this,&foot](Canvas& d){footer(d,fit(d,foot,f_small,w-110));}},blocks,&failed);
    auto add=[&](const plugins::zones::Rect& a,size_t item) {
        const int left=pyround_i(a.x*s),right=pyround_i((a.x+a.width)*s);
        const int top=pyround_i(a.y*s),bottom=pyround_i((a.y+a.height)*s);
        out.targets.push_back({{left,top,right-left,bottom-top},item});
    };
    for(const auto& b:plan.blocks) if(b.visible() && ready && std::find(failed.begin(),failed.end(),b.id)==failed.end()) {
        if(b.id=="spotify.cover" && snap.cover && !snap.cover->empty()) {
            const float side=std::min(b.area.width,b.area.height);
            add({b.area.x+(b.area.width-side)/2,b.area.y+(b.area.height-side)/2,side,side},COVER);
        }
        if(b.id=="spotify.tasten" && snap.controls && !snap.last_played) {
            const auto controls=spotify_controls(b.area);for(size_t i=0;i<controls.size();++i) add(controls[i],i);
        }
    }
    return out;
}

spotify::Snapshot demo_spotify() { return samples::spotify(); }
std::vector<Friend> demo_friends() { return samples::friends(); }
std::vector<StreamItem> demo_stream() { return samples::stream(); }
StreamLogos demo_stream_logos() { return samples::stream_logos(); }
std::vector<HaEntity> demo_ha() { return samples::ha(); }
std::vector<Bf6Player> demo_players() { return samples::players(); }

}  // namespace fl::render
