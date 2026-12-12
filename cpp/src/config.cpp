// © 2026 FuchsLabs
#include "config.h"
#include "deck.h"
#include "custom_view.h"
#include "output_config.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>

#include <toml++/toml.hpp>

#include "secure.h"
#include "theme.h"
#include "tmdb_logic.h"
#include "football.h"
#include "util.h"

namespace fl::config {

const std::vector<std::string> PAGES = {"system", "friends", "discord", "bf6", "rss", "streaming", "football", "homeassistant", "spotify", "ai"};

bool is_page_key(const std::string& k) {
    if (std::count(PAGES.begin(), PAGES.end(), k)) return true;
    if (k.starts_with("custom:")) return custom::valid_id(k.substr(7));
    if (k.starts_with("deck:")) return deck::valid_id(k.substr(5));
    // Plugin-Seiten: "plugin:<id>"
    if (k.size() <= 7 || k.size() > 100 || k.rfind("plugin:", 0) != 0) return false;
    return std::none_of(k.begin(), k.end(), [](unsigned char ch) { return ch < 0x20 || ch == 0x7F; });
}

using Key = std::pair<std::string, std::string>;

const ojson& defaults() {
    static const ojson d = [] {
        ojson j;
        // Schema-Version der Konfiguration (2 = display.outputs als Liste); fehlt sie, wird in load() migriert
        j["meta"] = {{"config_version", CONFIG_VERSION}};
        // target_displays ersetzt target_display (bleibt als Alias gültig): "all" | "primary" | "network" | Layout-IDs
        j["game_mode"] = {{"enabled",false},{"live_page",false},{"target_display","primary"},{"target_displays",ojson::array({"primary"})},{"view",""},{"intro",true},{"reduce_motion",false},{"ping_target","1.1.1.1"},{"additional_games",""},{"exclusions",""}};
        j["ai"] = {{"port",18765},{"enabled",false},{"automatic_usage",false},{"codex_real_account",false},{"claude_real_account",false}};
        j["discord"] = {{"enabled", true}, {"token", ""}, {"guild_ids", ojson::array()}, {"friend_ids", ojson::array()},
                        {"ignore_ids", ojson::array()}, {"show_offline", false}};
        j["display"] = {{"port", "AUTO"}, {"orientation", "landscape"}, {"keepout", {{"top",0},{"right",0},{"bottom",0},{"left",0}}}, {"brightness", 50}, {"reset_on_start", true},
                        {"page_seconds", 15}, {"animation_fps", 60}, {"page_transition", "auto"}, {"pages", PAGES}, {"visible_pages", PAGES}, {"title", "Discord-Freunde"},
                        {"screen_off_on_exit", true}, {"theme", theme::DEFAULT_ID},
                        // Ausgabe: serial = USB-Display (3,5"), monitor = HDMI/USB-C-Bildschirm als Vollbildfenster
                        // output/port/monitor: Altfelder, spiegeln outputs[0] (Downgrade-Kompatibilität); maßgeblich ist outputs
                        {"output", "serial"}, {"monitor", ""}, {"touch", true}, {"outputs", ojson::array()},
                        // sync: lokale Ausgänge zeigen dieselbe Seite wie der erste (eigenes Layout je Ausgang); aus = eigene Seitenrotation je Ausgang
                        {"sync", true},
                        // Eigene Farben (theme = "eigen"): Vorlage plus #RRGGBB-Werte; leer = Farbe der Vorlage
                        {"color_base", "hell"}, {"color_bg", ""}, {"color_card", ""}, {"color_header", ""},
                        {"color_accent", ""}, {"color_text", ""}, {"color_muted", ""}};
        j["system"] = {{"enabled", true}, {"hardware_hud", false}, {"hardware_hud_fps", 60},
                       {"hud_colors", "theme"}, {"hud_color_primary", ""}, {"hud_color_secondary", ""}, {"hud_color_background", ""}, {"title", "System"}, {"net_adapter", ""}, {"net_unit", "bit"},
                       {"disk", "C:"}, {"cpu_temp_sensor", ""}, {"cpu_fan_sensor", ""}};
        j["friends"] = {{"enabled", false}, {"title", "Freunde"}, {"include_discord", true}, {"auto_merge", true},
                        {"show_offline", false}, {"steam_api_key", ""}, {"steam_id", ""}, {"xbox_api_key", ""}, {"psn_npsso", ""},
                        {"links", ojson::array()}, {"aliases", ojson::array()}};
        j["bf6"] = {{"enabled", false}, {"players", ojson::array()}, {"refresh_minutes", 15},
                    {"title", "Battlefield 6 · Rangliste"}};
        j["rss"] = {{"enabled", false}, {"feeds", ojson::array()}, {"refresh_minutes", 30}, {"max_items", 4},
                    {"max_per_feed", 1}, {"title", "Blog-Updates"}};
        // Streaming-Neustarts (TMDB API v3): region leer = aus der App-Sprache (de → DE, en → US);
        // providers = Zeilen „ID|Name“ (TMDB-Provider-IDs); refresh_minutes mindestens 60 (Cache 1 h)
        j["streaming"] = {{"enabled", false}, {"title", "Neu bei Streaming"}, {"api_key", ""}, {"region", ""},
                          {"providers", tmdb::default_provider_lines()}, {"max_items", 5}, {"refresh_minutes", 60}};
        j["football"] = {{"enabled", false}, {"title", "Fußball"}, {"favourites", ojson::array()}};
        j["homeassistant"] = {{"enabled", false}, {"title", "Home Assistant"}, {"url", ""}, {"token", ""},
                              {"entities", ojson::array()}};
        j["spotify"] = {{"enabled", false}, {"title", "Spotify"}, {"client_id", ""}, {"amp", true}, {"amp_color", "level"}};
        // Companion-App (Android) im Heimnetz: standardmäßig aus; Port nie der der Einstellungsseite
        j["companion"] = {{"enabled", false}, {"port", 8777}, {"page_seconds", 15}, {"pages", PAGES}, {"sync", true}, {"keepout", {{"top",0},{"right",0},{"bottom",0},{"left",0}}}};
        j["ui"] = {{"enabled", true}, {"port", 8765}, {"setup_done", false}, {"language", "de"}, {"update_check", true}, {"plugin_store", true},
                   // Darstellung des nativen Einstellungsfensters: auto = wie Windows
                   {"settings_theme", "auto"}, {"standard_theme_choice", "new"}};
        return j;
    }();
    return d;
}

// (min, max) für Zahlenwerte
static const std::map<Key, std::pair<long long, long long>> LIMITS = {
    {{"display", "animation_fps"}, {5, 60}},
    {{"system", "hardware_hud_fps"}, {5, 60}},
    {{"display", "brightness"}, {0, 100}}, {{"display", "page_seconds"}, {3, 600}},
    {{"bf6", "refresh_minutes"}, {5, 240}}, {{"rss", "refresh_minutes"}, {10, 720}},
    {{"streaming", "max_items"}, {1, tmdb::MAX_ITEMS}}, {{"streaming", "refresh_minutes"}, {tmdb::MIN_REFRESH_MINUTES, 720}},
    {{"rss", "max_items"}, {1, 4}},        {{"rss", "max_per_feed"}, {1, 4}},
    {{"ui", "port"}, {1024, 65535}},
    {{"companion", "port"}, {1024, 65535}}, {{"companion", "page_seconds"}, {3, 600}},
};
static const std::map<Key, std::vector<std::string>> CHOICES = {
    {{"display", "orientation"}, {"landscape", "reverse_landscape", "portrait", "reverse_portrait"}},
    {{"system", "net_unit"}, {"bit", "byte"}},
    {{"system", "hud_colors"}, {"theme", "neon", "custom"}},
    {{"display", "color_base"}, {"hell", "dunkel"}},
    {{"display", "page_transition"}, {"auto", "fade", "slide", "none"}},
    {{"display", "output"}, {"serial", "monitor", "network"}},
    {{"ui", "language"}, {"de", "en"}},
    {{"ui", "settings_theme"}, {"auto", "hell", "dunkel", "windows"}},
    {{"ui", "standard_theme_choice"}, {"new", "pending", "accepted", "declined"}},
};
static const std::set<Key> ID_LISTS = {{"discord", "guild_ids"}, {"discord", "friend_ids"}, {"discord", "ignore_ids"}};
static const std::vector<Key> SECRETS = {{"discord", "token"}, {"friends", "steam_api_key"}, {"friends", "xbox_api_key"}, {"friends", "psn_npsso"},
                                         {"homeassistant", "token"}, {"streaming", "api_key"}};

bool is_color_key(const std::string& key) {
    static const std::set<std::string> k = {"color_bg", "color_card", "color_header", "color_accent", "color_text",
                                            "color_muted"};
    return k.count(key) > 0;
}

static bool is_secret(const std::string& sec, const std::string& key) {
    return std::find(SECRETS.begin(), SECRETS.end(), Key{sec, key}) != SECRETS.end();
}

// Wert als Text wie Pythons str()
static std::string py_str(const ojson& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "True" : "False";
    if (v.is_null()) return "None";
    return v.dump();
}

// ---------- TOML lesen ----------
static ojson from_toml(const toml::node& n) {
    if (auto t = n.as_table()) {
        ojson o = ojson::object();
        for (auto& [k, v] : *t) o[std::string(k.str())] = from_toml(v);
        return o;
    }
    if (auto a = n.as_array()) {
        ojson arr = ojson::array();
        for (auto& v : *a) arr.push_back(from_toml(v));
        return arr;
    }
    if (auto s = n.as_string()) return s->get();
    if (auto i = n.as_integer()) return i->get();
    if (auto f = n.as_floating_point()) return f->get();
    if (auto b = n.as_boolean()) return b->get();
    std::ostringstream ss;  // Datum/Uhrzeit: als Text
    if (auto d = n.as_date()) ss << *d;
    else if (auto t = n.as_time()) ss << *t;
    else if (auto dt = n.as_date_time()) ss << *dt;
    return ss.str();
}

static ojson read_toml(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(f)), {});
    if (data.size() >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF)
        data.erase(0, 3);
    toml::table t = toml::parse(data, u8(path));  // wirft toml::parse_error
    return from_toml(t);
}

// The legacy HUD-only rate is retained as an import alias for local test configurations.
static void import_animation_fps(ojson& cfg, const ojson& provided);

static const ojson* user_value(const ojson& user, const char* sec, const char* key) {
    if (!user.is_object() || !user.contains(sec) || !user[sec].is_object() || !user[sec].contains(key)) return nullptr;
    return &user[sec][key];
}

// Legacy fields (display.output/port/monitor, game_mode.target_display) mirror the first entry of the new lists,
// so an older build reading the same file still finds a sensible single output.
static void mirror_outputs_to_legacy(ojson& cfg) {
    if (!cfg.is_object()) return;
    if (cfg.contains("display") && cfg["display"].is_object()) {
        auto& d = cfg["display"];
        if (d.contains("outputs") && d["outputs"].is_array() && !d["outputs"].empty() && d["outputs"][0].is_object()) {
            const ojson& first = d["outputs"][0];
            const std::string type = first.value("type", "");
            if (type == "serial" || type == "monitor" || type == "network") {
                d["output"] = type;
                if (type == "serial" && first.value("port", ojson("")).is_string()) d["port"] = first.value("port", "AUTO");
                if (type == "monitor" && first.value("monitor", ojson("")).is_string()) d["monitor"] = first.value("monitor", "");
                // Weitere Felder nur, wenn der Eintrag sie hat (ältere Builds lesen display.* statt der Liste)
                for (const char* k : {"orientation", "brightness", "touch", "reset_on_start", "keepout"})
                    if (first.contains(k)) d[k] = first[k];
            }
        }
    }
    if (cfg.contains("game_mode") && cfg["game_mode"].is_object()) {
        auto& g = cfg["game_mode"];
        if (g.contains("target_displays") && g["target_displays"].is_array() && !g["target_displays"].empty() &&
            g["target_displays"][0].is_string()) {
            const std::string first = g["target_displays"][0].get<std::string>();
            g["target_display"] = (first == "all" || first == "network") ? std::string("primary") : first;
        }
    }
}

// Version 1 -> 2 (nur im Speicher; save() schreibt beim nächsten Speichern). Geprüft wird das Nutzerdokument:
// meta.config_version fehlt oder display.outputs fehlt/leer/ungültig -> ein Eintrag aus den alten Feldern.
// Eine gültige, nicht leere Liste bleibt auch ohne meta erhalten (handgeschrieben; sonst gingen die Einträge verloren).
static void migrate_outputs(ojson& cfg, const ojson& user) {
    ojson valid;
    if (const ojson* list = user_value(user, "display", "outputs"); list && list->is_array() && !list->empty()) {
        try {
            valid = normalize_outputs(*list);
        } catch (const std::exception&) {
        }
    }
    if (!valid.is_array()) {
        // Eintrag vorhanden, aber ungültig: Rückfall auf die Altfelder (Verhalten unverändert), nur melden
        if (const ojson* raw = user_value(user, "display", "outputs"); raw && !(raw->is_array() && raw->empty())) {
            std::string why = "Liste erwartet / list required";
            if (raw->is_array()) {
                try { (void)normalize_outputs(*raw); } catch (const std::exception& e) { why = e.what(); }
            }
            LOGW("config", "display.outputs ungültig, alte Felder (display.output/port/…) gelten / display.outputs invalid, using legacy fields: %s", why.c_str());
        }
        cfg["display"]["outputs"] = legacy_outputs(cfg);
    } else {
        cfg["display"]["outputs"] = valid;
    }
    long long version = CONFIG_VERSION;
    if (const ojson* v = user_value(user, "meta", "config_version"); v && v->is_number_integer()) version = std::max<long long>(version, v->get<long long>());
    cfg["meta"]["config_version"] = version;
    // game_mode.target_display (alt) -> target_displays = [alter Wert]
    ojson targets;
    try {
        if (const ojson* t = user_value(user, "game_mode", "target_displays"))
            targets = normalize_target_displays(*t);
        else if (const ojson* old = user_value(user, "game_mode", "target_display"))
            targets = normalize_target_displays(ojson::array({*old}));
    } catch (const std::exception&) {
        targets = ojson();
    }
    cfg["game_mode"]["target_displays"] = targets.is_array() ? targets : ojson::array({"primary"});
    mirror_outputs_to_legacy(cfg);
}

ojson load(const std::filesystem::path& path) {
    ojson cfg = defaults();
    ojson user = ojson::object();
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        // Alte Installationen behalten auch bei fehlendem theme-Schlüssel ihren alten Standard.
        cfg["display"]["theme"] = "hell";
        cfg["ui"]["standard_theme_choice"] = "pending";
        user = read_toml(path);
        for (auto& [sec, vals] : user.items()) {
            if (!vals.is_object()) continue;
            if (!cfg.contains(sec)) cfg[sec] = ojson::object();
            for (auto& [k, v] : vals.items()) cfg[sec][k] = v;
        }
        // Inspect the user document rather than defaults: an old explicit 60 must survive migration.
        import_animation_fps(cfg, user);
    }
    migrate_outputs(cfg, user);
    for (auto& [sec, key] : SECRETS) cfg[sec][key] = secure::unprotect(py_str(cfg[sec].value(key, ojson(""))));
    // Seiten, die eine ältere Konfiguration noch nicht kennt (z. B. "friends"), hinten anhängen
    std::vector<std::string> pages;
    if (cfg["display"]["pages"].is_array())
        for (auto& p : cfg["display"]["pages"])
            if (p.is_string() && is_page_key(p.get<std::string>()) &&
                !std::count(pages.begin(), pages.end(), p.get<std::string>()))
                pages.push_back(p.get<std::string>());
    // Neue Seite „Fußball“: bestehende Sichtbarkeitslisten kennen sie nicht und würden sie sonst nie zeigen
    // (sie bleibt trotzdem aus, bis football.enabled gesetzt und ein Verein gewählt ist).
    if (!std::count(pages.begin(), pages.end(), "football"))
        for (auto [sec, key] : {std::pair{"display", "visible_pages"}, std::pair{"companion", "pages"}}) {
            auto& list = cfg[sec][key];
            if (list.is_array() && !list.empty() && std::find(list.begin(), list.end(), ojson("football")) == list.end())
                list.push_back("football");
        }
    for (auto& p : PAGES)
        if (!std::count(pages.begin(), pages.end(), p)) pages.push_back(p);
    cfg["display"]["pages"] = pages;
    return cfg;
}

bool standard_theme_pending(const ojson& cfg) {
    return cfg.contains("ui") && cfg["ui"].is_object() &&
        cfg["ui"].contains("standard_theme_choice") && cfg["ui"]["standard_theme_choice"] == "pending";
}
bool save_standard_theme_answer(const std::filesystem::path& path, ojson& cfg, std::optional<bool> answer) {
    if(!answer || !standard_theme_pending(cfg)) return false;
    auto next=cfg;
    next["ui"]["standard_theme_choice"]=*answer?"accepted":"declined";
    if(*answer) {next["display"]["theme"]=theme::DEFAULT_ID;next["ui"]["settings_theme"]="dunkel";}
    save(path,next);cfg=std::move(next);return true;
}

bool token_is_plaintext(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return false;
    ojson data = read_toml(path);
    for (auto& [sec, key] : SECRETS) {
        if (!data.contains(sec) || !data[sec].is_object() || !data[sec].contains(key)) continue;
        std::string v = py_str(data[sec][key]);
        if (!v.empty() && !secure::is_protected(v)) return true;
    }
    return false;
}

// ---------- Eingaben prüfen ----------
static double to_number(const ojson& v) {
    if (v.is_number()) return v.get<double>();
    if (v.is_boolean()) return v.get<bool>() ? 1 : 0;
    if (v.is_string()) {
        std::string s = trim(v.get<std::string>());
        if (!s.empty()) {
            char* end = nullptr;
            double d = strtod(s.c_str(), &end);
            if (end && *end == '\0' && std::isfinite(d)) return d;
        }
    }
    throw std::invalid_argument("Zahl erwartet");
}

static ojson coerce(const std::string& sec, const std::string& key, const ojson& value, const ojson& def, const ojson& current) {
    Key k{sec, key};
    if ((sec == "display" || sec == "companion") && key == "keepout") {
        if (!value.is_object()) throw std::invalid_argument("Sperrzone / keepout: Objekt erwartet / object required");
        ojson out = current.is_object() ? current : def;
        for (auto& [edge, v] : value.items()) {
            if (!def.contains(edge) || !v.is_number_integer() || v < 0 || v > 1000)
                throw std::invalid_argument("Sperrzone / keepout: ganze Pixel 0–1000 erwartet / integer pixels 0–1000 required");
            out[edge] = v;
        }
        return out;
    }
    if (def.is_boolean()) {
        if (value.is_boolean()) return value;
        throw std::invalid_argument("Ja/Nein erwartet");
    }
    if (def.is_number_integer()) {
        if (k == Key{"display", "animation_fps"} || k == Key{"system", "hardware_hud_fps"}) {
            const double rate = to_number(value);
            if (!std::isfinite(rate)) throw std::invalid_argument("Endliche Zahl erwartet / finite number required");
            // Clamp before conversion so a huge numeric input cannot overflow the integer conversion.
            return static_cast<long long>(std::clamp(std::trunc(rate), 5., 60.));
        }
        long long v = (long long)std::trunc(to_number(value));
        if (auto it = LIMITS.find(k); it != LIMITS.end()) v = std::clamp(v, it->second.first, it->second.second);
        return v;
    }
    if (def.is_number_float()) return to_number(value);
    if (def.is_array()) {
        if (!value.is_array()) throw std::invalid_argument("Liste erwartet");
        if (ID_LISTS.count(k)) {
            std::set<unsigned long long> ids;
            for (auto& x : value) {
                std::string s = trim(py_str(x));
                if (s.empty()) continue;
                if (s.find_first_not_of("0123456789") != std::string::npos || s.size() > 20)
                    throw std::invalid_argument("Zahl erwartet");
                try {
                    ids.insert(std::stoull(s));
                } catch (...) {
                    throw std::invalid_argument("Zahl erwartet");
                }
            }
            return ojson(std::vector<unsigned long long>(ids.begin(), ids.end()));
        }
        if (k == Key{"display", "outputs"}) return normalize_outputs(value);
        if (k == Key{"game_mode", "target_displays"}) return normalize_target_displays(value);
        if (k == Key{"companion", "pages"} || k == Key{"display", "visible_pages"}) {
            std::vector<std::string> out;
            for (auto& p : value)
                if (p.is_string() && is_page_key(p.get<std::string>()) &&
                    !std::count(out.begin(), out.end(), p.get<std::string>())) out.push_back(p.get<std::string>());
            return out;
        }
        if (k == Key{"display", "pages"}) {
            std::vector<std::string> out;
            for (auto& p : value)
                if (p.is_string() && is_page_key(p.get<std::string>()) &&
                    !std::count(out.begin(), out.end(), p.get<std::string>()))
                    out.push_back(p.get<std::string>());
            for (auto& p : PAGES)
                if (!std::count(out.begin(), out.end(), p)) out.push_back(p);
            return out;
        }
        if (k == Key{"streaming", "providers"}) {
            std::vector<std::string> lines;
            for (auto& x : value) lines.push_back(trim(py_str(x)));
            std::vector<std::string> out;
            for (auto& p : tmdb::parse_selection(lines)) {   // nur gültige IDs, ohne Doppelte, höchstens 30
                std::u32string u = to_u32(trim(p.name));
                if (u.size() > 40) u.resize(40);
                std::string name = from_u32(u);
                std::replace(name.begin(), name.end(), '|', ' ');
                out.push_back(std::to_string(p.id) + (name.empty() ? "" : "|" + name));
            }
            return out;
        }
        if (k == Key{"football", "favourites"}) {
            auto parsed=football::parse_favourites(value); if(!parsed.valid) throw std::invalid_argument("Ungültige Fußball-Favoriten / invalid football favourites");
            return football::favourite_lines(parsed.values);
        }
        std::vector<std::string> out;
        const size_t cap = k == Key{"homeassistant", "entities"} ? 4 : k == Key{"friends", "aliases"} ? 200 : 50;
        for (auto& x : value) {
            std::u32string u = to_u32(trim(py_str(x)));
            if (u.size() > 200) u.resize(200);
            std::string s = from_u32(u);
            if (!s.empty() && !std::count(out.begin(), out.end(), s)) out.push_back(s);
        }
        if (out.size() > cap) out.resize(cap);
        return out;
    }
    if(sec=="game_mode") {
        if(!value.is_string())throw std::invalid_argument("Text erwartet / text required");
        auto v=trim(value.get<std::string>());
        if(key=="additional_games" || key=="exclusions") {
            if(v.size()>32768)throw std::invalid_argument("Maximal 32 KiB / at most 32 KiB");
            auto lines=split(v,"\n");if(lines.size()>128)throw std::invalid_argument("Maximal 128 Einträge / at most 128 entries");
            for(auto& line:lines){auto path=trim(line);if(path.empty())continue;
                if(path.size()>2048 || path.find_first_of("\r\t")!=std::string::npos || (key=="additional_games" && (!std::filesystem::path(widen(path)).is_absolute() || casefold(narrow(std::filesystem::path(widen(path)).extension().wstring()))!=".exe")))throw std::invalid_argument("Absolute EXE-Pfade zeilenweise erwartet / absolute EXE paths required, one per line");}
            return v;
        }
        if(v.size()>300)throw std::invalid_argument("Text zu lang / text too long");
        if(key=="view" && !v.empty() && (!v.starts_with("custom:") || !custom::valid_id(v.substr(7))))throw std::invalid_argument("Eigene Ansicht erwartet / custom view required");
        if(key=="target_display" && v!="primary" && !device::valid_layout_id(v))throw std::invalid_argument("Display-ID ungültig / invalid display ID");
        if(key=="ping_target") {
            static const std::regex ip(R"((?:[0-9]{1,3}\.){3}[0-9]{1,3})");bool valid=std::regex_match(v,ip);
            if(valid)for(const auto& part:split(v,"."))if(std::stoi(part)>255)valid=false;
            if(!valid)throw std::invalid_argument("IPv4-Ziel erwartet / IPv4 target required");
        }
        return v;
    }
    std::u32string u = to_u32(trim(py_str(value)));
    if (u.size() > 300) u.resize(300);
    std::string v = from_u32(u);
    if (k == Key{"streaming", "region"}) {   // leer = Automatik, sonst zwei Buchstaben (ISO 3166-1)
        if (v.empty()) return v;
        v = tmdb::normalize_region(v);
        if (v.empty()) throw std::invalid_argument("Region als zwei Buchstaben erwartet (z. B. DE)");
        return v;
    }
    if (k == Key{"streaming", "api_key"} && !v.empty() && tmdb::key_kind(v) == tmdb::KeyKind::None)
        throw std::invalid_argument("Ungültiger TMDB-Key");
    if (k == Key{"display", "theme"} && !(v == "eigen" || theme::valid_theme_key(v)))
        throw std::invalid_argument("erlaubt: material-orange, cupertino, fluent, hell, dunkel, windows, custom:<id>");
    if (auto it = CHOICES.find(k); it != CHOICES.end() && !std::count(it->second.begin(), it->second.end(), v))
        throw std::invalid_argument("erlaubt: " + join(it->second, ", "));
    if (((sec == "display" && is_color_key(key)) || (sec == "system" && key.rfind("hud_color_", 0) == 0)) && !v.empty()) {
        static const std::regex rx("#[0-9a-fA-F]{6}");
        if (!std::regex_match(v, rx)) throw std::invalid_argument("Farbe als #RRGGBB erwartet");
        for (auto& c : v) c = (char)toupper((unsigned char)c);
    }
    return v;
}

static void import_animation_fps(ojson& cfg, const ojson& provided) {
    if (!provided.is_object()) return;
    const ojson* rate = nullptr;
    if (provided.contains("display") && provided["display"].is_object() && provided["display"].contains("animation_fps"))
        rate = &provided["display"]["animation_fps"];
    else if (provided.contains("system") && provided["system"].is_object() && provided["system"].contains("hardware_hud_fps"))
        rate = &provided["system"]["hardware_hud_fps"];
    if (!rate) return;
    const auto normalized = coerce("display", "animation_fps", *rate, defaults()["display"]["animation_fps"],
                                   defaults()["display"]["animation_fps"]);
    cfg["display"]["animation_fps"] = normalized;
    // Keep saved/public legacy aliases consistent, so older local test builds retain the chosen rate.
    cfg["system"]["hardware_hud_fps"] = normalized;
}

// Altclients (Einstellungsseite ohne outputs-Liste) senden display.output/port/monitor/… und game_mode.target_display.
// Ohne Übertragung würde save() sie durch outputs[0] / target_displays[0] überschreiben: Änderung in die Listen übernehmen.
static void apply_legacy_patch(ojson& out, const ojson& incoming) {
    auto patch = [&](const char* sec) -> const ojson* {
        return incoming.contains(sec) && incoming[sec].is_object() ? &incoming[sec] : nullptr;
    };
    if (const ojson* g = patch("game_mode"); g && g->contains("target_display") && !g->contains("target_displays"))
        out["game_mode"]["target_displays"] = ojson::array({out["game_mode"]["target_display"]});
    const ojson* inc = patch("display");
    if (!inc || inc->contains("outputs")) return;
    static const char* const LEGACY[] = {"output", "port", "monitor", "orientation", "brightness", "touch", "reset_on_start", "keepout"};
    if (std::none_of(std::begin(LEGACY), std::end(LEGACY), [&](const char* k) { return inc->contains(k); })) return;
    try {
        ojson list = ojson::array();
        for (auto& e : outputs(out)) list.push_back(e);
        const auto& cur = out["display"]["outputs"];
        if (cur.is_array() && !cur.empty()) {
            const ojson fresh = legacy_outputs(out)[0];
            ojson& first = list[0];
            if (inc->contains("output") && fresh["type"] != first["type"]) {
                // Typwechsel: ID passend zum neuen Typ ("net" nur für network, "oN" sonst); eigene IDs bleiben.
                // Leere ID = normalize_outputs vergibt die nächste freie.
                std::string id = first.value("id", std::string());
                const bool is_net = fresh["type"] == "network";
                if (is_net ? id.rfind("net", 0) != 0 : id == "net") id.clear();
                first = fresh;
                first["id"] = id;
            } else {
                for (size_t i = 1; i < std::size(LEGACY); ++i)  // LEGACY[0] = output (Typ) ist oben behandelt
                    if (inc->contains(LEGACY[i]) && first.contains(LEGACY[i]) && fresh.contains(LEGACY[i])) first[LEGACY[i]] = fresh[LEGACY[i]];
            }
        }
        // Sperrzone: der Eintrag gilt (app.cpp), also display.keepout auch dann übernehmen, wenn sie auf 0 zurückgesetzt wird
        if (cur.is_array() && !cur.empty() && inc->contains("keepout") && list[0]["type"] != "network" && out["display"].contains("keepout"))
            list[0]["keepout"] = out["display"]["keepout"];
        out["display"]["outputs"] = normalize_outputs(list);
    } catch (const std::exception& e) {
        throw std::invalid_argument(std::string("display.outputs: ") + e.what());
    }
}

ojson merge(const ojson& cfg, const ojson& incoming) {
    ojson out = cfg;
    if (!incoming.is_object()) return out;
    import_animation_fps(out, cfg);
    const ojson& d = defaults();
    for (auto& [sec, vals] : incoming.items()) {
        if (!d.contains(sec) || !vals.is_object() || sec == "meta") continue;  // meta setzt nur die App selbst
        for (auto& [key, value] : vals.items()) {
            if (!d[sec].contains(key)) continue;
            if (is_secret(sec, key) && trim(py_str(value)).empty()) continue;
            try {
                out[sec][key] = coerce(sec, key, value, d[sec][key], out.value(sec, ojson::object()).value(key, d[sec][key]));
            } catch (const std::exception& e) {
                throw std::invalid_argument(sec + "." + key + ": " + e.what());
            }
        }
    }
    // Precedence depends on the explicit patch keys, never on JSON section iteration order.
    import_animation_fps(out, incoming);
    apply_legacy_patch(out, incoming);
    mirror_outputs_to_legacy(out);
    // Companion-Server und Einstellungsseite brauchen verschiedene Ports; 8765 bleibt der Einstellungsseite vorbehalten
    long long cport = out["companion"].value("port", 8777LL), uport = out["ui"].value("port", 8765LL);
    bool companion_used = out["companion"].value("enabled", false) || has_network_output(out);
    if (companion_used && (cport == 8765 || cport == uport))
        throw std::invalid_argument("companion.port: muss sich vom Port der Einstellungsseite unterscheiden (nie 8765)");
    return out;
}

ojson public_view(const ojson& cfg) {
    ojson out = ojson::object();
    for (auto& [sec, vals] : cfg.items())
        if (defaults().contains(sec)) out[sec] = vals;
    for (auto& [sec, key] : SECRETS) {
        out[sec][key + "_set"] = !trim(py_str(cfg[sec].value(key, ojson("")))).empty();
        out[sec][key] = "";
    }
    for (auto& [sec, key] : ID_LISTS) {
        ojson arr = ojson::array();  // IDs als Text: JavaScript-Zahlen sind für 18 Stellen zu ungenau
        for (auto& x : out[sec][key]) arr.push_back(x.is_string() ? x.get<std::string>() : x.dump());
        out[sec][key] = arr;
    }
    return out;
}

// ---------- Schreiben ----------
static std::string toml_value(const ojson& v) {
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer() || v.is_number_unsigned()) return v.dump();
    if (v.is_number_float()) {
        std::string s = v.dump();
        if (s.find_first_of(".eE") == std::string::npos) s += ".0";
        return s;
    }
    if (v.is_array()) {
        std::string s = "[";
        for (size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + toml_value(v[i]);
        return s + "]";
    }
    if (v.is_object()) {
        // Verschachtelte Werte als TOML-Inline-Tabelle erhalten (z. B. Sperrzone).
        std::string out = "{ ";
        bool first = true;
        for (const auto& [key, value] : v.items()) {
            if (!first) out += ", ";
            first = false;
            out += toml_value(ojson(key)) + " = " + toml_value(value);
        }
        return out + " }";
    }
    std::string s = py_str(v), out = "\"";
    for (unsigned char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n' || c == '\r') out += ' ';
        else if (c < 0x20 && c != '\t') out += strprintf("\\u%04X", c);
        else if (c == 0x7F) out += "\\u007F";
        else out += (char)c;
    }
    return out + "\"";
}

static const std::map<std::string, std::string> HEADERS = {
    {"meta", "Schema der Datei (config_version 2: display.outputs als Liste) – nicht ändern"},
    {"discord", "Discord-Freunde (Bot-Token, Server, Personen)"},
    {"display", "Display und Seitenwechsel (pages = Reihenfolge der Seiten; outputs = Ausgänge: serial/monitor/network, output/port/monitor spiegeln den ersten)"},
    {"system", "Systemansicht"},
    {"ai", "KI-Status / AI Status (nur lokal / local only)"},
    {"game_mode", "Game-Mode (lokal / local)"},
    {"homeassistant", "Home Assistant (Adresse, Zugriffstoken, bis zu 4 Entitäten; Schalter nur mit Touch)"},
    {"spotify", "Spotify (Client-ID deiner Spotify-Developer-App; Anmeldung in den Einstellungen, Tokens in spotify.token; Steuern nur mit Touch und Spotify Premium)"},
    {"friends", "Gemeinsame Freundesliste (Discord, Steam, Xbox, PlayStation); links = manuell verknüpfte Personen; aliases = eigene Anzeigenamen (Anzeigename|plattform:id)"},
    {"bf6", "Battlefield-6-Rangliste (EA-IDs, Konsole mit Suffix @psn / @xbox)"},
    {"rss", "Blog-Updates (RSS)"},
    {"streaming", "Streaming-Neustarts (TMDB-Key, Region, Anbieter als ID|Name; Quelle TMDB/JustWatch)"},
    {"football", "Fußball (OpenLigaDB; Favoriten als Liga|Team-ID|Name)"},
    {"companion", "Companion-App (Android) im Heimnetz: WebSocket über TLS, Kopplung per QR-Code; Kopplungen in companion.json"},
    {"ui", "Einstellungsoberfläche (läuft nur lokal auf diesem PC)"},
};

static void write_file(const std::filesystem::path& p, const std::string& data) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(data.data(), (std::streamsize)data.size());
    if (!f) throw std::runtime_error("Konfiguration konnte nicht geschrieben werden");
}

void save(const std::filesystem::path& path, const ojson& cfg) {
    ojson normalized = cfg;
    import_animation_fps(normalized, cfg);
    mirror_outputs_to_legacy(normalized);
    std::vector<std::string> lines = {"# ScreenBuddy – wird von der Einstellungsoberfläche geschrieben.",
                                      "# Von Hand ändern ist möglich; die App danach neu starten.", ""};
    for (auto& [sec, keys] : defaults().items()) {
        lines.push_back("# " + HEADERS.at(sec));
        lines.push_back("[" + sec + "]");
        for (auto& [key, def] : keys.items()) {
            ojson val = (normalized.contains(sec) && normalized[sec].contains(key)) ? normalized[sec][key] : def;
            if (is_secret(sec, key)) val = secure::protect(py_str(val));
            lines.push_back(key + " = " + toml_value(val));
        }
        lines.push_back("");
    }
    std::string text = join(lines, "\n");
    auto tmp = path;
    tmp.replace_extension(".toml.tmp");
    write_file(tmp, text);
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        bool plain = false;
        try {
            plain = token_is_plaintext(path);
        } catch (...) {
        }
        // Eine Sicherung mit Klartext-Token wäre ein Leck: dann die neue (verschlüsselte) Fassung sichern
        auto bak = path;
        bak.replace_extension(".toml.bak");
        if (plain) {
            write_file(bak, text);
        } else {
            std::filesystem::copy_file(path, bak, std::filesystem::copy_options::overwrite_existing, ec);
        }
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Konfiguration konnte nicht gespeichert werden");
}

}  // namespace fl::config
