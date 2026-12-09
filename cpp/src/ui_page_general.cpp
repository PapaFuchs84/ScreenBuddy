// © 2026 FuchsLabs
// Ansicht: Übersicht, Anzeige, Seiten & Reihenfolge.
#include "deck_store.h"
#include "ui_pages.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <setupapi.h>
#include <shellapi.h>

#include "app.h"
#include "native_settings.h"
#include "output.h"
#include "output_config.h"
#include "ui_logic.h"
#include "util.h"

namespace fl::ui {
namespace {

class OverviewPage : public Page {
public:
    PageInfo info() const override {
        return {"overview", Group::General, T(L"Übersicht", L"Overview"),
                T(L"Zustand von Display, Quellen und Verbindungen", L"Status of display, sources and connections")};
    }
    bool active(const ojson&) const override { return true; }
    void build(Host& host, Column& root) override {
        host_ = &host;
        tiles_ = root.add<Tiles>();
        tiles_->name = T(L"Kennzahlen", L"Key figures");
        Card* conn = root.add<Card>(T(L"Verbindungen", L"Connections"), T(L"Wird jede Sekunde aktualisiert.", L"Refreshed every second."));
        static const char* keys[] = {"discord", "steam", "xbox", "psn", "homeassistant", "spotify"};
        static const wchar_t* names[] = {L"Discord", L"Steam", L"Xbox", L"PlayStation", L"Home Assistant", L"Spotify"};
        for (int i = 0; i < 6; ++i) {
            states_[i] = conn->row<Label>(Text(names[i]), Text(), T(L"…", L"…"), Font::Small, Label::Muted);
            states_[i]->wrap = true;
            keys_[i] = keys[i];
        }
        Card* jump = root.add<Card>(T(L"Schnellzugriff", L"Shortcuts"));
        auto row = jump->add<ButtonRow>();
        Host* h = &host;
        row->add(T(L"🖥  Anzeige", L"🖥  Display"), Button::Secondary, [h] { h->navigate("display"); });
        row->add(T(L"🗂  Seiten & Reihenfolge", L"🗂  Pages & order"), Button::Secondary, [h] { h->navigate("pages"); });
        row->add(T(L"📊  Seiten", L"📊  Pages"), Button::Secondary, [h] { h->navigate("system"); });
        row->add(Text(L"📱  Companion"), Button::Secondary, [h] { h->navigate("companion"); });
        row->add(Text(L"🧩  Plugins"), Button::Secondary, [h] { h->navigate("plugins"); });
        // Anleitung (Deutsch/Englisch) und Plugin-Werkstatt laufen im lokalen Server dieser App
        const int ui_port = host.config().at("ui").value("port", 8765);
        auto open_local = [h, ui_port](const std::wstring& path) {
            ShellExecuteW(h->window(), L"open", (L"http://127.0.0.1:" + std::to_wstring(ui_port) + path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        };
        row->add(T(L"📖  Anleitung (DE)", L"📖  Guide (German)"), Button::Secondary, [open_local] { open_local(L"/anleitung?lang=de"); });
        row->add(T(L"📖  Anleitung (EN)", L"📖  Guide (English)"), Button::Secondary, [open_local] { open_local(L"/anleitung?lang=en"); });
        row->add(T(L"🛠  Plugin-Werkstatt", L"🛠  Plugin workshop"), Button::Secondary, [open_local] { open_local(L"/plugin-werkstatt"); });
        Card* setup = root.add<Card>(T(L"Einrichtung in 3 Schritten", L"Set up in 3 steps"),
            T(L"Wähle die Ausgabe, richte deine Inhalte ein und bestimme die Seiten auf dem Display.",
              L"Choose an output, set up your content, then choose the pages shown on the display."));
        auto steps = setup->add<ButtonRow>();
        steps->add(T(L"1 · Ausgabe wählen", L"1 · Choose output"), Button::Secondary,
            [h] { h->navigate("display"); });
        steps->add(T(L"2 · Seiten einrichten", L"2 · Set up pages"), Button::Secondary,
            [h] { h->navigate("system"); });
        steps->add(T(L"3 · Seiten wählen", L"3 · Choose pages"), Button::Secondary,
            [h] { h->navigate("pages"); });
        root.add<Note>(T(L"Änderungen werden erst mit „Speichern & anwenden“ übernommen; ScreenBuddy startet dafür kurz neu. "
                         L"Strg+S speichert ebenfalls.",
                         L"Changes take effect with “Save & apply”; ScreenBuddy restarts briefly. Ctrl+S saves as well."));
        update(host.status());
    }
    void tick(Host&, const Status& s) override { update(s); }
private:
    Host* host_ = nullptr;
    Tiles* tiles_ = nullptr;
    Label* states_[6]{};
    const char* keys_[6]{};
    void update(const Status& s) {
        const ojson& cfg = host_->config();
        int sources = 0;
        for (const auto& k : config::PAGES) if (flag(cfg, k.c_str(), "enabled")) ++sources;
        int pages = cfg.at("display").at("visible_pages").is_array() ? int(cfg.at("display").at("visible_pages").size()) : 0;
        std::wstring size = s.size.first > 0 ? std::to_wstring(s.size.first) + L"×" + std::to_wstring(s.size.second) : L"–";
        tiles_->tiles = {
            {s.valid ? (s.display_ok ? T(L"Verbunden", L"Connected") : T(L"Getrennt", L"Offline")) : Text(L"…"), Text(L"Display")},
            {Text(size), T(L"Auflösung", L"Resolution")},
            {Text(std::to_wstring(sources) + L" / " + std::to_wstring(config::PAGES.size())), T(L"Aktive Quellen", L"Active sources")},
            {Text(std::to_wstring(pages)), T(L"Seiten auf dem Display", L"Pages on the display")},
        };
        for (int i = 0; i < 6; ++i) {
            if (!states_[i]) continue;
            Label::Tone tone = Label::Muted;
            ojson c = s.connections.is_object() && s.connections.contains(keys_[i]) ? s.connections.at(keys_[i]) : ojson();
            states_[i]->text = s.valid ? connection_text(c, tone) : T(L"Wird geladen …", L"Loading …");
            states_[i]->tone = tone;
        }
        host_->surface().relayout();
    }
};

// Unsichtbarer Wächter: meldet Änderungen am Ausgabemodell (Hinzufügen, Entfernen, Reihenfolge, Felder anderer Geräte)
// als ungespeichert, auch wenn die gerade gebauten Editor-Widgets sie nicht mehr selbst zählen.
class ModelDirty : public Widget {
public:
    std::function<bool()> check;
    bool dirty() const override { return check && check(); }
};

struct ComPort {
    std::string port, name;
    bool display = false;   // sieht aus wie das ScreenBuddy-USB-Display (CH340/CH552, VID 1A86)
};

// Angeschlossene COM-Ports lesen (Geräte-Manager); öffnet keinen Port.
std::vector<ComPort> list_com_ports() {
    static const GUID kComPort = {0x86E0D1E0, 0x8089, 0x11D0, {0x9C, 0xE4, 0x08, 0x00, 0x3E, 0x30, 0x1F, 0x73}};
    std::vector<ComPort> out;
    HDEVINFO set = SetupDiGetClassDevsW(&kComPort, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) return out;
    SP_DEVINFO_DATA dev{sizeof dev};
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &dev); ++i) {
        HKEY key = SetupDiOpenDevRegKey(set, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (key == INVALID_HANDLE_VALUE) continue;
        wchar_t port[64] = {};
        DWORD size = sizeof port - sizeof(wchar_t);
        const bool ok = RegQueryValueExW(key, L"PortName", nullptr, nullptr, reinterpret_cast<BYTE*>(port), &size) == ERROR_SUCCESS;
        RegCloseKey(key);
        if (!ok || !*port) continue;
        ComPort p;
        p.port = narrow(port);
        for (auto& c : p.port) c = char(std::toupper(static_cast<unsigned char>(c)));
        wchar_t friendly[256] = {};
        if (SetupDiGetDeviceRegistryPropertyW(set, &dev, SPDRP_FRIENDLYNAME, nullptr, reinterpret_cast<PBYTE>(friendly),
                                              sizeof friendly - sizeof(wchar_t), nullptr))
            p.name = narrow(friendly);
        wchar_t id[512] = {};
        if (SetupDiGetDeviceInstanceIdW(set, &dev, id, 511, nullptr)) {
            std::string inst = narrow(id);
            for (auto& c : inst) c = char(std::toupper(static_cast<unsigned char>(c)));
            p.display = inst.find("VID_1A86") != std::string::npos || inst.find("USB35INCHIPSV2") != std::string::npos;
        }
        out.push_back(std::move(p));
    }
    SetupDiDestroyDeviceInfoList(set);
    const auto number = [](const std::string& s) { return s.size() > 3 ? std::atoi(s.c_str() + 3) : 0; };
    std::sort(out.begin(), out.end(), [&](const ComPort& a, const ComPort& b) {
        if (a.display != b.display) return a.display;   // erkannte USB-Displays zuerst
        return number(a.port) < number(b.port);
    });
    out.erase(std::unique(out.begin(), out.end(), [](const ComPort& a, const ComPort& b) { return a.port == b.port; }), out.end());
    return out;
}

const char* const ORIENTATIONS[] = {"landscape", "reverse_landscape", "portrait", "reverse_portrait"};

std::wstring orientation_name(const std::string& o, bool en) {
    if (o == "reverse_landscape") return en ? L"Landscape 180°" : L"Quer 180°";
    if (o == "portrait") return en ? L"Portrait" : L"Hoch";
    if (o == "reverse_portrait") return en ? L"Portrait 180°" : L"Hoch 180°";
    return en ? L"Landscape" : L"Quer";
}

class DisplayPage : public Page {
public:
    PageInfo info() const override {
        return {"display", Group::General, T(L"Anzeige", L"Display"),
                T(L"Ausgabegeräte, Seitenwechsel und Animationen", L"Output devices, page interval and animations")};
    }
    bool active(const ojson&) const override { return true; }
    void build(Host& host, Column& root) override {
        form_ = Form(host);
        host_ = &host;
        outs_ = config::outputs(host.config());
        initial_ = outs_;
        sel_ = 0;
        port_ = nullptr; monitor_ = nullptr; orientation_ = nullptr; brightness_ = nullptr; reset_ = nullptr; touch_ = nullptr;
        for (auto& k : keepout_) k = nullptr;
        port_values_.clear(); monitor_values_.clear();
        tiles_ = root.add<Tiles>();
        tiles_->name = T(L"Kennzahlen", L"Key figures");

        Card* card = root.add<Card>(T(L"Ausgabegeräte", L"Output devices"),
            T(L"Alle Geräte, auf denen ScreenBuddy Seiten zeigt. Das erste ist die primäre Ausgabe (▲/▼ ändert die Reihenfolge). "
              L"Änderungen gelten nach „Speichern & anwenden“ und Neustart.",
              L"All devices on which ScreenBuddy shows pages. The first one is the primary output (▲/▼ changes the order). "
              L"Changes apply after “Save & apply” and a restart."));
        list_ = card->add<ItemList>(std::vector<ItemList::Item>{});
        list_->checkable = false;
        list_->track_dirty = false;
        list_->name = T(L"Ausgabegeräte", L"Output devices");
        list_->empty_text = T(L"Kein Ausgabegerät – bitte eines hinzufügen.", L"No output device – please add one.");
        list_->on_select = [this](int i) { select(i); };
        list_->on_change = [this] { reordered(); };
        auto actions = card->add<ButtonRow>();
        add_serial_ = actions->add(T(L"+ USB-Display", L"+ USB display"), Button::Secondary, [this] { add("serial"); });
        add_monitor_ = actions->add(T(L"+ Bildschirm", L"+ Monitor"), Button::Secondary, [this] { add("monitor"); });
        add_network_ = actions->add(T(L"+ Netzwerk (Companion)", L"+ Network (Companion)"), Button::Secondary, [this] { add("network"); });
        remove_ = actions->add(T(L"Entfernen", L"Remove"), Button::Danger, [this] { remove_selected(); });
        problem_ = card->add<Note>(Text(), Note::Warn);
        fixed_ports_ = card->add<Note>(
            T(L"Empfehlung: Bei mehreren USB-Displays für jedes einen festen COM-Port wählen statt „Automatisch“. "
              L"So bleibt die Zuordnung nach dem Neustart oder Umstecken stabil. Die COM-Nummer steht im Geräte-Manager.",
              L"Recommendation: with several USB displays, pick a fixed COM port for each instead of “Automatic”. "
              L"That keeps the assignment stable after a restart or replugging. The COM number is shown in Device Manager."),
            Note::Info);
        sync_row_ = card->add<Row>(T(L"Lokale Displays synchron", L"Keep local displays in sync"),
            T(L"An: USB-Displays und Bildschirme zeigen dieselbe Seite wie das erste Gerät. Aus: jedes Gerät blättert selbst. "
              L"Wirkt nach Speichern und Neustart.",
              L"On: USB displays and monitors show the same page as the first device. Off: each device pages by itself. "
              L"Applies after saving and restarting."),
            std::make_unique<Toggle>(host.config().at("display").value("sync", true)));
        sync_ = static_cast<Toggle*>(sync_row_->control.get());
        marker_ = card->add<ModelDirty>();
        marker_->visible = false;
        marker_->check = [this] { return outs_ != initial_; };

        editor_ = root.add<Card>();
        touch_card_ = root.add<Card>(T(L"Touch-Bildschirm zuordnen", L"Assign touchscreen"),
            T(L"Die Zuordnung speichert Windows für den angeschlossenen Touchscreen.",
              L"Windows stores the assignment for the connected touchscreen."));
        touch_status_ = touch_card_->add<Label>(T(L"Touch-Geräte werden geprüft …", L"Checking touch devices …"),
            Font::Small, Label::Muted);
        auto touch_actions = touch_card_->add<ButtonRow>();
        touch_setup_ = touch_actions->add(T(L"Windows-Assistent öffnen", L"Open Windows wizard"), Button::Secondary,
            [this] { setup_touch(); });
        touch_actions->add(T(L"Erneut prüfen", L"Check again"), Button::Ghost, [this] { refresh_touch(); });
        touch_card_->add<Note>(T(L"Im Windows-Assistenten mit Enter andere Bildschirme überspringen, dann den gewünschten "
                                 L"Touchscreen berühren. Esc bricht ab. Die Vollbildausgabe pausiert währenddessen. "
                                 L"Danach „Erneut prüfen“ wählen.",
                                 L"In the Windows wizard, press Enter to skip other screens, then touch the intended "
                                 L"screen. Esc cancels. Fullscreen output pauses during setup. Choose “Check again” afterwards."));

        Card* timing = root.add<Card>(T(L"Seitenwechsel", L"Page interval"));
        seconds_ = form_.slider(*timing, "display", "page_seconds", T(L"Anzeigedauer pro Seite", L"Time per page"),
            T(L"3–600 Sekunden", L"3–600 seconds"), 3, 600, Text(L"s"));
        form_.toggle(*timing, "display", "screen_off_on_exit", T(L"Displays beim Beenden ausschalten", L"Turn displays off on exit"));
        Card* animation = root.add<Card>(T(L"Animationen", L"Animations"),
            T(L"Gemeinsame Zielrate für alle animierten Ansichten, einschließlich Hardware HUD, Spotify und Eigene Ansichten.",
              L"Shared target rate for all animated views, including Hardware HUD, Spotify and Custom views."));
        form_.number(*animation, "display", "animation_fps", T(L"Animationsrate (Bilder/s)", L"Animation rate (frames/s)"),
            T(L"5 bis 60 Bilder/s. Höhere Werte benötigen mehr Rechenleistung und bei Companion mehr Netzwerkbandbreite. Die erreichbare Rate hängt von Gerät und Verbindung ab.",
              L"5 to 60 frames/s. Higher values use more processing power and, with Companion, more network bandwidth. The achievable rate depends on the device and connection."), 5, 60);
        form_.segment(*animation, "display", "page_transition", T(L"Seitenübergang", L"Page transition"),
            T(L"HUD-Scan: Eine leuchtende Scanlinie in den Hardware-HUD-Farben deckt die neue Seite in Blätterrichtung auf. Gilt für Bildschirm und Companion; das USB-Display wechselt ohne Übergang.",
              L"HUD scan: a glowing scan line in the Hardware HUD colours reveals the new page in the paging direction. Applies to monitors and Companion; the USB display switches without a transition."),
            {"auto", "fade", "slide", "none"}, {T(L"HUD-Scan", L"HUD scan"), T(L"Überblenden", L"Fade"), T(L"Schieben", L"Slide"), T(L"Aus", L"Off")});
        seconds_->on_change = [this] { update(); };

        refresh_items();
        rebuild_editor();
        validate(false);
        update();
    }
    void collect(Host&, ojson& patch) override {
        form_.collect(patch);
        commit(true);
        patch["display"]["sync"] = sync_->on;
        if (outs_ == initial_) return;   // nichts geändert: Liste nicht anfassen
        const bool en = host_->english();
        if (auto problem = logic::check_outputs(outs_)) throw Invalid(problem->get(en), list_);
        ojson list = ojson::array();
        for (const auto& e : outs_) list.push_back(e);
        try { list = config::normalize_outputs(list); }
        catch (const std::exception& e) { throw Invalid(logic::localize_message(e.what(), en), list_); }
        patch["display"]["outputs"] = std::move(list);
    }
private:
    Form form_;
    Host* host_ = nullptr;
    Tiles* tiles_ = nullptr;
    Slider* seconds_ = nullptr;
    // Modell: Arbeitskopie der Ausgabeliste; die Editor-Widgets schreiben sofort hinein
    std::vector<ojson> outs_, initial_;
    int sel_ = 0;
    ItemList* list_ = nullptr;
    Button *add_serial_ = nullptr, *add_monitor_ = nullptr, *add_network_ = nullptr, *remove_ = nullptr;
    Note *problem_ = nullptr, *fixed_ports_ = nullptr;
    Row* sync_row_ = nullptr;
    Toggle* sync_ = nullptr;
    ModelDirty* marker_ = nullptr;
    Card* editor_ = nullptr;
    // Editor des gewählten Geräts (nur die zum Typ passenden sind gesetzt)
    Combo *port_ = nullptr, *monitor_ = nullptr;
    Segment* orientation_ = nullptr;
    Slider* brightness_ = nullptr;
    Toggle *reset_ = nullptr, *touch_ = nullptr;
    TextField* keepout_[4]{};
    std::vector<std::string> port_values_, monitor_values_;
    Card* touch_card_ = nullptr;
    Label* touch_status_ = nullptr;
    Button* touch_setup_ = nullptr;
    bool last_problem_ = false, last_fixed_ = false, last_sync_ = true;

    bool en() const { return host_->english(); }
    std::string type_at(int i) const { return i >= 0 && i < int(outs_.size()) ? outs_[size_t(i)].value("type", std::string()) : std::string(); }
    int local_count() const {
        return int(std::count_if(outs_.begin(), outs_.end(), [](const ojson& e) { return e.value("type", std::string()) != "network"; }));
    }
    bool has_type(const char* type) const {
        return std::any_of(outs_.begin(), outs_.end(), [&](const ojson& e) { return e.value("type", std::string()) == type; });
    }
    Text item_detail(const ojson& e, bool primary) const {
        auto make = [&](bool english) {
            const std::string type = e.value("type", std::string());
            std::wstring d = primary ? (english ? L"Primary · " : L"Primär · ") : L"";
            if (type == "network")
                return d + (english ? L"Companion devices on your network (settings under Companion)"
                                    : L"Companion-Geräte im Netzwerk (Einstellungen unter Companion)");
            d += orientation_name(e.value("orientation", std::string("landscape")), english);
            if (type == "serial") d += (english ? L" · brightness " : L" · Helligkeit ") + std::to_wstring(e.value("brightness", 50)) + L" %";
            else d += e.value("touch", true) ? (english ? L" · touch on" : L" · Touch an") : (english ? L" · touch off" : L" · Touch aus");
            return d;
        };
        return Text(make(false), make(true));
    }
    void refresh_items() {
        list_->items.clear();
        for (size_t i = 0; i < outs_.size(); ++i) {
            const ojson& e = outs_[i];
            const std::wstring de = std::to_wstring(i + 1) + L" · " + widen(logic::output_title(e, false));
            const std::wstring english = std::to_wstring(i + 1) + L" · " + widen(logic::output_title(e, true));
            list_->items.push_back({e.value("id", std::string()), Text(de, english), item_detail(e, i == 0), false});
        }
        list_->selected = outs_.empty() ? -1 : std::clamp(sel_, 0, int(outs_.size()) - 1);
        const bool full = outs_.size() >= 8;
        add_serial_->enabled = add_monitor_->enabled = !full;
        add_network_->enabled = !full && !has_type("network");
        remove_->enabled = outs_.size() > 1;
    }
    // Meldungen, Empfehlung und Synchron-Schalter nachführen; Layout nur bei Sichtbarkeitswechsel neu
    void validate(bool relayout = true) {
        const auto problem = logic::check_outputs(outs_);
        problem_->visible = problem.has_value();
        if (problem) problem_->text = Text(widen(problem->de), widen(problem->en));
        const bool fixed = logic::recommends_fixed_ports(outs_);
        fixed_ports_->visible = fixed;
        const bool sync = local_count() > 1;
        sync_row_->visible = sync;
        const bool changed = last_problem_ != problem.has_value() || last_fixed_ != fixed || last_sync_ != sync;
        last_problem_ = problem.has_value(); last_fixed_ = fixed; last_sync_ = sync;
        if (relayout && changed) host_->relayout();
    }
    void notify_model() { host_->surface().changed(marker_); }

    // Widgets des gewählten Geräts in das Modell übernehmen. strict: ungültige Sperrzone wirft (beim Speichern).
    void commit(bool strict) {
        if (sel_ < 0 || sel_ >= int(outs_.size())) return;
        ojson& e = outs_[size_t(sel_)];
        const std::string type = e.value("type", std::string());
        if (type == "serial") {
            if (port_ && !port_values_.empty()) e["port"] = port_values_.at(size_t(port_->index));
            if (orientation_) e["orientation"] = ORIENTATIONS[orientation_->index];
            if (brightness_) e["brightness"] = brightness_->val;
            if (reset_) e["reset_on_start"] = reset_->on;
        } else if (type == "monitor") {
            if (monitor_ && !monitor_values_.empty()) e["monitor"] = monitor_values_.at(size_t(monitor_->index));
            if (orientation_) e["orientation"] = ORIENTATIONS[orientation_->index];
            if (touch_) e["touch"] = touch_->on;
        }
        if (type != "network" && keepout_[0]) {
            static const char* edges[] = {"top", "right", "bottom", "left"};
            ojson k = ojson::object();
            bool any = false, valid = true;
            for (int i = 0; i < 4; ++i) {
                const auto text = trim(narrow(keepout_[i]->text()));
                try {
                    size_t end = 0;
                    const long long v = std::stoll(text, &end);
                    if (end != text.size() || v < 0 || v > 1000) throw std::invalid_argument("range");
                    k[edges[i]] = v;
                    any = any || v != 0;
                    keepout_[i]->invalid = false;
                } catch (const std::exception&) {
                    keepout_[i]->invalid = true;
                    valid = false;
                    if (strict)
                        throw Invalid(en() ? "Keepout: integer pixels 0–1000 required." : "Sperrzone: ganze Pixel 0–1000 erwartet.", keepout_[i]);
                }
            }
            if (valid && (any || e.contains("keepout"))) e["keepout"] = k;
        }
    }
    void edited() {
        commit(false);
        refresh_items();
        update();
        validate();
        if (sel_ >= 0 && sel_ < int(outs_.size())) editor_->title = editor_title();
    }
    Text editor_title() const {
        const ojson& e = outs_[size_t(sel_)];
        return Text(L"Gerät bearbeiten: " + widen(logic::output_title(e, false)), L"Edit device: " + widen(logic::output_title(e, true)));
    }
    void select(int i) {
        commit(false);
        sel_ = std::clamp(i, 0, std::max(0, int(outs_.size()) - 1));
        rebuild_editor();
        host_->relayout();
        refresh_touch();
    }
    void reordered() {
        // Die Liste wurde per ▲/▼ umsortiert: Modell in dieselbe Reihenfolge bringen
        std::vector<ojson> next;
        for (const auto& item : list_->items)
            for (const auto& e : outs_)
                if (e.value("id", std::string()) == item.key) { next.push_back(e); break; }
        if (next.size() == outs_.size()) outs_ = std::move(next);
        sel_ = list_->selected;
        refresh_items();
        update();
    }
    void add(const char* type) {
        if (outs_.size() >= 8) return;
        commit(false);
        std::vector<std::string> ports, monitors;
        if (std::string(type) == "serial") for (const auto& p : list_com_ports()) ports.push_back(p.port);
        if (std::string(type) == "monitor") {
            try {
                auto list = list_monitors();
                std::stable_sort(list.begin(), list.end(), [](const MonitorInfo& a, const MonitorInfo& b) { return !a.primary && b.primary; });
                for (const auto& m : list) if (!m.device.empty()) monitors.push_back(m.device);
            } catch (const std::exception&) {}
        }
        outs_.push_back(logic::new_output(type, outs_, ports, monitors));
        sel_ = int(outs_.size()) - 1;
        refresh_items();
        rebuild_editor();
        update();
        validate(false);
        host_->relayout();
        notify_model();
        refresh_touch();
    }
    void remove_selected() {
        if (outs_.size() <= 1 || sel_ < 0 || sel_ >= int(outs_.size())) return;
        outs_.erase(outs_.begin() + sel_);
        sel_ = std::min(sel_, int(outs_.size()) - 1);
        refresh_items();
        rebuild_editor();
        update();
        validate(false);
        host_->relayout();
        notify_model();
        refresh_touch();
    }

    void monitor_choices(const std::string& current, std::vector<std::string>& values, std::vector<Text>& labels) {
        values = {""};
        labels = {T(L"Automatisch (erster weiterer Bildschirm)", L"Automatic (first secondary monitor)")};
        try {
            for (const auto& m : list_monitors()) {
                if (m.device.empty() || std::find(values.begin(), values.end(), m.device) != values.end()) continue;
                values.push_back(m.device);
                const std::wstring name = m.name.empty() ? T(L"Bildschirm", L"Monitor").de : widen(m.name);
                const std::wstring size = L" · " + std::to_wstring(m.w) + L" × " + std::to_wstring(m.h);
                labels.emplace_back(name + size + (m.primary ? L" · Hauptbildschirm" : L"") + L" (" + widen(m.device) + L")",
                                    name + size + (m.primary ? L" · main screen" : L"") + L" (" + widen(m.device) + L")");
            }
        } catch (const std::exception&) {
            host_->toast(T(L"Bildschirme konnten nicht gelesen werden.", L"Could not read monitors."), ToastKind::Error);
        }
        if (!current.empty() && std::find(values.begin(), values.end(), current) == values.end()) {
            values.push_back(current);
            labels.emplace_back(widen(current) + L" (gerade nicht angeschlossen)", widen(current) + L" (currently disconnected)");
        }
    }
    void port_choices(const std::string& current, std::vector<std::string>& values, std::vector<Text>& labels) {
        values = {"AUTO"};
        labels = {T(L"Automatisch (erstes USB-Display)", L"Automatic (first USB display)")};
        for (const auto& p : list_com_ports()) {
            if (std::find(values.begin(), values.end(), p.port) != values.end()) continue;
            values.push_back(p.port);
            std::wstring name = widen(p.port);
            if (!p.name.empty()) name += L" · " + widen(p.name);
            if (p.display) labels.emplace_back(name + L" · USB-Display", name + L" · USB display");
            else labels.emplace_back(name);
        }
        if (current != "AUTO" && std::find(values.begin(), values.end(), current) == values.end()) {
            values.push_back(current);
            labels.emplace_back(widen(current) + L" (gerade nicht angeschlossen)", widen(current) + L" (currently disconnected)");
        }
    }
    template<class W> W* quiet(W* w) { w->track_dirty = false; w->on_change = [this] { edited(); }; return w; }

    void rebuild_editor() {
        editor_->clear();
        port_ = nullptr; monitor_ = nullptr; orientation_ = nullptr; brightness_ = nullptr; reset_ = nullptr; touch_ = nullptr;
        for (auto& k : keepout_) k = nullptr;
        port_values_.clear(); monitor_values_.clear();
        if (sel_ < 0 || sel_ >= int(outs_.size())) {
            editor_->title = T(L"Gerät bearbeiten", L"Edit device");
            editor_->desc = T(L"Füge oben ein Ausgabegerät hinzu.", L"Add an output device above.");
            return;
        }
        const ojson e = outs_[size_t(sel_)];
        const std::string type = e.value("type", std::string());
        editor_->title = editor_title();
        editor_->desc = Text();
        if (type == "network") {
            editor_->desc = T(L"Companion-Geräte (Android) im Heimnetz. Kopplung, Port und Geräteliste stehen auf der Seite Companion.",
                              L"Companion devices (Android) on your home network. Pairing, port and device list are on the Companion page.");
            auto actions = editor_->add<ButtonRow>();
            Host* h = host_;
            actions->add(T(L"Companion-Einstellungen öffnen", L"Open Companion settings"), Button::Secondary, [h] { h->navigate("companion"); });
            return;
        }
        if (type == "serial") {
            editor_->desc = T(L"Kleines USB-Display (3,5 Zoll). Der COM-Port steht im Geräte-Manager unter „Anschlüsse (COM & LPT)“.",
                              L"Small USB display (3.5 inch). The COM port is listed in Device Manager under “Ports (COM & LPT)”.");
            std::vector<Text> labels;
            port_choices(e.value("port", std::string("AUTO")), port_values_, labels);
            const auto at = std::find(port_values_.begin(), port_values_.end(), e.value("port", std::string("AUTO")));
            port_ = quiet(editor_->row<Combo>(T(L"COM-Port", L"COM port"),
                T(L"Festen Port wählen oder automatisch suchen", L"Pick a fixed port or search automatically"), labels,
                at == port_values_.end() ? 0 : int(at - port_values_.begin())));
            port_->width = 380;
            auto refresh = editor_->add<ButtonRow>();
            refresh->add(T(L"COM-Ports neu suchen", L"Refresh COM ports"), Button::Ghost, [this] { rescan(); });
        } else {
            editor_->desc = T(L"HDMI/USB-C-Bildschirm als randloses Vollbildfenster.", L"HDMI/USB-C monitor as a borderless fullscreen window.");
            std::vector<Text> labels;
            monitor_choices(e.value("monitor", std::string()), monitor_values_, labels);
            const auto at = std::find(monitor_values_.begin(), monitor_values_.end(), e.value("monitor", std::string()));
            monitor_ = quiet(editor_->row<Combo>(T(L"Bildschirm", L"Monitor"),
                T(L"Automatisch oder einen erkannten Bildschirm wählen (nur HDMI/USB-C)",
                  L"Choose automatic or a detected monitor (HDMI/USB-C only)"), labels,
                at == monitor_values_.end() ? 0 : int(at - monitor_values_.begin())));
            monitor_->width = 380;
            monitor_->on_change = [this] { edited(); refresh_touch(); };
            auto refresh = editor_->add<ButtonRow>();
            refresh->add(T(L"Bildschirme neu suchen", L"Refresh monitors"), Button::Ghost, [this] { rescan(); });
        }
        const std::string orientation = e.value("orientation", std::string("landscape"));
        int oi = 0;
        for (int i = 0; i < 4; ++i) if (orientation == ORIENTATIONS[i]) oi = i;
        orientation_ = quiet(editor_->row<Segment>(T(L"Ausrichtung", L"Orientation"), T(L"Falls das Bild auf dem Kopf steht", L"If the picture is upside down"),
            std::vector<Text>{T(L"Quer", L"Landscape"), T(L"Quer 180°", L"Landscape 180°"), T(L"Hoch", L"Portrait"), T(L"Hoch 180°", L"Portrait 180°")}, oi));
        if (type == "serial") {
            brightness_ = quiet(editor_->row<Slider>(T(L"Helligkeit", L"Brightness"), T(L"Display-Helligkeit (0–100)", L"Display brightness (0–100)"),
                0, 100, std::clamp(e.value("brightness", 50), 0, 100), Text(L"%")));
            brightness_->step = 5;
            reset_ = quiet(editor_->row<Toggle>(T(L"Beim Start zurücksetzen", L"Reset on startup"), T(L"Verhindert verschobene Bilder", L"Prevents shifted images"),
                e.value("reset_on_start", true)));
        } else {
            touch_ = quiet(editor_->row<Toggle>(T(L"Touch-Steuerung", L"Touch control"),
                T(L"Seiten per Tippen wechseln und Schalter bedienen", L"Switch pages and toggles by tapping"), e.value("touch", true)));
        }
        const char* edges[] = {"top", "right", "bottom", "left"};
        const Text labels[] = {T(L"Sperrzone oben", L"Keepout top"), T(L"Sperrzone rechts", L"Keepout right"),
                               T(L"Sperrzone unten", L"Keepout bottom"), T(L"Sperrzone links", L"Keepout left")};
        auto insets = device::parse_insets(e.value("keepout", ojson()));
        auto values = device::insets_json(insets);
        for (int i = 0; i < 4; ++i) {
            keepout_[i] = editor_->row<TextField>(labels[i],
                i == 0 ? T(L"Pixel am physischen Rand (0–1000); USB: natives Hochformat. Monitor folgt Windows.",
                           L"Pixels at the physical edge (0–1000); USB: native portrait. Monitor follows Windows.") : Text(),
                TextField::Number, std::to_wstring(values[edges[i]].get<int>()));
            keepout_[i]->name = labels[i];
            keepout_[i]->track_dirty = false;
            keepout_[i]->on_change = [this] { edited(); };
        }
    }
    void rescan() {
        commit(false);
        rebuild_editor();
        host_->relayout();
        refresh_touch();
    }

    void refresh_touch() {
        if (!touch_card_ || type_at(sel_) != "monitor") return;
        try {
            const ojson info = touch_info();
            const bool available = info.value("available", false);
            touch_setup_->enabled = available;
            if (!available) {
                touch_status_->text = T(L"Kein Touchscreen erkannt. USB-Touchkabel und Treiber prüfen; HDMI überträgt nur das Bild.",
                                        L"No touchscreen detected. Check the USB touch cable and driver; HDMI carries only the picture.");
                touch_status_->tone = Label::Danger;
            } else {
                std::string selected = outs_[size_t(sel_)].value("monitor", std::string());
                if (selected.empty()) {
                    for (const auto& m : list_monitors()) if (!m.primary) { selected = m.device; break; }
                }
                bool mapped = false;
                if (info.contains("devices") && info["devices"].is_array())
                    for (const auto& device : info["devices"])
                        if (device.is_object() && device.value("monitor", "") == selected && !selected.empty()) mapped = true;
                if (mapped) {
                    touch_status_->text = T(L"Windows hat dem gewählten Bildschirm einen Touchscreen zugeordnet.",
                                            L"Windows has assigned a touchscreen to the selected display.");
                    touch_status_->tone = Label::Success;
                } else if (info.value("mapping_known", false)) {
                    touch_status_->text = T(L"Touch ist einem anderen Bildschirm zugeordnet. Starte den Windows-Assistenten.",
                                            L"Touch is assigned to another display. Start the Windows wizard.");
                    touch_status_->tone = Label::Danger;
                } else {
                    touch_status_->text = T(L"Windows meldet keine eindeutige Touch-Zuordnung. Bei falschem Ziel den Windows-Assistenten starten.",
                                            L"Windows does not report a reliable touch assignment. Start the Windows wizard if taps go to another screen.");
                    touch_status_->tone = Label::Muted;
                }
            }
        } catch (const std::exception&) {
            touch_setup_->enabled = false;
            touch_status_->text = T(L"Touch-Geräte konnten nicht geprüft werden.", L"Touch devices could not be checked.");
            touch_status_->tone = Label::Danger;
        }
        host_->relayout();
    }
    void setup_touch() {
        if (!touch_setup_->enabled || host_->busy()) return;
        touch_setup_->enabled = false;
        Host* h = host_;
        h->run([this, h]() -> std::function<void()> {
            bool available = false, opened = false, failed = false;
            try {
                available = touch_info().value("available", false);
                if (available) opened = h->app().setup_touch();
            } catch (const std::exception&) { failed = true; }
            return [this, h, available, opened, failed] {
                if (failed)
                    h->toast(T(L"Touch-Einrichtung konnte nicht gestartet werden.",
                               L"Touch setup could not be started."), ToastKind::Error);
                else if (!available)
                    h->toast(T(L"Kein Touchscreen erkannt. USB-Touchkabel und Treiber prüfen.",
                               L"No touchscreen detected. Check the USB touch cable and driver."), ToastKind::Error);
                else if (!opened)
                    h->toast(T(L"Die Windows-Touch-Einrichtung konnte nicht geöffnet werden.",
                               L"Windows touch setup could not be opened."), ToastKind::Error);
                else
                    h->toast(T(L"Mit Enter zum Touchscreen wechseln, dann diesen berühren. Esc bricht ab.",
                               L"Press Enter until the touchscreen appears, then touch it. Esc cancels."), ToastKind::Info);
                refresh_touch();
            };
        });
    }
    void update() {
        const bool monitor_output = type_at(sel_) == "monitor";
        if (touch_card_->visible != monitor_output) {
            touch_card_->visible = monitor_output;
            host_->relayout();
        }
        const ojson& vis = host_->config().at("display").at("visible_pages");
        tiles_->tiles = {
            {Text(std::to_wstring(seconds_->val) + L" s"), T(L"Seitenwechsel", L"Page interval")},
            {Text(std::to_wstring(outs_.size())), T(L"Ausgabegeräte", L"Output devices")},
            {Text(std::to_wstring(vis.is_array() ? vis.size() : 0)), T(L"Aktive Seiten", L"Active pages")},
            {Text(widen(logic::output_summary(outs_, false)), widen(logic::output_summary(outs_, true))), T(L"Ausgabe", L"Output")},
        };
    }
};

class PagesPage : public Page {
public:
    PageInfo info() const override {
        return {"pages", Group::General, T(L"Seiten & Reihenfolge", L"Pages & order"),
                T(L"Welche Seiten das Display zeigt und in welcher Reihenfolge", L"Which pages the display shows and in which order")};
    }
    bool active(const ojson&) const override { return true; }
    void build(Host& host, Column& root) override {
        const ojson& dp = host.config().at("display");
        Card* card = root.add<Card>(T(L"Seiten auf USB-Display / Bildschirm", L"Pages on USB display / monitor"),
            T(L"Haken = anzeigen. Umsortieren mit ▲/▼ oder Alt+Pfeiltaste, Leertaste schaltet ein/aus.",
              L"Check = show. Reorder with ▲/▼ or Alt+arrow key; Space toggles."));
        list_ = card->add<ItemList>(page_items(dp.at("pages"), dp.at("visible_pages")));
        list_->name = T(L"Seiten und Reihenfolge", L"Pages and order");
        list_->selected = 0;
        root.add<Note>(T(L"Die markierten Seiten erscheinen in dieser Reihenfolge, wenn die zugehörige Quelle aktiv und eingerichtet ist. "
                         L"Aktivierte Plugins stehen ebenfalls in der Liste. Bei reiner Netzwerk-Ausgabe gilt die Liste unter Companion.",
                         L"Checked pages appear in this order when their source is enabled and configured. "
                         L"Enabled plugins are listed too. Network-only output uses the list under Companion."));
        host_ = &host;
        plugins_loaded_ = false;   // die Liste wurde neu gebaut (auch nach „Verwerfen“): aus der Konfiguration neu aufbauen
        root.add<Note>(T(L"Standard- und Plugin-Seiten lassen sich über die Seitenliste in Eigene Ansichten bearbeiten.",L"Edit standard and plugin pages through the page list in Custom views."));
        root.add<ButtonRow>()->add(T(L"Eigene Ansichten …", L"Custom views …"), Button::Secondary,
            [&host] { host.navigate("custom_views"); });
        load_plugins();
    }
    void shown(Host&) override { load_plugins(); }
    void collect(Host& host, ojson& patch) override {
        auto& dp = patch["display"];
        dp["pages"] = ojson::array();
        dp["visible_pages"] = ojson::array();
        for (const auto& item : list_->items) {
            dp["pages"].push_back(item.key);
            if (item.enabled) dp["visible_pages"].push_back(item.key);
        }
        if (!plugins_loaded_) {
            // Pluginliste nicht geladen: bisherige Plugin-Einträge unverändert mitschreiben, damit nichts verloren geht
            const ojson& cur = host.config().at("display");
            auto copy = [&](const char* key) {
                if (!cur.contains(key) || !cur.at(key).is_array()) return;
                for (const auto& k : cur.at(key))
                    if (k.is_string() && (k.get<std::string>().starts_with("plugin:") || k.get<std::string>().starts_with("custom:") || k.get<std::string>().starts_with("deck:"))) dp[key].push_back(k);
            };
            copy("pages");
            copy("visible_pages");
        }
    }
private:
    Host* host_ = nullptr;
    ItemList* list_ = nullptr;
    bool plugins_loaded_ = false;
    void load_plugins() {
        if (!host_ || !list_ || !host_->plugins().list || host_->busy()) return;
        Host* h = host_;
        h->run([this, h]() -> std::function<void()> {
            auto entries = h->plugins().list();
            auto views=custom::Store(h->app().cfg_path().parent_path()/L"views").list();
            auto decks=*deck::cached_decks(h->app().cfg_path().parent_path()/L"decks");
            return [this, h, views=std::move(views), decks=std::move(decks), entries = std::move(entries)] {
                std::vector<PluginPageInfo> plugins;
                for (const auto& e : entries)
                    if (e.enabled) plugins.push_back({"plugin:" + e.id, Text(widen(e.name))});
                for(const auto& view:views) plugins.push_back({"custom:"+view.id,Text(widen(view.name))});
                for(const auto& item:decks) plugins.push_back({"deck:"+item.id,Text(widen(item.name))});
                const ojson& dp = h->config().at("display");
                const bool edited = plugins_loaded_ || list_->dirty();  // später nur abgleichen: config() zeigt den Stand beim Öffnen
                std::vector<ItemList::Item> items;
                if (!edited) {
                    items = page_items(dp.at("pages"), dp.at("visible_pages"), plugins);
                } else {
                    // Der Nutzer hat schon umsortiert: seine Liste behalten, Plugins nur abgleichen
                    for (auto& i : list_->items)
                        if ((!i.key.starts_with("plugin:") && !i.key.starts_with("custom:") && !i.key.starts_with("deck:")) ||
                            std::any_of(plugins.begin(), plugins.end(), [&](auto& p) { return p.first == i.key; }))
                            items.push_back(i);
                    for (auto& p : plugins)
                        if (std::none_of(items.begin(), items.end(), [&](auto& i) { return i.key == p.first; }))
                            items.push_back({p.first, p.second, T(L"Plugin", L"Plugin"), true});
                }
                const int sel = list_->selected;
                list_->items = items;
                if (!edited) list_->original = items;
                list_->selected = sel < int(items.size()) ? sel : 0;
                plugins_loaded_ = true;
                h->relayout();   // Listenhöhe und nachfolgende Elemente an die neue Zeilenzahl anpassen
            };
        });
    }
};

}  // namespace

std::unique_ptr<Page> make_overview_page() { return std::make_unique<OverviewPage>(); }
std::unique_ptr<Page> make_display_page() { return std::make_unique<DisplayPage>(); }
std::unique_ptr<Page> make_pages_page() { return std::make_unique<PagesPage>(); }

}  // namespace fl::ui
