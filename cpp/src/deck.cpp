// © 2026 FuchsLabs – FuchsDeck: Dokument prüfen und Raster berechnen.
#include "deck.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <set>
#include <utility>

namespace fl::deck {
namespace {

constexpr std::array<std::pair<Type, std::string_view>, 10> types{{
    {Type::program, "program"}, {Type::url, "url"}, {Type::hotkey, "hotkey"}, {Type::text, "text"},
    {Type::media, "media"}, {Type::home_assistant, "ha"}, {Type::macro, "macro"},
    {Type::folder, "folder"}, {Type::back, "back"}, {Type::wait, "wait"}}};
constexpr std::array<std::pair<Effect, std::string_view>, 5> effects{{
    {Effect::none, "none"}, {Effect::pulse, "pulse"}, {Effect::flame, "flame"},
    {Effect::bars, "bars"}, {Effect::blink, "blink"}}};
constexpr std::array<std::string_view, 7> media_keys{"play_pause", "next", "previous", "volume_up", "volume_down", "mute", "mic_mute"};

// Maße des Entwurfs (480×320).
constexpr double design_w = 480, design_h = 320, header = 34, footer = 18, pad = 8, gap = 8;

template <class Table, class Value>
std::string_view name_of(const Table& table, Value value) {
    for (const auto& [v, n] : table) if (v == value) return n;
    return {};
}

template <class Value, class Table>
std::optional<Value> value_of(const Table& table, std::string_view name) {
    for (const auto& [v, n] : table) if (n == name) return v;
    return {};
}

// Fehlend = leer; falscher Typ oder zu lang = ungültig.
bool read_string(const Json& j, const char* key, std::string& out, size_t limit) {
    const auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_string()) return false;
    out = it->get<std::string>();
    return out.size() <= limit && out.find('\0') == std::string::npos;
}

bool read_int(const Json& j, const char* key, int& out, int low, int high) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_integer()) return false;
    const auto v = it->get<long long>();
    if (v < low || v > high) return false;
    out = static_cast<int>(v);
    return true;
}

bool plain_file_name(const std::string& name) {
    if (name.empty()) return true;
    if (name.front() == '.' || name.find("..") != std::string::npos) return false;
    return name.find_first_of("/\\:*?\"<>|") == std::string::npos;
}

bool web_url(std::string_view url) {
    return (url.starts_with("https://") && url.size() > 8) || (url.starts_with("http://") && url.size() > 7);
}

std::optional<Step> parse_step(const Json& j, bool inside_macro) {
    if (!j.is_object()) return {};
    std::string type_name;
    Step step;
    if (!read_string(j, "type", type_name, 16)) return {};
    const auto type = value_of<Type>(types, type_name);
    if (!type) return {};
    step.type = *type;
    if (!read_string(j, "target", step.target, target_limit) || !read_string(j, "args", step.args, target_limit)) return {};
    switch (step.type) {
        case Type::wait:
            if (!inside_macro || !read_int(j, "ms", step.wait_ms, 1, wait_limit_ms)) return {};
            break;
        case Type::url:
            if (!web_url(step.target)) return {};
            break;
        case Type::media:
            if (std::find(media_keys.begin(), media_keys.end(), step.target) == media_keys.end()) return {};
            break;
        case Type::text:
            if (step.target.empty() || step.target.size() > text_limit) return {};
            break;
        case Type::macro:
        case Type::folder:
        case Type::back:
            if (inside_macro) return {};
            break;
        default:
            if (step.target.empty()) return {};
    }
    return step;
}

std::optional<Key> parse_key(const Json& j, int slots) {
    if (!j.is_object()) return {};
    Key key;
    if (!read_int(j, "slot", key.slot, 0, slots - 1)) return {};
    if (!read_string(j, "label", key.label, label_limit) || !read_string(j, "icon", key.icon, 32) ||
        !read_string(j, "image", key.image, 128) || !plain_file_name(key.image)) return {};
    std::string effect = "none";
    if (!read_string(j, "effect", effect, 16)) return {};
    const auto parsed_effect = value_of<Effect>(effects, effect);
    if (!parsed_effect) return {};
    key.effect = *parsed_effect;
    const auto action = j.find("action");
    if (action == j.end()) return {};
    const auto step = parse_step(*action, false);
    if (!step) return {};
    key.action = *step;
    if (key.action.type == Type::macro) {
        const auto list = action->find("steps");
        if (list == action->end() || !list->is_array() || list->empty() || list->size() > step_limit) return {};
        for (const auto& item : *list) {
            const auto inner = parse_step(item, true);
            if (!inner) return {};
            key.steps.push_back(*inner);
        }
    }
    key.confirm = confirm_by_default(key.action.type);
    if (const auto confirm = j.find("confirm"); confirm != j.end()) {
        if (!confirm->is_boolean()) return {};
        key.confirm = confirm->get<bool>();
    }
    return key;
}

bool parse_keys(const Json& j, int slots, std::vector<Key>& out) {
    const auto list = j.find("keys");
    if (list == j.end()) return true;
    if (!list->is_array() || list->size() > static_cast<size_t>(slots)) return false;
    std::set<int> used;
    for (const auto& item : *list) {
        auto key = parse_key(item, slots);
        if (!key || !used.insert(key->slot).second) return false;
        out.push_back(std::move(*key));
    }
    return true;
}

Json step_json(const Step& step) {
    Json j{{"type", name_of(types, step.type)}};
    if (!step.target.empty()) j["target"] = step.target;
    if (!step.args.empty()) j["args"] = step.args;
    if (step.type == Type::wait) j["ms"] = step.wait_ms;
    return j;
}

Json keys_json(const std::vector<Key>& keys) {
    Json out = Json::array();
    for (const auto& key : keys) {
        Json j{{"slot", key.slot}, {"label", key.label}, {"action", step_json(key.action)}, {"confirm", key.confirm}};
        if (!key.icon.empty()) j["icon"] = key.icon;
        if (!key.image.empty()) j["image"] = key.image;
        if (key.effect != Effect::none) j["effect"] = name_of(effects, key.effect);
        if (key.action.type == Type::macro) {
            j["action"]["steps"] = Json::array();
            for (const auto& step : key.steps) j["action"]["steps"].push_back(step_json(step));
        }
        out.push_back(std::move(j));
    }
    return out;
}

}  // namespace

const Folder* Deck::folder(std::string_view folder_id) const {
    for (const auto& f : folders) if (f.id == folder_id) return &f;
    return nullptr;
}

bool valid_id(std::string_view id) {
    return !id.empty() && id.size() <= 40 && std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

bool valid_grid(int columns, int rows) {
    return (columns == 3 && rows == 2) || (columns == 4 && rows == 3) || (columns == 5 && rows == 3);
}

bool confirm_by_default(Type type) { return type == Type::program || type == Type::macro; }

Rect key_rect(const Deck& deck, int slot, int width, int height) {
    if (!valid_grid(deck.columns, deck.rows) || slot < 0 || slot >= deck.columns * deck.rows) return {};
    const double sx = width / design_w, sy = height / design_h;
    const double cell_w = (design_w - 2 * pad - gap * (deck.columns - 1)) / deck.columns;
    const double cell_h = (design_h - header - footer - 2 * pad - gap * (deck.rows - 1)) / deck.rows;
    const double x = pad + (slot % deck.columns) * (cell_w + gap);
    const double y = header + pad + (slot / deck.columns) * (cell_h + gap);
    const int x0 = static_cast<int>(std::lround(x * sx)), y0 = static_cast<int>(std::lround(y * sy));
    return {x0, y0, static_cast<int>(std::lround((x + cell_w) * sx)) - x0,
            static_cast<int>(std::lround((y + cell_h) * sy)) - y0};
}

std::optional<int> slot_at(const Deck& deck, int x, int y, int width, int height) {
    for (int slot = 0; slot < deck.columns * deck.rows; ++slot) {
        const auto r = key_rect(deck, slot, width, height);
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return slot;
    }
    return {};
}

std::optional<Deck> parse(std::string_view bytes) {
    if (bytes.size() > file_limit) return {};
    const auto j = Json::parse(bytes, nullptr, false);
    if (!j.is_object()) return {};
    Deck deck;
    if (!read_string(j, "id", deck.id, 40) || !valid_id(deck.id) || !read_string(j, "name", deck.name, label_limit)) return {};
    if (j.contains("columns") || j.contains("rows"))
        if (!read_int(j, "columns", deck.columns, 1, 5) || !read_int(j, "rows", deck.rows, 1, 3)) return {};
    if (!valid_grid(deck.columns, deck.rows)) return {};
    const int slots = deck.columns * deck.rows;
    if (!parse_keys(j, slots, deck.keys)) return {};
    if (const auto folders = j.find("folders"); folders != j.end()) {
        if (!folders->is_array() || folders->size() > folder_limit) return {};
        std::set<std::string> ids;
        for (const auto& item : *folders) {
            Folder folder;
            if (!item.is_object() || !read_string(item, "id", folder.id, 40) || !valid_id(folder.id) ||
                !ids.insert(folder.id).second || !read_string(item, "name", folder.name, label_limit) ||
                !parse_keys(item, slots, folder.keys)) return {};
            deck.folders.push_back(std::move(folder));
        }
    }
    // Ordner-Tasten müssen auf vorhandene Ordner zeigen; Unterordner gibt es nicht.
    for (const auto& key : deck.keys)
        if (key.action.type == Type::folder && !deck.folder(key.action.target)) return {};
    for (const auto& folder : deck.folders)
        for (const auto& key : folder.keys)
            if (key.action.type == Type::folder) return {};
    return deck;
}

std::optional<std::vector<Step>> steps_from_text(std::string_view text) {
    auto trim = [](std::string_view v) {
        const auto first = v.find_first_not_of(" \t\r");
        return first == std::string_view::npos ? std::string_view() : v.substr(first, v.find_last_not_of(" \t\r") - first + 1);
    };
    std::vector<Step> steps;
    while (!text.empty()) {
        const auto end = text.find('\n');
        const auto line = trim(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        if (line.empty()) continue;
        const auto space = line.find(' ');
        if (space == std::string_view::npos) return {};
        const auto word = line.substr(0, space);
        auto rest = trim(line.substr(space + 1));
        Json j{{"type", word}};
        if (word == "wait") {
            int seconds = 0;
            const auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), seconds);
            if (ec != std::errc() || ptr != rest.data() + rest.size() || seconds < 1 || seconds > wait_limit_ms / 1000) return {};
            j["ms"] = seconds * 1000;
        } else if (word == "program") {
            const auto bar = rest.find('|');
            j["target"] = trim(rest.substr(0, bar));
            if (bar != std::string_view::npos) j["args"] = trim(rest.substr(bar + 1));
        } else {
            j["target"] = rest;
        }
        const auto step = parse_step(j, true);
        if (!step || steps.size() >= step_limit) return {};
        steps.push_back(*step);
    }
    return steps;
}

std::string steps_to_text(const std::vector<Step>& steps) {
    std::string out;
    for (const auto& step : steps) {
        out += name_of(types, step.type);
        out += ' ';
        out += step.type == Type::wait ? std::to_string(std::max(1, step.wait_ms / 1000)) : step.target;
        if (!step.args.empty()) out += " | " + step.args;
        out += '\n';
    }
    return out;
}

Json to_json(const Deck& deck) {
    Json j{{"id", deck.id}, {"name", deck.name}, {"columns", deck.columns}, {"rows", deck.rows},
           {"keys", keys_json(deck.keys)}, {"folders", Json::array()}};
    for (const auto& folder : deck.folders)
        j["folders"].push_back({{"id", folder.id}, {"name", folder.name}, {"keys", keys_json(folder.keys)}});
    return j;
}

}  // namespace fl::deck
