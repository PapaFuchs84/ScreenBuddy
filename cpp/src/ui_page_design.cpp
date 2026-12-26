// © 2026 FuchsLabs
// Farben & Design: ein Theme (FuchsLabs, Material, Cupertino, Fluent, Vice Sunset, Taktik-HUD oder an Windows angepasst),
// je Theme hell und dunkel, jede der neun Farben bei Bedarf einzeln anpassbar.
#include "ui_pages.h"

#include <algorithm>

#include "app.h"
#include "render.h"
#include "theme.h"
#include "util.h"

namespace fl::ui {
namespace {

namespace th = fl::theme;

Text color_name(const std::string& key) {
    if (key == "bg") return T(L"Hintergrund", L"Background");
    if (key == "card") return T(L"Karten", L"Cards");
    if (key == "line") return T(L"Linien", L"Lines");
    if (key == "header") return T(L"Kopfzeile & Balken", L"Header & bars");
    if (key == "accent") return T(L"Akzentschrift", L"Accent text");
    if (key == "text") return T(L"Schrift", L"Text");
    if (key == "muted") return T(L"Nebentext", L"Secondary text");
    if (key == "success") return T(L"Erfolg / online", L"Success / online");
    return T(L"Fehler / Warnung", L"Error / warning");
}

constexpr th::Style STYLES[] = {th::Style::FuchsLabs, th::Style::Material, th::Style::Cupertino,
                                th::Style::Fluent, th::Style::Vice, th::Style::Taktik};
constexpr int WINDOWS_INDEX = int(std::size(STYLES));

class DesignPage : public Page {
public:
    bool active(const ojson&) const override { return true; }
    PageInfo info() const override {
        return {"design", Group::General, T(L"Farben & Design", L"Colors & design"),
                T(L"Theme des Displays – jedes Theme hell oder dunkel, einzelne Farben bei Bedarf anpassen. Die Vorschau rechts zeigt die Wahl sofort",
                  L"Display theme – every theme light or dark, adjust single colors if you like. The preview shows your choice right away")};
    }
    void build(Host& host, Column& root) override {
        host_ = &host;
        previewing_ = again_ = false;
        visible_ = false;
        ++preview_generation_;
        const ojson& d = host.config().at("display");
        saved_ = th::sanitize_overrides(d.contains("theme_colors") ? d["theme_colors"] : ojson::object());
        edits_ = saved_;
        std::string key = th::normalize_key(d.value("theme", std::string(th::DEFAULT_ID)));
        if (key.empty()) key = th::DEFAULT_ID;
        int style_index = WINDOWS_INDEX;
        if (key != th::WINDOWS_ID)
            for (int i = 0; i < WINDOWS_INDEX; ++i) if (STYLES[i] == th::key_style(key)) style_index = i;
        Card* card = root.add<Card>(T(L"Theme", L"Theme"),
            T(L"Gilt für USB-Display, Bildschirm und Companion. Standard ist FuchsLabs. Jedes Theme gibt es hell und dunkel.",
              L"Applies to USB display, monitor and Companion. FuchsLabs is the default. Every theme comes in light and dark."));
        style_ = card->row<Combo>(T(L"Theme", L"Theme"), T(L"Formen, Farben und Schrift des Displays", L"Shapes, colors and type of the display"),
            std::vector<Text>{Text(L"FuchsLabs"), Text(L"Material"), Text(L"Cupertino"), Text(L"Fluent"), Text(L"Vice Sunset"), Text(L"Taktik-HUD"),
                              T(L"An Windows anpassen", L"Match Windows")}, style_index);
        style_->width = 300;
        style_->on_change = [this] { selection_changed(); };
        mode_ = card->row<Segment>(T(L"Modus", L"Mode"), T(L"Hell oder dunkel; bei „An Windows anpassen“ gibt Windows den Modus vor", L"Light or dark; “Match Windows” follows the Windows mode"),
                                   std::vector<Text>{T(L"Hell", L"Light"), T(L"Dunkel", L"Dark")}, th::key_dark(key) ? 1 : 0);
        mode_->on_change = [this] { selection_changed(); };
        info_ = card->add<Note>(Text(), Note::Info);
        editor_ = root.add<Card>();
        selection_changed();
    }
    void collect(Host&, ojson& patch) override {
        for (auto& [key, f] : fields_)
            if (!f->valid()) throw Invalid("Farbe als #RRGGBB eingeben / enter the color as #RRGGBB", f);
        patch["display"]["theme"] = selected_key();
        patch["display"]["theme_colors"] = th::sanitize_overrides(edits_);
    }
    void shown(Host&) override { visible_ = true; preview(); }
    void hidden(Host&) override {
        visible_ = false;
        again_ = false;
        ++preview_generation_;
    }

private:
    Host* host_ = nullptr;
    Combo* style_ = nullptr;
    Segment* mode_ = nullptr;
    Note *info_ = nullptr, *warn_ = nullptr;
    Card* editor_ = nullptr;
    std::vector<std::pair<std::string, ColorField*>> fields_;
    ojson saved_ = ojson::object(), edits_ = ojson::object();
    bool previewing_ = false, again_ = false, visible_ = false;
    uint64_t preview_generation_ = 0;

    std::string selected_key() const {
        if (!style_ || style_->index < 0 || style_->index >= WINDOWS_INDEX) return th::WINDOWS_ID;
        return th::theme_key(STYLES[style_->index], mode_ && mode_->index == 1);
    }

    void selection_changed() {
        const bool windows = selected_key() == th::WINDOWS_ID;
        mode_->enabled = !windows;
        update_info();
        rebuild_editor();
        host_->relayout();
        preview();
    }

    void update_info() {
        const std::string key = selected_key();
        if (key != th::WINDOWS_ID) { info_->visible = false; return; }
        const auto w = th::read_windows_settings();
        info_->visible = true;
        if (w.high_contrast) {
            info_->text = T(L"Windows-Kontrastdesign aktiv: Das Display nutzt die Systemfarben (Hintergrund, Text, Akzent). "
                            L"Es folgt Änderungen sofort; Kopfzeile und Balken verwenden dann die Akzentfarbe.",
                            L"Windows high-contrast mode is on: the display uses the system colors (background, text, accent). "
                            L"It follows changes right away; header and bars then use the accent color.");
        } else {
            std::wstring accent = w.has_accent ? widen(strprintf("#%02X%02X%02X", w.accent.r, w.accent.g, w.accent.b)) : L"–";
            info_->text = Text(std::wstring(L"Aktuell von Windows: ") + (w.light ? L"Hell" : L"Dunkel") + L" · Akzent " + accent +
                               L". Das Display folgt Änderungen live. Kopfzeile und Logo bleiben in der ScreenBuddy-Farbe; "
                               L"Text und Balken werden bei zu geringem Kontrast automatisch angepasst.",
                               std::wstring(L"Currently from Windows: ") + (w.light ? L"light" : L"dark") + L" · accent " + accent +
                               L". The display follows changes live. Header and logo keep the ScreenBuddy colour; "
                               L"text and bars are adjusted automatically when contrast is too low.");
        }
    }

    // ---------------------------------------------------------------- Farben
    static std::string hex_of(const th::Palette& p, const char* key) { return th::to_hex(*p.slot(key)); }
    std::string override_of(const ojson& source, const std::string& key, const char* color) const {
        if (source.contains(key) && source[key].is_object() && source[key].contains(color) && source[key][color].is_string())
            return source[key][color].get<std::string>();
        return {};
    }

    void rebuild_editor() {
        editor_->clear();
        fields_.clear();
        warn_ = nullptr;
        const std::string key = selected_key();
        const th::Palette base = th::resolve(key, ojson()).colors;
        editor_->title = T(L"Farben anpassen", L"Adjust colors");
        editor_->desc = T(L"Leer = Farbe des Themes. Eigene Werte als #RRGGBB oder über das Farbfeld; sie gelten nur für dieses Theme im gewählten Modus. "
                          L"Die Vorschau rechts zeigt Änderungen sofort, übernommen werden sie mit „Speichern & anwenden“.",
                          L"Empty = the theme's color. Own values as #RRGGBB or via the color box; they only apply to this theme in the chosen mode. "
                          L"The preview on the right shows changes right away; they are kept with “Save & apply”.");
        for (const char* ck : th::COLOR_KEYS) {
            ColorField* f = editor_->row<ColorField>(color_name(ck), Text(), override_of(edits_, key, ck));
            f->name = color_name(ck);
            f->fallback = hex_of(base, ck);
            f->field.original = widen(override_of(saved_, key, ck));
            const std::string color = ck;
            f->field.on_change = [this, f, key, color] { field_changed(key, color, f); };
            fields_.push_back({ck, f});
        }
        warn_ = editor_->add<Note>(Text(), Note::Info);
        auto row = editor_->add<ButtonRow>();
        row->add(T(L"Kontrast korrigieren", L"Fix contrast"), Button::Secondary, [this] { fix_contrast(); });
        row->add(T(L"Auf Theme zurücksetzen", L"Reset to theme"), Button::Ghost, [this] { reset_colors(); });
        update_warnings();
    }

    void field_changed(const std::string& key, const std::string& color, ColorField* f) {
        const std::string hex = f->hex();
        if (!f->valid()) { update_warnings(); return; }
        if (hex.empty()) {
            if (edits_.contains(key) && edits_[key].is_object()) {
                edits_[key].erase(color);
                if (edits_[key].empty()) edits_.erase(key);
            }
        } else {
            edits_[key][color] = hex;
        }
        update_warnings();
        host_->relayout();
        preview();
    }

    th::Palette current_palette() const { return th::resolve(selected_key(), edits_).colors; }

    void update_warnings() {
        if (!warn_) return;
        const bool bad = std::any_of(fields_.begin(), fields_.end(), [](auto& f) { return !f.second->valid(); });
        if (bad) {
            warn_->kind = Note::Warn;
            warn_->text = T(L"Bitte alle Farben als #RRGGBB eingeben oder leer lassen.", L"Please enter all colors as #RRGGBB or leave them empty.");
            return;
        }
        const auto warn = th::contrast_warnings(current_palette());
        if (warn.empty()) {
            warn_->kind = Note::Info;
            warn_->text = T(L"Alles gut lesbar. Die Schrift auf der Kopfzeile wählt die App selbst (Navy oder Weiß).",
                            L"Everything is easy to read. The app picks the header text color itself (navy or white).");
            return;
        }
        std::wstring de, en_;
        for (const auto& w : warn) {
            auto a = color_name(w.a), b = color_name(w.b);
            std::wstring ratio = widen(format_num(w.ratio, 1)), ratio_en = widen(strprintf("%.1f", w.ratio));
            de += (de.empty() ? L"" : L"; ") + a.de + L" auf " + b.de + L" (" + ratio + L":1)";
            en_ += (en_.empty() ? L"" : L"; ") + a.en + L" on " + b.en + L" (" + ratio_en + L":1)";
        }
        warn_->kind = Note::Warn;
        warn_->text = Text(L"Schwer lesbar: " + de + L". Mehr Unterschied zwischen hell und dunkel wählen oder „Kontrast korrigieren“.",
                           L"Hard to read: " + en_ + L". Choose more difference between light and dark, or use “Fix contrast”.");
    }

    void fix_contrast() {
        const th::Palette now = current_palette();
        const th::Palette fixed = th::correct_contrast(now);
        for (auto& [ck, f] : fields_)
            if (!(*fixed.slot(ck) == *now.slot(ck))) f->set_hex(th::to_hex(*fixed.slot(ck)));
        update_warnings();
        host_->relayout();
        preview();
    }

    void reset_colors() {
        edits_.erase(selected_key());
        rebuild_editor();
        host_->relayout();
        preview();
    }

    // Live-Vorschau im Vorschaubereich; läuft nie doppelt, Änderungen währenddessen lösen genau einen Folgeaufruf aus.
    void preview() {
        if (!visible_) return;
        for (auto& [ck, f] : fields_) if (!f->valid()) return;   // ungültige Eingabe: letzte Vorschau stehen lassen
        ojson display = {{"theme", selected_key()}, {"theme_colors", th::sanitize_overrides(edits_)}};
        if (previewing_) { again_ = true; return; }
        previewing_ = true;
        again_ = false;
        Host* h = host_;
        const auto generation = preview_generation_;
        h->run([this, h, display, generation]() -> std::function<void()> {
            auto frame = h->app().preview_theme(display);
            return [this, h, frame, generation] {
                previewing_ = false;
                if (visible_ && generation == preview_generation_ && frame) h->preview(frame);
                if (visible_ && again_) preview();
            };
        });
    }
};

}  // namespace

std::unique_ptr<Page> make_design_page() { return std::make_unique<DesignPage>(); }

}  // namespace fl::ui
