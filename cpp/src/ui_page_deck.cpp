// © 2026 FuchsLabs – FuchsDeck-Editor: Tastenraster anklicken, rechts einstellen, speichern.
// Deck-Dateien liegen neben der Konfiguration und wirken sofort, ohne „Speichern & anwenden“.
#include "ui_pages.h"
#include "app.h"
#include "deck_runner.h"
#include "deck_store.h"
#include "deck_view.h"
#include "render.h"
#include "util.h"

#include <commdlg.h>
#include <algorithm>
#include <filesystem>

namespace fl::ui {
namespace {
namespace fs = std::filesystem;

constexpr int preview_w = 480, preview_h = 320;

// Vorschau mit anklickbaren Tasten.
class DeckGrid : public ImageView {
public:
    int columns = 4, rows = 3, selected = 0;
    std::function<void(int)> on_pick;
    bool focusable() const override { return true; }
    Role role() const override { return Role::List; }
    std::wstring value(bool en) const override { return (en ? L"Key " : L"Taste ") + std::to_wstring(selected + 1); }
    void paint(Ctx& c) override {
        ImageView::paint(c);
        const float scale = (rc.right - rc.left) / preview_w;
        const auto r = deck::key_rect(shape(), selected, preview_w, preview_h);
        c.frame({rc.left + r.x * scale, rc.top + r.y * scale, rc.left + (r.x + r.w) * scale, rc.top + (r.y + r.h) * scale},
                c.th.accent, 12 * scale, 3);
    }
    void release(Point p, Surface& s) override {
        const float scale = (rc.right - rc.left) / preview_w;
        if (scale <= 0) return;
        const auto slot = deck::slot_at(shape(), int((p.x - rc.left) / scale), int((p.y - rc.top) / scale), preview_w, preview_h);
        if (slot) pick(*slot, s);
    }
    bool key(UINT vk, Surface& s) override {
        const int step = vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : vk == VK_UP ? -columns : vk == VK_DOWN ? columns : 0;
        if (!step) return false;
        if (selected + step >= 0 && selected + step < columns * rows) pick(selected + step, s);
        return true;
    }
private:
    deck::Deck shape() const {
        deck::Deck d;
        d.columns = columns;
        d.rows = rows;
        return d;
    }
    void pick(int slot, Surface& s) {
        if (on_pick) on_pick(slot);
        s.invalidate();
    }
};

const std::vector<std::string> type_ids{"", "program", "url", "hotkey", "text", "media", "ha", "macro", "folder", "back"};
const std::vector<std::string> media_ids{"play_pause", "next", "previous", "volume_up", "volume_down", "mute", "mic_mute"};
const std::vector<std::string> icon_ids{"", "mic", "camera", "rocket", "record", "clip", "screen", "chat", "light", "gamepad",
                                        "bars", "play", "volume", "volume_up", "volume_down", "web", "text", "keyboard",
                                        "app", "folder", "back", "lock"};
const std::vector<std::string> effect_ids{"none", "pulse", "flame", "bars", "blink"};

int index_of(const std::vector<std::string>& list, const std::string& value) {
    const auto it = std::find(list.begin(), list.end(), value);
    return it == list.end() ? 0 : int(it - list.begin());
}

std::string pick_file(HWND owner, const wchar_t* filter) {
    wchar_t path[MAX_PATH]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = path;
    dialog.nMaxFile = MAX_PATH;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_NODEREFERENCELINKS;
    return GetOpenFileNameW(&dialog) ? narrow(path) : std::string();
}

class DeckPage : public Page {
public:
    bool active(Host& host) const override { return !deck::cached_decks(host.app().cfg_path().parent_path() / L"decks")->empty(); }
    PageInfo info() const override {
        return {"deck", Group::Sources, T(L"Deck-Tasten", L"Deck keys"),
                T(L"Eigene Tasten für Touch-Bildschirm und Companion-App", L"Your own keys for touch screens and the Companion app")};
    }

    void build(Host& host, Column& root) override {
        host_ = &host;
        loaded_ = false;
        device_ids_.clear();
        root.add<Note>(T(L"Die Deck-Seite erscheint nur, wenn ein Touch-Bildschirm vorhanden oder die Companion-App verbunden ist. "
                         L"Displays ohne Touch zeigen sie nur an.",
                         L"The deck page appears only with a touch screen or a connected Companion app. "
                         L"Displays without touch only show it."));

        auto deck_card = root.add<Card>(T(L"Deck", L"Deck"));
        decks_combo_ = deck_card->row<Combo>(T(L"Deck", L"Deck"), Text(), std::vector<Text>{}, -1);
        decks_combo_->on_change = [this] { choose(decks_combo_->index); };
        auto manage = deck_card->add<ButtonRow>();
        manage->add(T(L"+ Neues Deck", L"+ New deck"), Button::Secondary, [this] { create(); });
        manage->add(T(L"Deck löschen", L"Delete deck"), Button::Danger, [this] { remove(); });
        name_ = deck_card->row<TextField>(T(L"Name", L"Name"), Text(), TextField::Single, L"");
        name_->limit = 32;
        name_->on_change = [this] { if (ready()) { working_.name = narrow(name_->text()); changed(); } };
        grid_size_ = deck_card->row<Segment>(T(L"Raster", L"Grid"), Text(),
                                             std::vector<Text>{Text(L"3×2"), Text(L"4×3"), Text(L"5×3")}, 1);
        grid_size_->on_change = [this] { resize(); };
        folders_ = deck_card->row<Combo>(T(L"Ebene", L"Level"), Text(), std::vector<Text>{}, 0);
        folders_->on_change = [this] {
            if (!ready()) return;
            const int level = folders_->index;
            if (key_dirty_ && !apply_key()) { list_folders(); return; }
            folders_->index = level;
            folder_ = folders_->index > 0 ? working_.folders[size_t(folders_->index - 1)].id : std::string();
            grid_->selected = 0;
            sync_key();
        };
        auto folder_buttons = deck_card->add<ButtonRow>();
        folder_buttons->add(T(L"+ Ordner auf gewählte Taste", L"+ Folder on selected key"), Button::Secondary, [this] { add_folder(); });

        auto canvas = root.add<Card>(T(L"Tasten", L"Keys"), T(L"Taste anklicken, darunter einstellen.", L"Click a key, set it up below."));
        grid_ = canvas->add<DeckGrid>();
        grid_->fixed_w = preview_w;
        grid_->name = T(L"Tastenraster", L"Key grid");
        grid_->on_pick = [this](int slot) {
            // Angefangene Eingaben gehören zur vorigen Taste.
            if (key_dirty_ && !apply_key()) { grid_->selected = slot_; return; }
            grid_->selected = slot;
            render();
            sync_key();
        };

        auto key = root.add<Card>(T(L"Gewählte Taste", L"Selected key"));
        type_ = key->row<Combo>(T(L"Aktion", L"Action"), Text(), std::vector<Text>{
            T(L"Leer", L"Empty"), T(L"Programm / Datei", L"Program / file"), T(L"Webseite", L"Website"),
            T(L"Tastenkombi", L"Hotkey"), T(L"Text einfügen", L"Type text"), T(L"Medien / Lautstärke", L"Media / volume"),
            Text(L"Home Assistant"), T(L"Makro", L"Macro"), T(L"Ordner öffnen", L"Open folder"), T(L"Zurück", L"Back")}, 0);
        label_ = key->row<TextField>(T(L"Beschriftung", L"Label"), Text(), TextField::Single, L"");
        label_->limit = 32;
        target_ = key->wide_row<TextField>(T(L"Ziel", L"Target"),
            T(L"Pfad, https://-Adresse, Tastenkombi (ctrl+alt+s), Text oder Home-Assistant-Entität (muss unter Home Assistant ausgewählt sein).",
              L"Path, https:// address, hotkey (ctrl+alt+s), text or Home Assistant entity (must be selected under Home Assistant)."),
            TextField::Single, L"");
        target_->limit = 2048;
        target_row_ = key->items.back().get();
        browse_row_ = key->add<ButtonRow>();
        browse_row_->add(T(L"Programm wählen …", L"Choose program …"), Button::Secondary, [this] { browse_program(); });
        args_ = key->wide_row<TextField>(T(L"Argumente (nur Programm)", L"Arguments (program only)"), Text(), TextField::Single, L"");
        args_->limit = 2048;
        args_row_ = key->items.back().get();
        media_ = key->row<Combo>(T(L"Medientaste", L"Media key"), Text(), std::vector<Text>{
            T(L"Wiedergabe/Pause", L"Play/pause"), T(L"Nächster Titel", L"Next track"), T(L"Voriger Titel", L"Previous track"),
            T(L"Lauter", L"Volume up"), T(L"Leiser", L"Volume down"), T(L"Stumm", L"Mute"), T(L"Mikrofon stumm", L"Mute microphone")}, 0);
        media_row_ = key->items.back().get();
        macro_ = key->wide_row<TextField>(T(L"Makro-Schritte", L"Macro steps"),
            T(L"Eine Zeile je Schritt: program, url, hotkey, text, media, ha oder wait (Sekunden).",
              L"One line per step: program, url, hotkey, text, media, ha or wait (seconds)."),
            TextField::Multi, L"");
        macro_->lines = 5;
        macro_->limit = 8192;
        macro_row_ = key->items.back().get();
        folder_target_ = key->row<Combo>(T(L"Zielordner", L"Target folder"), Text(), std::vector<Text>{}, -1);
        folder_row_ = key->items.back().get();
        std::vector<Text> icons{T(L"Passend zur Aktion", L"Match action")};
        for (size_t i = 1; i < icon_ids.size(); ++i) icons.emplace_back(widen(icon_ids[i]));
        icon_ = key->row<Combo>(T(L"Symbol", L"Icon"), Text(), icons, 0);
        image_label_ = key->add<Label>(Text(), fl::ui::Font::Small, Label::Muted);
        auto image_buttons = key->add<ButtonRow>();
        image_buttons->add(T(L"Eigenes PNG/GIF …", L"Own PNG/GIF …"), Button::Secondary, [this] { browse_image(); });
        image_buttons->add(T(L"Bild entfernen", L"Remove image"), Button::Ghost, [this] { image_.clear(); show_image(); });
        effect_ = key->row<Combo>(T(L"Effekt", L"Effect"), Text(), std::vector<Text>{
            T(L"Keiner", L"None"), T(L"Pulsieren", L"Pulse"), T(L"Flamme", L"Flame"), T(L"Balken", L"Bars"), T(L"Blinken", L"Blink")}, 0);
        confirm_ = key->row<Toggle>(T(L"Vor dem Ausführen bestätigen", L"Confirm before running"),
                                    T(L"Zweimal tippen.", L"Tap twice."), false);
        const auto edited = [this] { if (!syncing_) key_dirty_ = true; };
        label_->on_change = target_->on_change = args_->on_change = macro_->on_change = edited;
        media_->on_change = icon_->on_change = effect_->on_change = folder_target_->on_change = confirm_->on_change = edited;
        type_->on_change = [this] {
            if (syncing_) return;
            key_dirty_ = true;
            const auto& id = type_ids[size_t(std::max(0, type_->index))];
            confirm_->on = id == "program" || id == "macro";
            show_fields();
        };
        auto key_buttons = key->add<ButtonRow>();
        key_buttons->add(T(L"Taste übernehmen", L"Apply key"), Button::Primary, [this] { apply_key(); });

        auto save_card = root.add<Card>();
        status_ = save_card->add<Label>(Text());
        save_card->add<ButtonRow>()->add(T(L"Deck speichern", L"Save deck"), Button::Primary, [this] { save(); });

        devices_card_ = root.add<Card>(T(L"Wer darf Aktionen auslösen?", L"Who may run actions?"),
            T(L"Gilt für gekoppelte Companion-Geräte, Standard: aus. Der Touch-Bildschirm am PC darf immer. "
              L"Bei gesperrtem PC passiert nichts.",
              L"For paired Companion devices, off by default. The touch screen at the PC always may. "
              L"Nothing happens while the PC is locked."));
        devices_ = devices_card_->add<Column>();

        untrack(root);
        load();
    }

    void shown(Host&) override { if (!loaded_) load(); }
    void tick(Host&, const Status& status) override {
        if (!status.valid || !devices_ || !status.companion.is_object() || !status.companion.contains("devices")) return;
        std::vector<std::pair<std::string, std::string>> list;
        for (const auto& d : status.companion["devices"])
            if (const auto id = d.value("id", std::string()); !id.empty()) list.emplace_back(id, d.value("name", id));
        std::vector<std::string> ids;
        for (const auto& [id, name] : list) ids.push_back(id);
        if (ids == device_ids_) return;
        device_ids_ = ids;
        devices_->clear();
        const auto allowed = deck::allowed_devices(directory());
        for (const auto& [id, name] : list) {
            auto toggle = std::make_unique<Toggle>(allowed.contains(id));
            auto raw = toggle.get();
            raw->track_dirty = false;
            raw->on_change = [this, raw, id = id] {
                const auto error = deck::set_device_allowed(directory(), id, raw->on);
                if (!error.empty()) host_->toast(Text(widen(error)), ToastKind::Error);
            };
            devices_->add<Row>(Text(widen(name)), Text(), std::move(toggle));
        }
        host_->relayout();
    }

private:
    Host* host_ = nullptr;
    Combo *decks_combo_ = nullptr, *folders_ = nullptr, *type_ = nullptr, *media_ = nullptr, *icon_ = nullptr,
          *effect_ = nullptr, *folder_target_ = nullptr;
    Segment* grid_size_ = nullptr;
    TextField *name_ = nullptr, *label_ = nullptr, *target_ = nullptr, *args_ = nullptr, *macro_ = nullptr;
    Toggle* confirm_ = nullptr;
    Label *status_ = nullptr, *image_label_ = nullptr;
    DeckGrid* grid_ = nullptr;
    Card* devices_card_ = nullptr;
    Widget *target_row_ = nullptr, *args_row_ = nullptr, *media_row_ = nullptr, *macro_row_ = nullptr, *folder_row_ = nullptr;
    ButtonRow* browse_row_ = nullptr;
    Column* devices_ = nullptr;
    std::vector<deck::Deck> decks_;
    deck::Deck working_;
    std::string folder_, image_;
    std::vector<std::string> device_ids_;
    deck::Session session_;
    int chosen_ = -1, slot_ = 0;
    bool key_dirty_ = false;
    bool loaded_ = false, syncing_ = false, unsaved_ = false;

    fs::path directory() const { return host_->app().cfg_path().parent_path() / L"decks"; }
    bool ready() const { return loaded_ && !syncing_ && chosen_ >= 0; }
    static void untrack(Widget& w) {
        w.track_dirty = false;
        std::vector<Widget*> children;
        w.children(children);
        for (auto child : children) untrack(*child);
    }

    std::vector<deck::Key>& keys() {
        for (auto& f : working_.folders)
            if (f.id == folder_) return f.keys;
        return working_.keys;
    }

    void load() {
        decks_ = *deck::cached_decks(directory());
        loaded_ = true;
        unsaved_ = false;
        list_decks();
        if (decks_.empty()) {
            chosen_ = -1;
            status_->text = T(L"Mit „+ Neues Deck“ beginnen.", L"Start with “+ New deck”.");
            host_->relayout();
        } else {
            open(0);
        }
    }

    void list_decks() {
        syncing_ = true;
        decks_combo_->options.clear();
        for (const auto& d : decks_) decks_combo_->options.emplace_back(widen(d.name.empty() ? d.id : d.name));
        decks_combo_->index = chosen_;
        syncing_ = false;
    }

    bool discard() {
        return !(unsaved_ || key_dirty_) || host_->confirm(T(L"Ungesicherte Änderungen am Deck verwerfen?", L"Discard unsaved deck changes?"));
    }

    void choose(int index) {
        if (syncing_ || index == chosen_) return;
        if (!discard()) { decks_combo_->index = chosen_; return; }
        open(index);
    }

    void open(int index) {
        if (index < 0 || index >= int(decks_.size())) return;
        chosen_ = index;
        working_ = decks_[size_t(index)];
        folder_.clear();
        unsaved_ = false;
        grid_->selected = 0;
        syncing_ = true;
        decks_combo_->index = index;
        name_->set_text(widen(working_.name));
        grid_size_->index = working_.columns == 3 ? 0 : working_.columns == 4 ? 1 : 2;
        syncing_ = false;
        status_->text = T(L"Gespeichert.", L"Saved.");
        list_folders();
        sync_key();
    }

    void list_folders() {
        syncing_ = true;
        folders_->options = {T(L"Hauptseite", L"Main page")};
        folder_target_->options.clear();
        int at = 0;
        for (size_t i = 0; i < working_.folders.size(); ++i) {
            const auto& f = working_.folders[i];
            folders_->options.emplace_back(widen("▸ " + f.name));
            folder_target_->options.emplace_back(widen(f.name));
            if (f.id == folder_) at = int(i) + 1;
        }
        folders_->index = at;
        syncing_ = false;
    }

    void sync_key() {
        if (chosen_ < 0) return;
        slot_ = grid_->selected;
        key_dirty_ = false;
        const deck::Key* found = nullptr;
        for (const auto& k : keys())
            if (k.slot == grid_->selected) found = &k;
        const deck::Json j = found ? deck::to_json(single(*found))["keys"][0] : deck::Json::object();
        const auto action = j.value("action", deck::Json::object());
        const auto type = action.value("type", std::string());
        const auto target = action.value("target", std::string());
        syncing_ = true;
        type_->index = index_of(type_ids, type);
        label_->set_text(widen(found ? found->label : ""));
        target_->set_text(widen(type == "media" || type == "folder" || type == "macro" ? "" : target));
        args_->set_text(widen(action.value("args", std::string())));
        media_->index = type == "media" ? index_of(media_ids, target) : 0;
        macro_->set_text(widen(found ? crlf(deck::steps_to_text(found->steps)) : ""));
        int folder = -1;
        for (size_t i = 0; i < working_.folders.size(); ++i)
            if (working_.folders[i].id == target) folder = int(i);
        folder_target_->index = folder;
        icon_->index = index_of(icon_ids, found ? found->icon : "");
        effect_->index = index_of(effect_ids, j.value("effect", std::string("none")));
        confirm_->on = found && found->confirm;
        image_ = found ? found->image : "";
        syncing_ = false;
        show_fields();
        show_image();
        render();
    }

    static std::string crlf(const std::string& text) {
        std::string out;
        for (const char c : text) {
            if (c == '\n') out += '\r';
            out += c;
        }
        return out;
    }

    // Eine Taste als eigenes Dokument (für die gemeinsame JSON-Form).
    static deck::Deck single(deck::Key key) {
        deck::Deck d;
        d.keys = {std::move(key)};
        return d;
    }

    void show_fields() {
        const auto& type = type_ids[size_t(std::max(0, type_->index))];
        target_row_->visible = type == "program" || type == "url" || type == "hotkey" || type == "text" || type == "ha";
        browse_row_->visible = args_row_->visible = type == "program";
        media_row_->visible = type == "media";
        macro_row_->visible = type == "macro";
        folder_row_->visible = type == "folder";
        host_->relayout();
    }

    void show_image() {
        image_label_->text = image_.empty() ? T(L"Kein eigenes Bild.", L"No own image.")
                                            : Text(L"Bild: " + widen(image_), L"Image: " + widen(image_));
        host_->relayout();
    }

    void render() {
        if (chosen_ < 0) return;
        auto shown = working_;
        shown.keys = keys();   // Vorschau der gewählten Ebene
        grid_->columns = shown.columns;
        grid_->rows = shown.rows;
        deck::DrawInput input;
        input.deck = &shown;
        input.view = "editor";
        input.directory = directory();
        input.width = preview_w;
        input.height = preview_h;
        input.clock = "09:41";
        {
            std::lock_guard lock(render::mutex());
            grid_->image = deck::draw(session_, input).page.image;
        }
        ++grid_->version;
        host_->relayout();
    }

    void changed() {
        unsaved_ = true;
        status_->text = T(L"Nicht gespeichert.", L"Not saved.");
        render();
    }

    // Übernimmt die Felder in das Arbeits-Deck; false = Eingabe ungültig (Meldung gezeigt).
    bool apply_key() {
        if (!ready()) return false;
        const int slot = slot_;
        const auto type = type_ids[size_t(std::max(0, type_->index))];
        auto fail = [this](const wchar_t* de, const wchar_t* en) {
            host_->toast(T(de, en), ToastKind::Error);
            return false;
        };
        auto next = working_;
        std::vector<deck::Key>* list = &next.keys;
        for (auto& f : next.folders)
            if (f.id == folder_) list = &f.keys;
        std::erase_if(*list, [slot](const deck::Key& k) { return k.slot == slot; });
        if (!type.empty()) {
            deck::Json action{{"type", type}};
            auto target = narrow(target_->text());
            if (type == "media") target = media_ids[size_t(std::max(0, media_->index))];
            if (type == "folder") {
                if (!folder_.empty()) return fail(L"Ordner gibt es nur auf der Hauptseite.", L"Folders only on the main page.");
                if (folder_target_->index < 0) return fail(L"Zielordner wählen.", L"Choose a target folder.");
                target = working_.folders[size_t(folder_target_->index)].id;
            }
            if (type == "hotkey" && deck::parse_hotkey(target).empty())
                return fail(L"Tastenkombi nicht erkannt, z. B. ctrl+alt+s.", L"Hotkey not recognised, e.g. ctrl+alt+s.");
            if (type != "macro" && type != "back") action["target"] = target;
            if (type == "program") action["args"] = narrow(args_->text());
            if (type == "macro") {
                const auto steps = deck::steps_from_text(narrow(macro_->text()));
                if (!steps || steps->empty()) return fail(L"Makro: eine Zeile ist ungültig.", L"Macro: one line is invalid.");
                for (const auto& s : *steps)
                    if (s.type == deck::Type::hotkey && deck::parse_hotkey(s.target).empty())
                        return fail(L"Makro: Tastenkombi nicht erkannt.", L"Macro: hotkey not recognised.");
                deck::Key holder;
                holder.action.type = deck::Type::macro;
                holder.steps = *steps;
                action["steps"] = deck::to_json(single(holder))["keys"][0]["action"]["steps"];
            }
            deck::Json key{{"slot", slot}, {"label", narrow(label_->text())}, {"action", action},
                           {"confirm", confirm_->on}, {"icon", icon_ids[size_t(std::max(0, icon_->index))]},
                           {"image", image_}, {"effect", effect_ids[size_t(std::max(0, effect_->index))]}};
            auto probe = deck::to_json(deck::Deck{"probe", "", next.columns, next.rows});
            probe["keys"] = deck::Json::array({key});
            probe["folders"] = deck::to_json(next)["folders"];
            const auto parsed = deck::parse(probe.dump());
            if (!parsed) return fail(L"Eingabe ungültig: Ziel prüfen.", L"Invalid input: check the target.");
            list->push_back(parsed->keys.front());
        }
        // Ordner ohne Öffner-Taste wären unerreichbar.
        auto orphaned = [&next](const deck::Folder& f) {
            return std::none_of(next.keys.begin(), next.keys.end(), [&f](const deck::Key& k) {
                return k.action.type == deck::Type::folder && k.action.target == f.id;
            });
        };
        const auto orphan = std::find_if(next.folders.begin(), next.folders.end(), orphaned);
        if (orphan != next.folders.end()) {
            if (!host_->confirm(T(L"Damit wird auch der Ordner samt Inhalt gelöscht. Fortfahren?",
                                  L"This also deletes the folder and its keys. Continue?"))) return false;
            std::erase_if(next.folders, orphaned);
        }
        working_ = std::move(next);
        key_dirty_ = false;
        list_folders();
        changed();
        return true;
    }

    void resize() {
        if (!ready()) return;
        const int columns = grid_size_->index == 0 ? 3 : grid_size_->index == 1 ? 4 : 5, rows = columns == 3 ? 2 : 3;
        auto fits = [&](const std::vector<deck::Key>& list) {
            return std::all_of(list.begin(), list.end(), [&](const deck::Key& k) { return k.slot < columns * rows; });
        };
        bool all = fits(working_.keys);
        for (const auto& f : working_.folders) all = all && fits(f.keys);
        if (!all && !host_->confirm(T(L"Tasten außerhalb des kleineren Rasters werden entfernt. Fortfahren?",
                                      L"Keys outside the smaller grid will be removed. Continue?"))) {
            grid_size_->index = working_.columns == 3 ? 0 : working_.columns == 4 ? 1 : 2;
            return;
        }
        working_.columns = columns;
        working_.rows = rows;
        auto trim = [&](std::vector<deck::Key>& list) {
            std::erase_if(list, [&](const deck::Key& k) { return k.slot >= columns * rows; });
        };
        trim(working_.keys);
        for (auto& f : working_.folders) trim(f.keys);
        grid_->selected = std::min(grid_->selected, columns * rows - 1);
        unsaved_ = true;
        grid_->columns = columns;
        grid_->rows = rows;
        sync_key();
    }

    void add_folder() {
        if (!ready()) return;
        if (!folder_.empty()) { host_->toast(T(L"Ordner gibt es nur auf der Hauptseite.", L"Folders only on the main page."), ToastKind::Error); return; }
        const int slot = grid_->selected;
        if (std::any_of(working_.keys.begin(), working_.keys.end(), [slot](const deck::Key& k) { return k.slot == slot; })) {
            host_->toast(T(L"Dafür eine leere Taste wählen.", L"Select an empty key first."), ToastKind::Error);
            return;
        }
        if (working_.folders.size() >= deck::folder_limit) {
            host_->toast(T(L"Höchstens 16 Ordner.", L"At most 16 folders."), ToastKind::Error);
            return;
        }
        deck::Folder folder;
        for (int i = 1;; ++i) {
            folder.id = "ordner-" + std::to_string(i);
            if (!working_.folder(folder.id)) {
                folder.name = narrow(label_->text());
                if (folder.name.empty()) folder.name = (host_->english() ? "Folder " : "Ordner ") + std::to_string(i);
                break;
            }
        }
        deck::Key back;
        back.slot = 0;
        back.label = host_->english() ? "Back" : "Zurück";
        back.action.type = deck::Type::back;
        folder.keys = {back};
        deck::Key opener;
        opener.slot = slot;
        opener.label = folder.name;
        opener.action = {deck::Type::folder, folder.id};
        working_.folders.push_back(folder);
        working_.keys.push_back(opener);
        list_folders();
        unsaved_ = true;
        sync_key();
    }

    void create() {
        if (!loaded_ || !discard()) return;
        if (decks_.size() >= deck::deck_limit) { host_->toast(T(L"Höchstens 16 Decks.", L"At most 16 decks."), ToastKind::Error); return; }
        deck::Deck d;
        for (int i = 1;; ++i) {
            d.id = "deck-" + std::to_string(i);
            if (std::none_of(decks_.begin(), decks_.end(), [&](const auto& x) { return x.id == d.id; })) {
                d.name = "Deck " + std::to_string(i);
                break;
            }
        }
        const bool en = host_->english();
        int slot = 0;
        for (const auto& [target, label] : {std::pair{"play_pause", "Play"}, std::pair{"volume_down", en ? "Quieter" : "Leiser"},
                                            std::pair{"volume_up", en ? "Louder" : "Lauter"}, std::pair{"mute", en ? "Mute" : "Stumm"}}) {
            deck::Key key;
            key.slot = slot++;
            key.label = label;
            key.action = {deck::Type::media, target};
            d.keys.push_back(key);
        }
        if (const auto error = deck::save(directory(), d); !error.empty()) { host_->toast(Text(widen(error)), ToastKind::Error); return; }
        decks_ = *deck::cached_decks(directory());
        chosen_ = -1;
        list_decks();
        for (size_t i = 0; i < decks_.size(); ++i)
            if (decks_[i].id == d.id) open(int(i));
    }

    void remove() {
        if (!ready() || !host_->confirm(T(L"Dieses Deck endgültig löschen?", L"Delete this deck for good?"))) return;
        if (const auto error = deck::erase(directory(), working_.id); !error.empty()) { host_->toast(Text(widen(error)), ToastKind::Error); return; }
        chosen_ = -1;
        grid_->image.reset();
        ++grid_->version;
        load();
    }

    void save() {
        if (!ready() || (key_dirty_ && !apply_key())) return;
        if (const auto error = deck::save(directory(), working_); !error.empty()) {
            host_->toast(Text(widen(error)), ToastKind::Error);
            return;
        }
        decks_ = *deck::cached_decks(directory());
        unsaved_ = false;
        list_decks();
        status_->text = T(L"Gespeichert.", L"Saved.");
        host_->app().mark_dirty();
        host_->toast(T(L"Deck gespeichert.", L"Deck saved."), ToastKind::Success);
        host_->relayout();
    }

    void browse_program() {
        const auto path = pick_file(host_->window(), L"Programme / Programs\0*.exe;*.lnk;*.bat;*.cmd\0*.*\0*.*\0");
        if (path.empty()) return;
        target_->set_text(widen(path));
        type_->index = index_of(type_ids, "program");
        confirm_->on = true;
        show_fields();
        host_->surface().invalidate();
    }

    // Das Bild wird in den Deck-Ordner kopiert; die Taste merkt sich nur den Dateinamen.
    void browse_image() {
        if (!ready()) return;
        const auto path = pick_file(host_->window(), L"PNG/GIF\0*.png;*.gif\0");
        if (path.empty()) return;
        const fs::path source(widen(path));
        std::error_code ec;
        if (fs::file_size(source, ec) > 4 * 1024 * 1024 || ec) {
            host_->toast(T(L"Bild zu groß (höchstens 4 MB, 512×512 bei GIF).", L"Image too large (4 MB, 512×512 for GIF)."), ToastKind::Error);
            return;
        }
        auto extension = source.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (extension != ".png" && extension != ".gif") return;
        fs::create_directories(directory(), ec);
        std::string name;
        for (int i = 1; i < 1000; ++i) {
            name = "bild-" + std::to_string(i) + extension;
            if (!fs::exists(directory() / name, ec)) break;
        }
        if (!fs::copy_file(source, directory() / name, ec)) {
            host_->toast(T(L"Bild nicht kopiert.", L"Image not copied."), ToastKind::Error);
            return;
        }
        image_ = name;
        show_image();
    }
};

}  // namespace

std::unique_ptr<Page> make_deck_page() { return std::make_unique<DeckPage>(); }

}  // namespace fl::ui
