// © 2026 FuchsLabs – FuchsDeck: Tastenraster zeichnen (Entwurf 480×320), eingebaute Symbole, eigene PNG/GIF.
#include "deck_view.h"
#include "i18n.h"
#include "render.h"
#include "util.h"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace fl::deck {
namespace {
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;

// ---------- eigene Bilder ----------
constexpr size_t image_bytes_limit = 4 * 1024 * 1024;
constexpr unsigned image_side_limit = 512, frame_limit = 64;

struct Media {
    std::vector<Image> frames;   // auf höchstens 128 px verkleinert
    std::vector<double> ends;    // Ende je Bild in Sekunden ab Start
    fs::file_time_type written{};
};

unsigned metadata(IWICMetadataQueryReader* reader, const wchar_t* name) {
    PROPVARIANT value;
    PropVariantInit(&value);
    unsigned out = 0;
    if (reader && SUCCEEDED(reader->GetMetadataByName(name, &value))) {
        if (value.vt == VT_UI1) out = value.bVal;
        else if (value.vt == VT_UI2) out = value.uiVal;
    }
    PropVariantClear(&value);
    return out;
}

// GIF-Einzelbilder zusammensetzen (Teilbilder, Transparenz, „auf Hintergrund zurücksetzen“).
bool decode_gif(const std::string& bytes, Media& media) {
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
        FAILED(wic->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(bytes.data())), static_cast<DWORD>(bytes.size()))) ||
        FAILED(wic->CreateDecoder(GUID_ContainerFormatGif, nullptr, &decoder)) ||
        FAILED(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand)))
        return false;
    ComPtr<IWICMetadataQueryReader> global;
    decoder->GetMetadataQueryReader(&global);
    const unsigned width = metadata(global.Get(), L"/logscrdesc/Width"), height = metadata(global.Get(), L"/logscrdesc/Height");
    UINT count = 0;
    decoder->GetFrameCount(&count);
    if (!width || !height || width > image_side_limit || height > image_side_limit || !count) return false;
    std::vector<uint32_t> screen(size_t(width) * height, 0);
    double end = 0;
    for (UINT i = 0; i < count && i < frame_limit; ++i) {
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        ComPtr<IWICMetadataQueryReader> local;
        UINT w = 0, h = 0;
        if (FAILED(decoder->GetFrame(i, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h ||
            w > image_side_limit || h > image_side_limit || FAILED(wic->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                         WICBitmapPaletteTypeCustom)))
            return false;
        std::vector<uint32_t> part(size_t(w) * h);
        if (FAILED(converter->CopyPixels(nullptr, w * 4, static_cast<UINT>(part.size() * 4), reinterpret_cast<BYTE*>(part.data()))))
            return false;
        frame->GetMetadataQueryReader(&local);
        const unsigned left = metadata(local.Get(), L"/imgdesc/Left"), top = metadata(local.Get(), L"/imgdesc/Top");
        const unsigned disposal = metadata(local.Get(), L"/grctlext/Disposal");
        const unsigned delay = metadata(local.Get(), L"/grctlext/Delay");
        const auto before = disposal == 3 ? screen : std::vector<uint32_t>();
        for (unsigned y = 0; y < h && top + y < height; ++y)
            for (unsigned x = 0; x < w && left + x < width; ++x)
                if (const auto pixel = part[size_t(y) * w + x]; pixel >> 24) screen[size_t(top + y) * width + left + x] = pixel;
        Image image(int(width), int(height), Color{}, 0);
        image.px = screen;
        media.frames.push_back(thumbnail(image, 128, 128));
        end += std::max(delay, 5u) / 100.0;
        media.ends.push_back(end);
        if (disposal == 2)
            for (unsigned y = 0; y < h && top + y < height; ++y)
                for (unsigned x = 0; x < w && left + x < width; ++x) screen[size_t(top + y) * width + left + x] = 0;
        else if (disposal == 3) screen = before;
    }
    return !media.frames.empty();
}

std::shared_ptr<const Media> load_media(const fs::path& path) {
    static std::mutex mutex;
    static std::map<std::wstring, std::shared_ptr<const Media>> cache;
    std::error_code ec;
    const auto written = fs::last_write_time(path, ec);
    if (ec) return nullptr;
    std::lock_guard lock(mutex);
    if (const auto it = cache.find(path.wstring()); it != cache.end() && it->second->written == written) return it->second;
    auto media = std::make_shared<Media>();
    media->written = written;
    const auto size = fs::file_size(path, ec);
    const auto attr = GetFileAttributesW(path.c_str());
    if (!ec && size <= image_bytes_limit && attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_REPARSE_POINT)) {
        std::string bytes(static_cast<size_t>(size), '\0');
        std::ifstream in(path, std::ios::binary);
        if (in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
            if (bytes.starts_with("GIF8")) {
                if (!decode_gif(bytes, *media)) media->frames.clear();
            } else if (auto image = decode_image(bytes)) {
                media->frames.push_back(thumbnail(*image, 128, 128));
            }
        }
    }
    if (cache.size() >= 64) cache.clear();
    cache[path.wstring()] = media;
    return media;
}

// ---------- eingebaute Symbole (Koordinaten 0…24) ----------
struct Pen {
    Canvas& c;
    float x, y, u;   // linke obere Ecke und Einheit
    Color color;
    PointF at(float px, float py) const { return {x + px * u, y + py * u}; }
    void line(std::initializer_list<std::pair<float, float>> points) const {
        std::vector<PointF> out;
        for (const auto& [px, py] : points) out.push_back(at(px, py));
        c.line(out, color, 2 * u);
        for (const auto& p : out) c.ellipse(p.x - u, p.y - u, p.x + u - 1, p.y + u - 1, color);   // runde Enden wie im Entwurf
    }
    void circle(float cx, float cy, float r) const {
        c.ellipse_outline(x + (cx - r) * u, y + (cy - r) * u, x + (cx + r) * u, y + (cy + r) * u, color, 2 * u);
    }
    void dot(float cx, float cy, float r, Color fill) const {
        c.ellipse(x + (cx - r) * u, y + (cy - r) * u, x + (cx + r) * u, y + (cy + r) * u, fill);
    }
    void box(float x0, float y0, float x1, float y1) const {
        line({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}});
    }
};

void icon(const Pen& p, const std::string& name, Effect effect, double now) {
    if (effect == Effect::bars || name == "bars") {
        for (int i = 0; i < 4; ++i) {
            const float level = effect == Effect::bars ? .6f + .4f * float(std::sin(now * 7 + i * 1.9)) : 1.f;
            p.c.rectangle(p.x + (3 + 5 * i) * p.u, p.y + (20 - 16 * level) * p.u, p.x + (6 + 5 * i) * p.u, p.y + 20 * p.u, p.color);
        }
        return;
    }
    if (name == "mic") { p.line({{9, 5}, {10, 3}, {14, 3}, {15, 5}, {15, 12}, {14, 14}, {10, 14}, {9, 12}, {9, 5}});
        p.line({{5, 11}, {6, 15}, {9, 17.5f}, {15, 17.5f}, {18, 15}, {19, 11}}); p.line({{12, 18}, {12, 21}}); }
    else if (name == "camera") { p.box(3, 6, 16, 18); p.line({{16, 10}, {21, 7}, {21, 17}, {16, 14}}); }
    else if (name == "rocket") { p.line({{9, 13}, {11, 8}, {15, 4}, {20, 3}, {19, 9}, {15, 13}, {10, 15}, {9, 13}});
        p.circle(15, 8, 1.5f); p.line({{9, 16}, {5, 19}, {4, 21}}); }
    else if (name == "record") { p.circle(12, 12, 9); p.dot(12, 12, 4, p.color); }
    else if (name == "clip") { p.circle(6, 6, 3); p.circle(6, 18, 3); p.line({{8, 8}, {20, 19}}); p.line({{8, 16}, {20, 5}}); }
    else if (name == "screen") { p.box(3, 4, 21, 16); p.line({{8, 21}, {16, 21}}); p.line({{12, 16}, {12, 21}}); }
    else if (name == "chat") { p.line({{4, 5}, {20, 5}, {20, 16}, {10, 16}, {5, 20}, {5, 16}, {4, 16}, {4, 5}}); }
    else if (name == "light") { p.circle(12, 9, 6); p.line({{9, 18}, {15, 18}}); p.line({{10, 21}, {14, 21}}); }
    else if (name == "gamepad") { p.line({{7, 7}, {17, 7}, {21, 9}, {22, 13}, {21, 17}, {17, 18}, {7, 18}, {3, 17}, {2, 13}, {3, 9}, {7, 7}});
        p.line({{7, 10}, {7, 15}}); p.line({{4.5f, 12.5f}, {9.5f, 12.5f}}); p.dot(16, 11, 1.2f, p.color); p.dot(18, 14, 1.2f, p.color); }
    else if (name == "volume_down" || name == "volume_up" || name == "volume") {
        p.line({{4, 9}, {8, 9}, {13, 5}, {13, 19}, {8, 15}, {4, 15}, {4, 9}});
        if (name == "volume") { p.line({{16, 9}, {22, 15}}); p.line({{22, 9}, {16, 15}}); }
        else p.line({{16, 12}, {22, 12}});
        if (name == "volume_up") p.line({{19, 9}, {19, 15}}); }
    else if (name == "web") { p.circle(12, 12, 9); p.line({{3, 12}, {21, 12}}); p.line({{12, 3}, {9, 7}, {8, 12}, {9, 17}, {12, 21}, {15, 17}, {16, 12}, {15, 7}, {12, 3}}); }
    else if (name == "text") { p.line({{5, 6}, {5, 4}, {19, 4}, {19, 6}}); p.line({{12, 4}, {12, 20}}); p.line({{9, 20}, {15, 20}}); }
    else if (name == "lock") { p.box(5, 11, 19, 20); p.line({{8, 11}, {8, 7}, {10, 4}, {14, 4}, {16, 7}, {16, 11}}); }
    else if (name == "back") { p.line({{11, 6}, {5, 12}, {11, 18}}); p.line({{5, 12}, {19, 12}}); }
    else if (name == "folder") { p.line({{3, 6}, {9, 6}, {11, 8}, {21, 8}, {21, 19}, {3, 19}, {3, 6}}); }
    else if (name == "play") { p.line({{7, 4}, {19, 12}, {7, 20}, {7, 4}}); }
    else if (name == "keyboard") { p.box(2, 6, 22, 18); p.line({{7, 15}, {17, 15}});
        for (float kx = 6; kx <= 18; kx += 4) p.dot(kx, 10, 1, p.color); }
    else if (name == "app") { p.box(4, 4, 20, 20); p.line({{4, 9}, {20, 9}}); }
    else { p.circle(12, 12, 8); }
}

std::string default_icon(const Key& key) {
    switch (key.action.type) {
        case Type::program: return "app";
        case Type::url: return "web";
        case Type::hotkey: return "keyboard";
        case Type::text: return "text";
        case Type::media:
            return key.action.target == "volume_up" || key.action.target == "volume_down" ? key.action.target
                 : key.action.target == "mute" ? "volume" : key.action.target == "mic_mute" ? "mic" : "play";
        case Type::home_assistant: return "light";
        case Type::macro: return "rocket";
        case Type::folder: return "folder";
        case Type::back: return "back";
        default: return "";
    }
}

Color mix(Color a, Color b, double t) {
    auto channel = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(std::lround(x + (y - x) * t)); };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}

constexpr Color black{0, 0, 0}, white{255, 255, 255};

// Verlauf in abgerundeter Fläche: waagrechte Streifen, je Streifen per Clip begrenzt.
void shaded(Canvas& c, float x0, float y0, float x1, float y1, float radius, Color top, Color bottom) {
    constexpr int bands = 20;
    const float step = (y1 - y0 + 1) / bands;
    for (int i = 0; i < bands; ++i) {
        const float a = std::floor(y0 + i * step), b = i + 1 == bands ? y1 : std::floor(y0 + (i + 1) * step) - 1;
        if (b < a) continue;
        c.clip_push(x0, a, x1, b);
        c.rounded_rectangle(x0, y0, x1, y1, radius, mix(top, bottom, double(i) / (bands - 1)));
        c.clip_pop();
    }
}

std::string fitted(Canvas& c, std::string text, const Font& font, float width) {
    if (c.textlength(text, font) <= width) return text;
    while (!text.empty()) {
        // ganze UTF-8-Zeichen entfernen
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
        if (!text.empty()) text.pop_back();
        if (c.textlength(text + "…", font) <= width) break;
    }
    return text + "…";
}

// Hintergrund mit Kopfleiste ändert sich nur etwa minütlich: nicht bei jedem Animationsbild neu zeichnen.
std::shared_ptr<const Image> page_base(int w, int h, const std::string& title, const std::string& clock, const std::string& notice) {
    struct Entry { std::string key; std::shared_ptr<const Image> image; };
    static std::mutex lock;
    static std::vector<Entry> cache;   // wenige Einträge: je Gerätegröße einer
    const auto key = std::to_string(w) + "x" + std::to_string(h) + "/" + std::to_string(render::theme_revision()) + "/" +
                     i18n::tr(title) + "\n" + clock + "\n" + i18n::tr(notice);
    std::lock_guard guard(lock);
    for (const auto& entry : cache)
        if (entry.key == key) return entry.image;
    Canvas head(w, h, render::scale_for(w, h), render::theme().bg);
    render::Renderer(w, h, title).header_clock(head, clock, notice);
    if (cache.size() >= 6) cache.erase(cache.begin());
    cache.push_back({key, std::make_shared<const Image>(head.finish())});
    return cache.back().image;
}

}  // namespace

DrawOutput draw(const Session& session, const DrawInput& in) {
    DrawOutput out;
    const Deck& deck = *in.deck;
    const auto& theme = render::theme();
    // Der Entwurf (480×320) füllt die Zielfläche; Schrift und Symbole folgen der kleineren Achse.
    const float sx = in.width / 480.f, sy = in.height / 320.f, s = std::min(sx, sy);
    Canvas c(in.width, in.height, 1.f, theme.bg);
    const auto style = theme.style;
    // Tastenform und Schrift folgen dem Design wie die übrigen Seiten.
    const float corner = style == fl::theme::Style::Taktik ? 3.f : style == fl::theme::Style::Fluent ? 8.f
        : style == fl::theme::Style::Cupertino ? 12.f : style == fl::theme::Style::Material ? 20.f
        : style == fl::theme::Style::Vice ? 16.f : 14.f;
    const auto styled = [style](float size, bool bold) {
        Font font{size, bold};
        if (style != fl::theme::Style::FuchsLabs && style != fl::theme::Style::Taktik)
            font.family = style == fl::theme::Style::Material ? L"Roboto" : style == fl::theme::Style::Fluent ? L"Segoe UI Variable" : L"Segoe UI";
        return font;
    };

    const auto folder_id = session.folder(in.view, deck.id);
    const Folder* folder = folder_id.empty() ? nullptr : deck.folder(folder_id);
    const auto& keys = folder ? folder->keys : deck.keys;

    // Gemeinsame Kopfleiste aller Seiten (Farbband, Vice-Szene, Taktik-Hintergrund).
    c.image(*page_base(in.width, in.height, folder ? deck.name + " › " + folder->name : deck.name, in.clock, in.notice), 0, 0);

    const float icon_size = (deck.columns == 3 ? 56.f : deck.columns == 4 ? 40.f : 34.f) * s;
    const float font_size = (deck.columns == 3 ? 15.f : deck.columns == 4 ? 12.f : 11.f) * s;
    for (int slot = 0; slot < deck.columns * deck.rows; ++slot) {
        const auto r = key_rect(deck, slot, in.width, in.height);
        const auto found = std::find_if(keys.begin(), keys.end(), [slot](const Key& k) { return k.slot == slot; });
        const float x0 = float(r.x), y0 = float(r.y), x1 = float(r.x + r.w - 1), y1 = float(r.y + r.h - 1);
        const float depth = std::max(3.f, std::round(7 * s));   // Höhe des Tastensockels
        if (found == keys.end()) {
            // leerer Platz: vertiefte Fassung
            c.rounded_rectangle(x0, y0, x1, y1, corner * s, mix(theme.bg, white, .09));
            c.rounded_rectangle(x0, y0, x1, y1 - 2 * s, corner * s, mix(theme.bg, black, .45));
            c.rounded_rectangle(x0 + 2 * s, y0 + 3 * s, x1 - 2 * s, y1 - 2 * s, std::max(1.f, corner - 2) * s, mix(theme.bg, black, .14));
            continue;
        }
        const Key& key = *found;
        const KeyStatus status = in.status ? in.status(key) : KeyStatus{};
        const bool armed = session.armed(in.view, deck.id, slot, in.now);
        const bool flash = session.flashing(in.view, deck.id, slot, in.now);

        Color face = status.on ? theme.bar : theme.card;
        if (key.effect == Effect::pulse) {
            face = mix(face, theme.bar, .12 + .12 * std::sin(in.now * 4));
            out.animating = true;
        }
        const Color ink = status.on ? fl::theme::readable_on(face) : theme.text;
        const float push = flash ? depth - 2 * s : 0;           // gedrückt: Kappe sinkt in den Sockel
        const float top = y0 + push, bottom = y1 - depth + push;
        // Fassung/Schatten, Sockelflanke, dann die Kappe mit Lichtkante und Wölbung
        c.rounded_rectangle(x0, y0 + depth, x1, y1 + 2 * s, (corner + 1) * s, mix(theme.bg, black, .55));
        const bool dim = face.r * 3 + face.g * 6 + face.b < 900;   // dunkle Kappe: Flanke heller, sonst unsichtbar
        shaded(c, x0, top + depth, x1, y1, corner * s, mix(face, dim ? white : black, .30), mix(face, dim ? white : black, dim ? .12 : .52));
        const bool ring = armed || flash || status.muted;
        // Vice und Taktik: Tastenkante in der Akzentfarbe des Designs.
        const bool tinted = style == fl::theme::Style::Vice || style == fl::theme::Style::Taktik;
        const Color edge = !ring ? (tinted ? mix(face, theme.accent, .6) : mix(face, white, .34))
            : status.muted && !armed && !flash ? theme.hot : theme.bar;
        const float rim = ring ? 2.5f * s : 1.5f * s;
        c.rounded_rectangle(x0, top, x1, bottom, corner * s, edge);
        shaded(c, x0 + rim, top + rim, x1 - rim, bottom - (ring ? rim : 1), std::max(0.f, corner * s - rim),
               mix(face, white, flash ? .02 : .14), mix(face, black, flash ? .20 : .10));

        const Font label = styled(font_size, true);
        const bool has_label = armed || !key.label.empty();
        const float size = std::min(icon_size, r.h - depth - (has_label ? font_size + 12 * s : 10 * s));
        const float ix = x0 + (r.w - size) / 2;
        float iy = top + (r.h - depth - size - (has_label ? font_size + 5 * s : 0)) / 2;
        std::shared_ptr<const Media> media;
        if (!key.image.empty()) media = load_media(in.directory / widen(key.image));
        if (media && !media->frames.empty()) {
            size_t frame = 0;
            if (media->frames.size() > 1 && media->ends.back() > 0) {
                const double at = std::fmod(in.now, media->ends.back());
                while (frame + 1 < media->ends.size() && at >= media->ends[frame]) ++frame;
                out.animating = true;
            }
            const auto& source = media->frames[frame];
            const double scale = size / std::max(source.w, source.h);
            const auto image = resize(source, std::max(1, int(source.w * scale)), std::max(1, int(source.h * scale)));
            c.image(image, x0 + (r.w - image.w) / 2.f, iy + (size - image.h) / 2);
        } else {
            Color color = status.muted ? theme.hot : status.on ? ink : theme.text;
            if (key.effect == Effect::blink) {
                color = mix(face, color, .35 + .65 * (.5 + .5 * std::cos(in.now * 5.2)));
                out.animating = true;
            }
            float grow = 1;
            if (key.effect == Effect::flame) {
                grow = 1 + .08f * float(std::sin(in.now * 9));
                color = mix(theme.bar, theme.warn, .5 + .5 * std::sin(in.now * 9));
                out.animating = true;
            }
            if (key.effect == Effect::bars) {
                color = theme.bar;
                out.animating = true;
            }
            const float drawn = size * grow;
            icon(Pen{c, ix - (drawn - size) / 2, iy - (drawn - size) / 2, drawn / 24, color},
                 key.icon.empty() ? default_icon(key) : key.icon, key.effect, in.now);
        }
        if (has_label)
            c.text(x0 + r.w / 2.f, bottom - 6 * s - font_size / 2,
                   fitted(c, armed ? tr("Nochmal tippen") : key.label, label, r.w - 8 * s), label,
                   armed ? theme.bar : ink, "mm");
        if (key.action.type == Type::folder)
            c.polygon({{x1 - 20 * s, top + 7 * s}, {x1 - 7 * s, top + 7 * s}, {x1 - 7 * s, top + 20 * s}}, theme.bar);
        const double progress = session.progress(in.view, deck.id, slot, in.now);
        if (progress >= 0) {
            c.rectangle(x0 + 10 * s, bottom - 4 * s, x0 + 10 * s + float((r.w - 20 * s) * progress), bottom - 1 * s, theme.bar);
            out.animating = true;
        }
        if (status.running) c.ellipse(x1 - 14 * s, top + 7 * s, x1 - 7 * s, top + 14 * s, theme.down);

        if (armed || flash) out.next_deadline = in.now + .2;
        if (in.tapped) {
            touch::ArrangedTarget target;
            target.rect_px = {r.x, r.y, r.w, r.h};
            target.action = [tapped = in.tapped, key] { tapped(key); };
            out.page.targets.push_back(std::move(target));
        }
    }
    if (in.pages > 1) {
        const int pages = std::min(in.pages, 16);
        float x = in.width / 2.f - (pages * 12 + 12) * s / 2;
        const float y = in.height - 9 * sy;
        for (int i = 0; i < pages; ++i) {
            const float width = (i == in.page ? 18 : 6) * s;
            c.rounded_rectangle(x, y - 3 * s, x + width, y + 3 * s, 3 * s, i == in.page ? theme.bar : theme.line);
            x += width + 6 * s;
        }
    }
    out.page.image = c.finish();
    return out;
}

}  // namespace fl::deck
