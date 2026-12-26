// © 2026 FuchsLabs
#include "gfx.h"
#include <tuple>

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <atomic>
#include <algorithm>
#include <cctype>`r`n#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <unordered_map>
#include <stdexcept>

#include "brand.h"
#include "i18n.h"
#include "util.h"
#include "resources.h"

using Microsoft::WRL::ComPtr;

namespace fl {

namespace {

ComPtr<ID2D1Factory> g_d2d;
ComPtr<IDWriteFactory> g_dw;
ComPtr<IWICImagingFactory> g_wic;
std::once_flag g_once;

void ensure_com() {
    thread_local bool done = false;
    if (!done) {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        done = true;
    }
}

void check(HRESULT hr, const char* what) {
    if (FAILED(hr)) throw std::runtime_error(strprintf("%s (0x%08X)", what, (unsigned)hr));
}

D2D1_COLOR_F col(Color c, float a = 1.f) { return D2D1::ColorF(c.r / 255.f, c.g / 255.f, c.b / 255.f, a); }

// Python rundet halbe Werte zur geraden Zahl (round(2.5) = 2) – für gleiche Lage wie Version 1.x
float pyround(float v) { return std::nearbyint(v); }

struct FontInfo {
    ComPtr<IDWriteTextFormat> fmt;
    float asc = 0, desc = 0;  // Pixel, beide positiv
};

std::mutex g_font_mutex;
std::map<std::tuple<bool, int, std::wstring>, FontInfo> g_fonts;

const FontInfo& font_info(const Font& f) {
    std::lock_guard lk(g_font_mutex);
    auto key = std::make_tuple(f.bold, (int)std::lround(f.size * 100), f.family);
    if (auto it = g_fonts.find(key); it != g_fonts.end()) return it->second;
    FontInfo fi;
    ComPtr<IDWriteFontCollection> coll;
    bool custom = false;
    if (f.family == L"Bangers") { coll = bangers_collection(); custom = coll != nullptr; }
    if (!coll) check(g_dw->GetSystemFontCollection(&coll, TRUE), "Schriften");
    // CI-Schrift für Titel, Namen, Zahlen: Bahnschrift SemiBold (ab Windows 10 dabei); sonst Segoe UI
    std::wstring family = !f.family.empty() ? f.family : f.bold ? L"Bahnschrift" : L"Segoe UI";
    DWRITE_FONT_WEIGHT weight = f.bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
    if (custom) weight = DWRITE_FONT_WEIGHT_NORMAL;
    float size = f.bold ? f.size + 1 : f.size;  // wie Version 1.x (Bahnschrift eine Stufe größer)
    UINT32 idx = 0;
    BOOL exists = FALSE;
    coll->FindFamilyName(family.c_str(), &idx, &exists);
    if (!exists) {
        family = L"Segoe UI";
        weight = f.family.empty() ? DWRITE_FONT_WEIGHT_BOLD : f.bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
        size = f.size;
        coll->FindFamilyName(family.c_str(), &idx, &exists);
    }
    if (exists) {
        ComPtr<IDWriteFontFamily> fam;
        ComPtr<IDWriteFont> font;
        if (SUCCEEDED(coll->GetFontFamily(idx, &fam)) &&
            SUCCEEDED(fam->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font))) {
            DWRITE_FONT_METRICS m;
            font->GetMetrics(&m);
            fi.asc = size * m.ascent / m.designUnitsPerEm;
            fi.desc = size * m.descent / m.designUnitsPerEm;
        }
    }
    if (fi.asc == 0) {
        fi.asc = size * 0.9f;
        fi.desc = size * 0.25f;
    }
    check(g_dw->CreateTextFormat(family.c_str(), custom && family == L"Bangers" ? coll.Get() : nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                 size, L"de-de", &fi.fmt),
          "Schriftformat");
    fi.fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    return g_fonts.emplace(key, std::move(fi)).first->second;
}

ComPtr<IDWriteTextLayout> layout(const std::wstring& w, const FontInfo& fi) {
    // Animated pages draw the same labels every frame; shaping them again each time was a large
    // share of the frame. Layouts are immutable here (no ranges, no wrapping changes), so a small
    // per-thread cache keyed by format and text is safe. The entry keeps its format alive, so a
    // recycled format pointer can never hit a stale layout.
    struct Entry { ComPtr<IDWriteTextFormat> fmt; ComPtr<IDWriteTextLayout> layout; };
    thread_local std::unordered_map<std::wstring, Entry> cache;
    const IDWriteTextFormat* fp = fi.fmt.Get();
    std::wstring key;
    key.assign(reinterpret_cast<const wchar_t*>(&fp), sizeof(fp) / sizeof(wchar_t));
    key += w;
    if (auto it = cache.find(key); it != cache.end()) return it->second.layout;
    ComPtr<IDWriteTextLayout> l;
    check(g_dw->CreateTextLayout(w.c_str(), (UINT32)w.size(), fi.fmt.Get(), 100000.f, 10000.f, &l), "Textlayout");
    if (cache.size() >= 1024) cache.clear();   // bounded: changing values (clock, counters) must not grow it forever
    cache.emplace(std::move(key), Entry{fi.fmt, l});
    return l;
}

// Read-only WIC view of an Image without copying it (the encoder pulls rows straight from the
// frame buffer). The image must outlive every use of the source; encode_jpeg() guarantees that.
class ImageSource final : public IWICBitmapSource {
public:
    explicit ImageSource(const Image& img) : img_(img) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IWICBitmapSource)) { *out = static_cast<IWICBitmapSource*>(this); AddRef(); return S_OK; }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { const ULONG r = --refs_; if (!r) delete this; return r; }
    HRESULT STDMETHODCALLTYPE GetSize(UINT* w, UINT* h) override {
        if (!w || !h) return E_INVALIDARG;
        *w = UINT(img_.w); *h = UINT(img_.h); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPixelFormat(WICPixelFormatGUID* f) override { if (!f) return E_INVALIDARG; *f = GUID_WICPixelFormat32bppPBGRA; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetResolution(double* x, double* y) override { if (!x || !y) return E_INVALIDARG; *x = *y = 96; return S_OK; }
    HRESULT STDMETHODCALLTYPE CopyPalette(IWICPalette*) override { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    HRESULT STDMETHODCALLTYPE CopyPixels(const WICRect* rc, UINT stride, UINT size, BYTE* dst) override {
        if (!dst) return E_INVALIDARG;
        const WICRect all{0, 0, img_.w, img_.h};
        const WICRect r = rc ? *rc : all;
        // Overflow-safe bounds: compare against the remaining extent, compute sizes in 64 bit.
        if (r.X < 0 || r.Y < 0 || r.Width < 0 || r.Height < 0 || r.X > img_.w || r.Y > img_.h ||
            r.Width > img_.w - r.X || r.Height > img_.h - r.Y) return E_INVALIDARG;
        const uint64_t row = uint64_t(r.Width) * 4;
        if (uint64_t(stride) < row || (r.Height > 0 && uint64_t(size) < uint64_t(stride) * uint64_t(r.Height - 1) + row)) return E_INVALIDARG;
        for (int y = 0; y < r.Height; ++y)
            std::memcpy(dst + size_t(y) * stride, img_.px.data() + size_t(r.Y + y) * img_.w + r.X, size_t(row));
        return S_OK;
    }
private:
    ~ImageSource() = default;
    const Image& img_;
    std::atomic<ULONG> refs_{1};
};

Image image_from(IWICBitmapSource* src) {
    UINT w = 0, h = 0;
    src->GetSize(&w, &h);
    Image out;
    out.w = (int)w;
    out.h = (int)h;
    out.px.resize(size_t(w) * h);
    WICRect r{0, 0, (INT)w, (INT)h};
    check(src->CopyPixels(&r, w * 4, (UINT)(out.px.size() * 4), (BYTE*)out.px.data()), "Bildpunkte");
    return out;
}

}  // namespace

// Bangers aus der EXE (RCDATA) als eigene Schriftsammlung laden (Windows 10 1703+); bei Fehlern nullptr.
IDWriteFontCollection* bangers_collection() {
    static std::once_flag once;
    static ComPtr<IDWriteFontCollection> coll;
    static ComPtr<IDWriteInMemoryFontFileLoader> loader;   // muss so lange leben wie die Sammlung
    std::call_once(once, [] {
        const auto data = res::get(res::BANGERS_TTF);
        if (data.empty() || !g_dw) return;
        ComPtr<IDWriteFactory5> f5;
        if (FAILED(g_dw.As(&f5))) return;
        if (FAILED(f5->CreateInMemoryFontFileLoader(&loader)) || FAILED(f5->RegisterFontFileLoader(loader.Get()))) { loader.Reset(); return; }
        ComPtr<IDWriteFontFile> file;
        ComPtr<IDWriteFontSetBuilder1> builder;
        ComPtr<IDWriteFontSet> set;
        ComPtr<IDWriteFontCollection1> c1;
        if (FAILED(loader->CreateInMemoryFontFileReference(f5.Get(), data.data(), (UINT32)data.size(), nullptr, &file)) ||
            FAILED(f5->CreateFontSetBuilder(&builder)) || FAILED(builder->AddFontFile(file.Get())) ||
            FAILED(builder->CreateFontSet(&set)) || FAILED(f5->CreateFontCollectionFromFontSet(set.Get(), &c1))) return;
        coll = c1;
    });
    return coll.Get();
}

Image::Image(int w_, int h_, Color c, uint8_t a) : w(w_), h(h_) {
    float fa = a / 255.f;
    uint32_t v = (uint32_t)a << 24 | (uint32_t)std::lround(c.r * fa) << 16 | (uint32_t)std::lround(c.g * fa) << 8 |
                 (uint32_t)std::lround(c.b * fa);
    px.assign(size_t(w) * h, v);
}

void gfx_init() {
    ensure_com();
    std::call_once(g_once, [] {
        D2D1_FACTORY_OPTIONS opt{};
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory), &opt, (void**)g_d2d.GetAddressOf()),
              "Direct2D");
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)g_dw.GetAddressOf()),
              "DirectWrite");
        check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic)), "WIC");
    });
}

// ---------- Bilder ----------
std::optional<Image> decode_image(const std::string& bytes) {
    ensure_com();
    if (bytes.size() < 12) return std::nullopt;
    auto b = (const unsigned char*)bytes.data();
    // Format selbst erkennen und nur diesen Decoder benutzen (keine weiteren installierten Codecs)
    GUID fmt;
    if (!memcmp(b, "\x89PNG\r\n\x1a\n", 8)) fmt = GUID_ContainerFormatPng;
    else if (b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF) fmt = GUID_ContainerFormatJpeg;
    else if (!memcmp(b, "GIF87a", 6) || !memcmp(b, "GIF89a", 6)) fmt = GUID_ContainerFormatGif;
    else if (!memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WEBP", 4)) fmt = GUID_ContainerFormatWebp;
    else return std::nullopt;
    try {
        ComPtr<IWICStream> st;
        check(g_wic->CreateStream(&st), "Stream");
        check(st->InitializeFromMemory((BYTE*)bytes.data(), (DWORD)bytes.size()), "Stream");
        ComPtr<IWICBitmapDecoder> dec;
        check(g_wic->CreateDecoder(fmt, nullptr, &dec), "Decoder");
        check(dec->Initialize(st.Get(), WICDecodeMetadataCacheOnDemand), "Decoder");
        ComPtr<IWICBitmapFrameDecode> frame;
        check(dec->GetFrame(0, &frame), "Frame");
        UINT w = 0, h = 0;
        frame->GetSize(&w, &h);
        if (w == 0 || h == 0 || w > 4096 || h > 4096) return std::nullopt;  // Schutz vor Riesenbildern
        ComPtr<IWICFormatConverter> conv;
        check(g_wic->CreateFormatConverter(&conv), "Konverter");
        check(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                               WICBitmapPaletteTypeCustom),
              "Konverter");
        return image_from(conv.Get());
    } catch (const std::exception& e) {
        LOGD("gfx", "Bild nicht lesbar: %s", e.what());
        return std::nullopt;
    }
}

std::string encode_png(const Image& img) {
    ensure_com();
    ComPtr<IStream> stream;
    check(CreateStreamOnHGlobal(nullptr, TRUE, &stream), "Stream");
    ComPtr<IWICBitmapEncoder> enc;
    check(g_wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc), "PNG");
    check(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache), "PNG");
    ComPtr<IWICBitmapFrameEncode> frame;
    check(enc->CreateNewFrame(&frame, nullptr), "PNG");
    check(frame->Initialize(nullptr), "PNG");
    check(frame->SetSize(img.w, img.h), "PNG");
    bool opaque = true;
    for (uint32_t p : img.px)
        if ((p >> 24) != 255) { opaque = false; break; }
    WICPixelFormatGUID pf = opaque ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
    check(frame->SetPixelFormat(&pf), "PNG");
    ComPtr<IWICBitmapSource> bmp;
    bmp.Attach(new ImageSource(img));   // read straight from the image, no full-frame WIC copy
    ComPtr<IWICFormatConverter> conv;
    check(g_wic->CreateFormatConverter(&conv), "Konverter");
    check(conv->Initialize(bmp.Get(), pf, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "Konverter");
    check(frame->WriteSource(conv.Get(), nullptr), "PNG");
    check(frame->Commit(), "PNG");
    check(enc->Commit(), "PNG");
    HGLOBAL hg = nullptr;
    GetHGlobalFromStream(stream.Get(), &hg);
    STATSTG stat{};
    stream->Stat(&stat, STATFLAG_NONAME);
    std::string out((size_t)stat.cbSize.QuadPart, '\0');
    void* p = GlobalLock(hg);
    memcpy(out.data(), p, out.size());
    GlobalUnlock(hg);
    return out;
}

std::string encode_jpeg(const Image& img, float quality) {
    // Companion-App: Vollbild als JPEG (WIC-JPEG-Encoder nimmt 24 bpp BGR; Alpha fällt weg, die Seiten sind deckend)
    ensure_com();
    ComPtr<IStream> stream;
    check(CreateStreamOnHGlobal(nullptr, TRUE, &stream), "Stream");
    ComPtr<IWICBitmapEncoder> enc;
    check(g_wic->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc), "JPEG");
    check(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache), "JPEG");
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> props;
    check(enc->CreateNewFrame(&frame, &props), "JPEG");
    PROPBAG2 opt{};
    opt.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
    VARIANT v{};  // entspricht VariantInit (ohne oleaut32)
    v.vt = VT_R4;
    v.fltVal = quality < 0.f ? 0.f : quality > 1.f ? 1.f : quality;
    check(props->Write(1, &opt, &v), "JPEG-Qualität");
    check(frame->Initialize(props.Get()), "JPEG");
    check(frame->SetSize(img.w, img.h), "JPEG");
    WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
    check(frame->SetPixelFormat(&pf), "JPEG");
    ComPtr<IWICBitmapSource> src;
    src.Attach(new ImageSource(img));   // no full-frame copy into a WIC bitmap
    ComPtr<IWICFormatConverter> conv;
    check(g_wic->CreateFormatConverter(&conv), "Konverter");
    check(conv->Initialize(src.Get(), pf, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "Konverter");
    check(frame->WriteSource(conv.Get(), nullptr), "JPEG");
    check(frame->Commit(), "JPEG");
    check(enc->Commit(), "JPEG");
    HGLOBAL hg = nullptr;
    GetHGlobalFromStream(stream.Get(), &hg);
    STATSTG stat{};
    stream->Stat(&stat, STATFLAG_NONAME);
    std::string out((size_t)stat.cbSize.QuadPart, '\0');
    void* p = GlobalLock(hg);
    memcpy(out.data(), p, out.size());
    GlobalUnlock(hg);
    return out;
}

Image resize(const Image& img, int w, int h) {
    ensure_com();
    if (img.w == w && img.h == h) return img;
    ComPtr<IWICBitmapSource> bmp;
    bmp.Attach(new ImageSource(img));   // read straight from the image, no full-frame WIC copy
    ComPtr<IWICBitmapScaler> sc;
    check(g_wic->CreateBitmapScaler(&sc), "Skalierer");
    // Verkleinern: Fant (flächenmittelnd, wie Lanczos sauber ohne Moiré); Vergrößern: hochwertig kubisch
    auto mode = (w < img.w && h < img.h) ? WICBitmapInterpolationModeFant : WICBitmapInterpolationModeHighQualityCubic;
    check(sc->Initialize(bmp.Get(), w, h, mode), "Skalierer");
    return image_from(sc.Get());
}

namespace {
const Image& takt_scene_source() {
    static std::once_flag once;
    static Image scene;
    std::call_once(once, [] {
        const auto bytes = res::get(res::TAKTIK_SCENE_JPG);
        if (auto decoded = decode_image(std::string(bytes))) scene = std::move(*decoded);
    });
    return scene;
}

Image scene_crop(const Image& source, int x, int y, int w, int h, int out_w, int out_h) {
    if (source.empty() || w < 1 || h < 1 || out_w < 1 || out_h < 1) return {};
    x = std::clamp(x, 0, source.w - 1); y = std::clamp(y, 0, source.h - 1);
    w = std::clamp(w, 1, source.w - x); h = std::clamp(h, 1, source.h - y);
    Image crop(w, h);
    for (int row = 0; row < h; ++row)
        std::copy_n(source.px.data() + size_t(y + row) * source.w + x, w, crop.px.data() + size_t(row) * w);
    return resize(crop, out_w, out_h);
}

Image scene_cover(const Image& source, int w, int h, float focus_x, float focus_y) {
    if (source.empty() || w < 1 || h < 1) return {};
    const double scale = std::max(double(w) / source.w, double(h) / source.h);
    const int cw = std::clamp(int(std::lround(w / scale)), 1, source.w);
    const int ch = std::clamp(int(std::lround(h / scale)), 1, source.h);
    const int x = std::clamp(int(std::lround(focus_x * source.w - cw / 2.0)), 0, source.w - cw);
    const int y = std::clamp(int(std::lround(focus_y * source.h - ch / 2.0)), 0, source.h - ch);
    return scene_crop(source, x, y, cw, ch, w, h);
}

void scene_shade(Image& image, float left_alpha, float middle_alpha = 0, bool top_gradient = false) {
    for (int y = 0; y < image.h; ++y) for (int x = 0; x < image.w; ++x) {
        float a = left_alpha;
        if (top_gradient) a *= std::max(0.f, 1.f - float(y) / std::max(1, image.h) / .45f);
        else if (middle_alpha >= 0) {
            const float p = float(x) / std::max(1, image.w);
            a = p <= .33f ? left_alpha + (middle_alpha - left_alpha) * (p / .33f)
                          : p >= .55f ? 0.f : middle_alpha * (1.f - (p - .33f) / .22f);
        }
        auto& p = image.px[size_t(y) * image.w + x];
        const unsigned r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
        const unsigned na = unsigned(std::clamp(a, 0.f, 1.f) * 255.f + .5f);
        const unsigned nr = (r * (255 - na) + 10 * na + 127) / 255;
        const unsigned ng = (g * (255 - na) + 16 * na + 127) / 255;
        const unsigned nb = (b * (255 - na) + 22 * na + 127) / 255;
        p = 0xff000000u | (nr << 16) | (ng << 8) | nb;
    }
}

template<class Create>
std::shared_ptr<const Image> cached_scene(std::map<std::pair<int, int>, std::shared_ptr<const Image>>& cache, std::mutex& mutex, int w, int h, Create create) {
    std::lock_guard lock(mutex);
    // Wenige Groessen im Betrieb (Display, Companion, Vorschau); begrenzt, damit Kachel-/Editorgroessen den Speicher nicht fuellen.
    if (auto it = cache.find({w, h}); it != cache.end()) return it->second;
    if (cache.size() >= 8) cache.clear();
    return cache.emplace(std::pair{w, h}, std::make_shared<const Image>(create())).first->second;
}
}

std::shared_ptr<const Image> taktik_scene_background(int w, int h) {
    static std::mutex mutex;
    static std::map<std::pair<int, int>, std::shared_ptr<const Image>> cache;
    return cached_scene(cache, mutex, w, h, [=] {
        auto image = scene_cover(takt_scene_source(), w, h, .665f, .5f);
        scene_shade(image, .78f, -1.f);
        return image;
    });
}

std::shared_ptr<const Image> taktik_scene_header(int w, int h) {
    static std::mutex mutex;
    static std::map<std::pair<int, int>, std::shared_ptr<const Image>> cache;
    return cached_scene(cache, mutex, w, h, [=] {
        const auto& source = takt_scene_source();
        auto image = scene_crop(source, int(source.w * .08f), int(source.h * .355f), int(source.w * .86f),
                                std::max(1, int(source.w * .86f * h / std::max(1, w))), w, h);
        scene_shade(image, .94f, .66f);
        if (!image.empty()) {
            const int line = std::clamp(h / 12, 2, 4);
            for (int y = h - line; y < h; ++y) for (int x = 0; x < w; ++x)
                image.px[size_t(y) * w + x] = 0xff10181eu;
            for (int y = h - line; y < h; ++y) for (int x = 0; x < w / 5; ++x)
                image.px[size_t(y) * w + x] = 0xffff9142u;
        }
        return image;
    });
}

std::shared_ptr<const Image> taktik_scene_intro(int w, int h) {
    static std::mutex mutex;
    static std::map<std::pair<int, int>, std::shared_ptr<const Image>> cache;
    return cached_scene(cache, mutex, w, h, [=] {
        auto image = scene_cover(takt_scene_source(), w, h, .665f, .5f);
        scene_shade(image, .7f, 0, true);
        return image;
    });
}

Image thumbnail(const Image& img, int max_w, int max_h) {
    if (img.w <= max_w && img.h <= max_h) return img;
    double r = std::min((double)max_w / img.w, (double)max_h / img.h);
    return resize(img, std::max(1, (int)std::lround(img.w * r)), std::max(1, (int)std::lround(img.h * r)));
}

void paste(Image& dst, const Image& src, int x, int y) {
    int start_y = std::max(0, -y);
    int end_y = std::min(src.h, dst.h - y);
    if (start_y >= end_y) return;

    int start_x = std::max(0, -x);
    int end_x = std::min(src.w, dst.w - x);
    if (start_x >= end_x) return;

    size_t copy_pixels = (size_t)(end_x - start_x);
    for (int yy = start_y; yy < end_y; ++yy) {
        int ty = y + yy;
        std::memcpy(&dst.px[size_t(ty) * dst.w + (x + start_x)],
                    &src.px[size_t(yy) * src.w + start_x],
                    copy_pixels * sizeof(uint32_t));
    }
}

// ---------- FuchsLabs-Zeichen und ScreenBuddy-Kachel (Richtlinie „Rute“) ----------
namespace {
#include "brand_marks.inc"

// Minimaler SVG-Pfadleser: M L H V C A z (absolut) sowie h (relativ), mehr braucht brand_marks.inc nicht.
struct PathReader {
    const char* p;
    bool num(float& v) {
        while (*p == ' ' || *p == ',') ++p;
        char* end = nullptr;
        v = std::strtof(p, &end);
        if (end == p) return false;
        p = end;
        return true;
    }
};

ComPtr<ID2D1PathGeometry> build_path(const char* d, float ox, float oy, float k, bool filled) {
    ComPtr<ID2D1PathGeometry> g;
    g_d2d->CreatePathGeometry(&g);
    ComPtr<ID2D1GeometrySink> sink;
    g->Open(&sink);
    PathReader r{d};
    float cx = 0, cy = 0;
    bool open = false;
    auto P = [&](float x, float y) { return D2D1::Point2F(ox + x * k, oy + y * k); };
    char cmd = 0;
    while (true) {
        while (*r.p == ' ' || *r.p == ',') ++r.p;
        if (!*r.p) break;
        if (std::isalpha((unsigned char)*r.p)) cmd = *r.p++;
        float a, b, c, e, f, h2;
        switch (cmd) {
        case 'M':
            if (open) sink->EndFigure(D2D1_FIGURE_END_OPEN);
            r.num(cx); r.num(cy);
            sink->BeginFigure(P(cx, cy), filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
            open = true; cmd = 'L'; break;
        case 'L': r.num(cx); r.num(cy); sink->AddLine(P(cx, cy)); break;
        case 'H': r.num(cx); sink->AddLine(P(cx, cy)); break;
        case 'h': r.num(a); cx += a; sink->AddLine(P(cx, cy)); break;
        case 'V': r.num(cy); sink->AddLine(P(cx, cy)); break;
        case 'C':
            r.num(a); r.num(b); r.num(c); r.num(e); r.num(f); r.num(h2);
            sink->AddBezier(D2D1::BezierSegment(P(a, b), P(c, e), P(f, h2)));
            cx = f; cy = h2; break;
        case 'A': {
            float rx, ry, rot, large, sweep, x, y;
            r.num(rx); r.num(ry); r.num(rot); r.num(large); r.num(sweep); r.num(x); r.num(y);
            sink->AddArc(D2D1::ArcSegment(P(x, y), D2D1::SizeF(rx * k, ry * k), rot,
                                          sweep != 0 ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                                          large != 0 ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
            cx = x; cy = y; break;
        }
        case 'z': case 'Z':
            if (open) { sink->EndFigure(D2D1_FIGURE_END_CLOSED); open = false; }
            ++r.p; break;
        default: ++r.p; break;
        }
    }
    if (open) sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    return g;
}

Color unpack(unsigned v) { return Color{(uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; }

// gs/gx/gy: Gruppentransformation der SVG-Vorlage (scale/translate), k: Pixel je SVG-Einheit.
template <size_t N>
void draw_ops(ID2D1RenderTarget* rt, const MarkOp (&ops)[N], float ox, float oy, float k, float gs, float gx, float gy,
              const Color* recolor = nullptr) {
    ComPtr<ID2D1StrokeStyle> round_style, butt_style;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    g_d2d->CreateStrokeStyle(sp, nullptr, 0, &round_style);
    sp.startCap = sp.endCap = sp.dashCap = D2D1_CAP_STYLE_FLAT;
    g_d2d->CreateStrokeStyle(sp, nullptr, 0, &butt_style);
    for (const MarkOp& op : ops) {
        auto g = build_path(op.d, ox + gx * k, oy + gy * k, k * gs, op.fill != 0);
        if (op.fill) {
            ComPtr<ID2D1SolidColorBrush> br;
            rt->CreateSolidColorBrush(col(recolor ? *recolor : unpack(op.fill)), &br);
            rt->FillGeometry(g.Get(), br.Get());
        }
        if (op.stroke && op.sw > 0) {
            ComPtr<ID2D1SolidColorBrush> br;
            rt->CreateSolidColorBrush(col(unpack(op.stroke)), &br);
            rt->DrawGeometry(g.Get(), br.Get(), op.sw * k * gs, op.round_cap ? round_style.Get() : butt_style.Get());
        }
    }
}

// badge = ScreenBuddy-Kachel (App-Icon), sonst nur das FuchsLabs-Zeichen in der Markenfarbe.
void draw_fox(ID2D1RenderTarget* rt, float x, float y, int size, bool badge) {
    float s = (float)size;
    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (badge) {
        ComPtr<ID2D1SolidColorBrush> br;
        rt->CreateSolidColorBrush(col(brand::KACHEL), &br);
        float r = s * 0.22f;
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + s, y + s), r, r), br.Get());
        draw_ops(rt, SCREENBUDDY_OPS, x, y, s / 100.f, 0.66f, 18.5f, 16.5f);
    } else {
        // viewBox des Zeichens: 8 -2 94 102
        float k = s / 102.f;
        draw_ops(rt, ZEICHEN_OPS, x + (s - 94 * k) / 2 - 8 * k, y + 2 * k, k, 1.f, 0.f, 0.f);
    }
}
}  // namespace
// ---------- Leinwand ----------
struct Canvas::Impl {
    int w, h;
    ComPtr<IWICBitmap> bmp;
    ComPtr<ID2D1RenderTarget> rt;
    struct BrushEntry {
        uint32_t color = 0;
        ComPtr<ID2D1SolidColorBrush> brush;
    };
    BrushEntry brushes[16]{};
    int brush_count = 0, next_evict = 0;
    int clips = 0;  // offene clip_push()-Aufrufe
    bool done = false;
    bool ok = true;  // false after a failed EndDraw: the surface is not pooled again

    ID2D1SolidColorBrush* brush(Color c) {
        uint32_t k = (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | (uint32_t)c.b;
        for (int i = 0; i < brush_count; ++i) {
            if (brushes[i].color == k) return brushes[i].brush.Get();
        }
        ComPtr<ID2D1SolidColorBrush> b;
        rt->CreateSolidColorBrush(col(c), &b);
        if (!b) return nullptr;
        // Cache voll: ältesten Eintrag ersetzen, damit der Cache den Pinsel weiter besitzt (sonst Zeiger auf zerstörten Pinsel)
        const int slot = brush_count < 16 ? brush_count++ : next_evict++ % 16;
        brushes[slot] = {k, b};
        return brushes[slot].brush.Get();
    }
    ComPtr<ID2D1Bitmap> bitmap(const Image& img) {
        ComPtr<ID2D1Bitmap> b;
        auto props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        check(rt->CreateBitmap(D2D1::SizeU(img.w, img.h), img.px.data(), img.w * 4, props, &b), "Bitmap");
        return b;
    }
};

// Per-thread pool of finished drawing surfaces (WIC bitmap + render target + brushes).
// Animated views redraw the same sizes many times per second; recreating a 4-megapixel
// software target for every frame cost more than drawing into it. Bounded by pixel count.
namespace {
constexpr size_t POOL_PIXEL_LIMIT = 3ull * 2560 * 1600;
thread_local std::vector<std::unique_ptr<Canvas::Impl>> t_pool;
struct WindowState { int pw = 0, ph = 0, x = 0, y = 0, w = 0, h = 0; bool active = false, used = false; };
thread_local WindowState t_window;
}

CanvasWindow::CanvasWindow(int page_w, int page_h, int x, int y, int w, int h) {
    // Only a proper sub-rectangle inside the page; anything else leaves canvases untouched.
    const bool valid = w > 0 && h > 0 && x >= 0 && y >= 0 && x + w <= page_w && y + h <= page_h;
    t_window = {page_w, page_h, x, y, w, h, valid, false};
}
CanvasWindow::~CanvasWindow() { t_window = {}; }
bool CanvasWindow::used() const { return t_window.used; }

Canvas::Canvas(int w, int h, float s, Color bg, uint8_t bg_alpha) : s_(s) {
    gfx_init();
    float ox = 0, oy = 0;
    if (t_window.active && !t_window.used && w == t_window.pw && h == t_window.ph) {
        ox = float(t_window.x); oy = float(t_window.y); w = t_window.w; h = t_window.h;
        t_window.used = true;
    }
    const auto origin = D2D1::Matrix3x2F::Translation(-ox, -oy);
    for (auto it = t_pool.begin(); it != t_pool.end(); ++it)
        if ((*it)->w == w && (*it)->h == h) { d_ = std::move(*it); t_pool.erase(it); break; }
    if (d_) {
        d_->clips = 0;
        d_->done = false;
        d_->rt->SetTransform(origin);
        d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    } else {
        d_ = std::make_unique<Impl>();
        d_->w = w;
        d_->h = h;
        check(g_wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &d_->bmp), "Bild");
        auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                                                  D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                                                  96.f, 96.f);
        check(g_d2d->CreateWicBitmapRenderTarget(d_->bmp.Get(), props, &d_->rt), "Zeichenfläche");
        // Graustufen-Glättung: das Display hat keine Subpixel, ClearType gäbe Farbsäume
        d_->rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        ComPtr<IDWriteRenderingParams> rp;
        if (SUCCEEDED(g_dw->CreateCustomRenderingParams(1.8f, 0.5f, 0.f, DWRITE_PIXEL_GEOMETRY_FLAT,
                                                        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &rp)))
            d_->rt->SetTextRenderingParams(rp.Get());
        d_->rt->SetTransform(origin);
    }
    d_->rt->BeginDraw();
    d_->rt->Clear(col(bg, bg_alpha / 255.f));
}

Canvas::~Canvas() {
    if (!d_) return;
    bool ok = true;
    if (!d_->done) {
        while (d_->clips > 0) clip_pop();
        ok = SUCCEEDED(d_->rt->EndDraw());   // D2DERR_RECREATE_TARGET etc.: do not reuse
    }
    size_t pooled = 0;
    for (const auto& entry : t_pool) pooled += size_t(entry->w) * entry->h;
    const size_t mine = size_t(d_->w) * d_->h;
    if (ok && d_->ok && pooled + mine <= POOL_PIXEL_LIMIT) t_pool.push_back(std::move(d_));
}

void Canvas::rectangle(float x0, float y0, float x1, float y1, Color fill) {
    float s = s_;
    if (s != 1) { x0 = pyround(x0 * s); y0 = pyround(y0 * s); x1 = pyround(x1 * s); y1 = pyround(y1 * s); }
    if (x1 < x0 || y1 < y0) return;
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    d_->rt->FillRectangle(D2D1::RectF(std::floor(x0), std::floor(y0), std::floor(x1) + 1, std::floor(y1) + 1),
                          d_->brush(fill));
}

void Canvas::rounded_rectangle(float x0, float y0, float x1, float y1, float radius, Color fill) {
    float s = s_;
    if (s != 1) {
        x0 = pyround(x0 * s); y0 = pyround(y0 * s); x1 = pyround(x1 * s); y1 = pyround(y1 * s);
        if (radius) radius = std::max(1.f, pyround(radius * s));
    }
    if (x1 < x0 || y1 < y0) return;
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float r = std::min(radius, std::min(x1 - x0 + 1, y1 - y0 + 1) / 2);
    d_->rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0, y0, x1 + 1, y1 + 1), r, r), d_->brush(fill));
}

void Canvas::ellipse(float x0, float y0, float x1, float y1, Color fill) {
    float s = s_;
    if (s != 1) { x0 = pyround(x0 * s); y0 = pyround(y0 * s); x1 = pyround(x1 * s); y1 = pyround(y1 * s); }
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float rx = (x1 + 1 - x0) / 2, ry = (y1 + 1 - y0) / 2;
    d_->rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x0 + rx, y0 + ry), rx, ry), d_->brush(fill));
}

void Canvas::ellipse_outline(float x0, float y0, float x1, float y1, Color c, float width) {
    float s = s_;
    if (s != 1) {
        x0 = pyround(x0 * s); y0 = pyround(y0 * s); x1 = pyround(x1 * s); y1 = pyround(y1 * s);
        width = std::max(1.f, pyround(width * s));
    }
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float rx = (x1 + 1 - x0) / 2, ry = (y1 + 1 - y0) / 2;  // Pillow zeichnet den Rand innerhalb des Rechtecks
    d_->rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x0 + rx, y0 + ry), rx - width / 2, ry - width / 2), d_->brush(c),
                        width);
}

void Canvas::line(const std::vector<PointF>& in, Color c, float width) {
    if (in.size() < 2) return;
    float s = s_;
    std::vector<PointF> scaled;
    if (s != 1) {
        scaled = in;
        for (auto& p : scaled) { p.x = pyround(p.x * s); p.y = pyround(p.y * s); }
        width = std::max(1.f, pyround(width * s));
    }
    const std::vector<PointF>& pts = s != 1 ? scaled : in;
    // Waagerechte/senkrechte Strecken pixelgenau wie Pillow (Pixelreihe einschließlich Endpunkt)
    if (pts.size() == 2 && (pts[0].x == pts[1].x || pts[0].y == pts[1].y)) {
        float half = std::floor((width - 1) / 2);
        float xa = std::min(pts[0].x, pts[1].x), xb = std::max(pts[0].x, pts[1].x);
        float ya = std::min(pts[0].y, pts[1].y), yb = std::max(pts[0].y, pts[1].y);
        d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        D2D1_RECT_F r = pts[0].y == pts[1].y
                            ? D2D1::RectF(std::floor(xa), std::floor(ya) - half, std::floor(xb) + 1, std::floor(ya) - half + width)
                            : D2D1::RectF(std::floor(xa) - half, std::floor(ya), std::floor(xa) - half + width, std::floor(yb) + 1);
        d_->rt->FillRectangle(r, d_->brush(c));
        return;
    }
    // Glowing wires stroke the same path several times in a row (wide halo, then core): the
    // geometry of the previous call is reused when the points match, and the stroke style is
    // created once per thread instead of per line.
    thread_local std::vector<PointF> last_pts;
    thread_local ComPtr<ID2D1PathGeometry> last_geometry;
    thread_local ComPtr<ID2D1StrokeStyle> style;
    const bool same = last_geometry && last_pts.size() == pts.size() &&
                      std::equal(pts.begin(), pts.end(), last_pts.begin(), [](const PointF& a, const PointF& b) { return a.x == b.x && a.y == b.y; });
    if (!same) {
        ComPtr<ID2D1PathGeometry> g;
        g_d2d->CreatePathGeometry(&g);
        ComPtr<ID2D1GeometrySink> sink;
        g->Open(&sink);
        sink->BeginFigure(D2D1::Point2F(pts[0].x + .5f, pts[0].y + .5f), D2D1_FIGURE_BEGIN_HOLLOW);
        for (size_t i = 1; i < pts.size(); ++i) sink->AddLine(D2D1::Point2F(pts[i].x + .5f, pts[i].y + .5f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        last_geometry = g;
        last_pts = pts;
    }
    if (!style)
        g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                                             D2D1_LINE_JOIN_ROUND),
                                 nullptr, 0, &style);
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    d_->rt->DrawGeometry(last_geometry.Get(), d_->brush(c), width, style.Get());
}

void Canvas::polygon(const std::vector<PointF>& in, Color fill) {
    if (in.size() < 3) return;
    float s = s_;
    ComPtr<ID2D1PathGeometry> g;
    g_d2d->CreatePathGeometry(&g);
    ComPtr<ID2D1GeometrySink> sink;
    g->Open(&sink);
    auto P = [&](const PointF& p) {
        float x = s != 1 ? pyround(p.x * s) : p.x, y = s != 1 ? pyround(p.y * s) : p.y;
        return D2D1::Point2F(x + .5f, y + .5f);
    };
    sink->BeginFigure(P(in[0]), D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 1; i < in.size(); ++i) sink->AddLine(P(in[i]));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    d_->rt->FillGeometry(g.Get(), d_->brush(fill));
}

float Canvas::textlength(const std::string& text, const Font& f) {
    std::string t = tr(text);
    if (t.empty()) return 0;
    auto& fi = font_info(f);
    auto l = layout(widen(t), fi);
    DWRITE_TEXT_METRICS m;
    l->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace / s_;
}

void Canvas::text(float x, float y, const std::string& text, const Font& f, Color c, const char* anchor) {
    std::string t = tr(text);
    if (t.empty()) return;
    auto& fi = font_info(f);
    auto l = layout(widen(t), fi);
    DWRITE_TEXT_METRICS m;
    l->GetMetrics(&m);
    DWRITE_LINE_METRICS lm;
    UINT32 n = 0;
    l->GetLineMetrics(&lm, 1, &n);
    float px = x * s_, py = y * s_;
    float wdt = m.widthIncludingTrailingWhitespace;
    if (anchor[0] == 'm') px -= wdt / 2;
    else if (anchor[0] == 'r') px -= wdt;
    float baseline;  // Grundlinie in Pixeln
    switch (anchor[1]) {
        case 'm': baseline = py + (fi.asc - fi.desc) / 2; break;
        case 's': baseline = py; break;
        case 'd': baseline = py - fi.desc; break;
        default: baseline = py + fi.asc; break;  // 'a': Oberkante der Oberlängen
    }
    d_->rt->DrawTextLayout(D2D1::Point2F(px, baseline - lm.baseline), l.Get(), d_->brush(c),
                           D2D1_DRAW_TEXT_OPTIONS_NONE);
}

void Canvas::image(const Image& img, float x, float y, float opacity) {
    if (img.empty()) return;
    auto b = d_->bitmap(img);
    float px = pyround(x * s_), py = pyround(y * s_);
    d_->rt->DrawBitmap(b.Get(), D2D1::RectF(px, py, px + img.w, py + img.h), opacity,
                       D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}

void Canvas::round_image(const Image& img, float x, float y, int dsz, float opacity) {
    if (img.empty()) return;
    Image resized;
    if (img.w != dsz || img.h != dsz) resized = resize(img, dsz, dsz);
    auto b = d_->bitmap(resized.empty() ? img : resized);
    float px = pyround(x * s_), py = pyround(y * s_);
    ComPtr<ID2D1BitmapBrush> br;
    check(d_->rt->CreateBitmapBrush(b.Get(), &br), "Pinsel");
    br->SetTransform(D2D1::Matrix3x2F::Translation(px, py));
    br->SetOpacity(opacity);
    d_->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float r = dsz / 2.f;
    d_->rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px + r, py + r), r, r), br.Get());
}

void Canvas::fox(float x, float y, int size, bool badge) {
    draw_fox(d_->rt.Get(), pyround(x * s_), pyround(y * s_), size, badge);
}

void Canvas::clip_push(float x0, float y0, float x1, float y1) {
    if (d_->done) return;
    float s = s_;
    // Umgekehrte Grenzen in logischen Koordinaten erkennen, bevor gerundet wird: die Rundung (z. B. 25/24 bei Skalierung 0,5)
    // kann sie sonst zu einem nichtleeren Rechteck machen.
    const bool reversed_x = x1 < x0, reversed_y = y1 < y0;
    if (s != 1) { x0 = pyround(x0 * s); y0 = pyround(y0 * s); x1 = pyround(x1 * s); y1 = pyround(y1 * s); }
    // wie rectangle(): ganze Pixel, x1/y1 eingeschlossen; ein leeres oder umgekehrtes Rechteck clippt alles weg
    const float right = std::max(std::floor(x0), std::floor(x1) + 1), bottom = std::max(std::floor(y0), std::floor(y1) + 1);
    d_->rt->PushAxisAlignedClip(D2D1::RectF(std::floor(x0), std::floor(y0), reversed_x || x1 < x0 ? std::floor(x0) : right,
                                            reversed_y || y1 < y0 ? std::floor(y0) : bottom),
                                D2D1_ANTIALIAS_MODE_ALIASED);
    ++d_->clips;
}

void Canvas::clip_pop() {
    if (d_->done || d_->clips <= 0) return;
    d_->rt->PopAxisAlignedClip();
    --d_->clips;
}

int Canvas::clip_depth() const { return d_->done ? 0 : d_->clips; }

Image Canvas::finish() {
    if (!d_->done) {
        while (d_->clips > 0) clip_pop();
        d_->ok = SUCCEEDED(d_->rt->EndDraw());
        d_->done = true;
    }
    // Copy straight out of the locked surface: one pass, instead of zero-filling a new
    // buffer and letting CopyPixels overwrite it (the zero fill alone is a full-frame write).
    {
        WICRect r{0, 0, d_->w, d_->h};
        ComPtr<IWICBitmapLock> lock;
        UINT stride = 0, size = 0;
        BYTE* data = nullptr;
        if (SUCCEEDED(d_->bmp->Lock(&r, WICBitmapLockRead, &lock)) && SUCCEEDED(lock->GetStride(&stride)) &&
            SUCCEEDED(lock->GetDataPointer(&size, &data)) && data && stride == UINT(d_->w) * 4 &&
            size >= size_t(d_->w) * d_->h * 4) {
            Image out;
            out.w = d_->w;
            out.h = d_->h;
            const auto* px = reinterpret_cast<const uint32_t*>(data);
            out.px.assign(px, px + size_t(d_->w) * d_->h);
            return out;
        }
    }
    return image_from(d_->bmp.Get());
}

Image fox_image(int size, bool badge) {
    Canvas c(size, size, 1, {0, 0, 0}, 0);
    c.fox(0, 0, size, badge);
    return c.finish();
}

}  // namespace fl
