// © 2026 FuchsLabs
#include "bf6.h"

#include <windows.h>

#include <algorithm>
#include <fstream>

#include "http.h"
#include "util.h"

namespace fl::bf6 {

using json = nlohmann::json;

static const char* API = "https://api.gametools.network/bf6";
// Plattform-Kürzel in der Konfiguration → Werte der Stats-API, in Reihenfolge der Versuche.
// Seit Nov. 2026 antwortet die API für PC-Konten nur noch mit "pc" ("ea" liefert 404); "ea" bleibt als Rückfall.
static const std::map<std::string, std::vector<std::string>> STATS_PLATFORM = {
    {"pc", {"pc", "ea"}},   {"ea", {"pc", "ea"}},   {"steam", {"pc", "ea"}},  {"epic", {"pc", "ea"}},
    {"psn", {"psn", "ps5", "ps4"}}, {"ps", {"psn", "ps5", "ps4"}},
    {"xbox", {"xboxseries", "xboxone", "xbox"}},    {"xbl", {"xboxseries", "xboxone", "xbox"}}};

std::vector<std::string> platform_candidates(const std::string& plat) {
    auto it = STATS_PLATFORM.find(lower_ascii(plat));
    return it != STATS_PLATFORM.end() ? it->second : STATS_PLATFORM.at("pc");
}

std::vector<std::string> name_candidates(const std::string& name) {
    std::vector<std::string> v{name};
    if (std::string l = lower_ascii(name); l != name) v.push_back(l);
    return v;
}

bool is_server_error(int status) { return status >= 500 && status <= 599; }

std::string failure_text(bool source_down) { return source_down ? "Quelle gestört" : "nicht gefunden"; }

std::pair<std::string, std::string> pick_global_ids(const json& r, const std::string& name) {
    if (!r.is_object() || !r.contains("personaName") || !r["personaName"].is_string() || !r.contains("personaId")) return {};
    if (lower_ascii(r["personaName"].get<std::string>()) != lower_ascii(name)) return {};
    return {json_id(r["personaId"]), r.contains("userId") ? json_id(r["userId"]) : std::string()};
}

std::string cache_key(const std::string& entry) {
    Entry e = parse_entry_full(entry);
    return lower_ascii(e.name) + "@" + platform_candidates(e.platform).front();
}

json player_to_json(const Bf6Player& p) {
    json j{{"name", p.name}, {"rank_name", p.rank_name}, {"id", p.id}, {"user_id", p.user_id},
           {"icon_url", p.icon_url}, {"as_of", (long long)p.as_of}};
    if (p.rank) j["rank"] = *p.rank;
    if (p.kd) j["kd"] = *p.kd;
    if (p.win_pct) j["win_pct"] = *p.win_pct;
    if (p.kpm) j["kpm"] = *p.kpm;
    if (p.hours) j["hours"] = *p.hours;
    return j;
}

Bf6Player player_from_json(const json& j) {
    Bf6Player p;
    if (!j.is_object()) return p;
    auto str = [&](const char* k) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); };
    auto dbl = [&](const char* k) -> std::optional<double> {
        if (!j.contains(k) || !j[k].is_number()) return std::nullopt;
        return j[k].get<double>();
    };
    p.name = str("name");
    p.rank_name = str("rank_name");
    p.id = str("id");
    p.user_id = str("user_id");
    p.icon_url = str("icon_url");
    if (auto v = dbl("as_of")) p.as_of = (std::time_t)*v;
    if (auto v = dbl("rank")) p.rank = (int)*v;
    p.kd = dbl("kd");
    p.win_pct = dbl("win_pct");
    p.kpm = dbl("kpm");
    p.hours = dbl("hours");
    return p;
}

std::string stale_text(std::time_t as_of, std::time_t now) {
    std::tm a{}, n{};
    localtime_s(&a, &as_of);
    localtime_s(&n, &now);
    if (a.tm_year == n.tm_year && a.tm_yday == n.tm_yday) return strprintf("Stand %02d:%02d", a.tm_hour, a.tm_min);
    return strprintf("Stand %02d.%02d.", a.tm_mday, a.tm_mon + 1);
}

Entry parse_entry_full(const std::string& entry) {
    std::string e = trim(entry), id, user;
    // "#id" bzw. "#id#kontoid" am Ende: nur reine Ziffern ab 6 Stellen (Gamertag-Zahlen wie "#1234" bleiben im Namen)
    auto take = [&e] {
        auto h = e.rfind('#');
        if (h == std::string::npos || h == 0) return std::string();
        std::string tail = e.substr(h + 1);
        if (tail.size() < 6 || !std::all_of(tail.begin(), tail.end(), [](char c) { return c >= '0' && c <= '9'; }))
            return std::string();
        e = trim(e.substr(0, h));
        return tail;
    };
    id = take();
    if (!id.empty())
        if (std::string first = take(); !first.empty()) {
            user = id;
            id = first;
        }
    auto at = e.rfind('@');
    if (at == std::string::npos || at == 0) return {e, "pc", id, user};
    std::string name = e.substr(0, at), plat = lower_ascii(e.substr(at + 1));
    if (!STATS_PLATFORM.count(plat)) return {e, "pc", id, user};
    return {name, plat, id, user};
}

std::pair<std::string, std::string> parse_entry(const std::string& entry) {
    Entry e = parse_entry_full(entry);
    return {e.name, e.platform};
}

std::string json_id(const json& v) {
    std::string s;
    if (v.is_number_integer()) s = std::to_string(v.get<long long>());
    else if (v.is_string()) s = trim(v.get<std::string>());
    return s == "0" || s == "false" ? std::string() : s;
}

// Erstes vorhandenes Feld aus einer Schlüsselliste (die API benennt ID und Name je nach Endpunkt unterschiedlich)
static const json* first_field(const json& o, std::initializer_list<const char*> keys) {
    if (!o.is_object()) return nullptr;
    for (const char* k : keys)
        if (auto it = o.find(k); it != o.end() && !it->is_null()) return &*it;
    return nullptr;
}

std::string pick_search_id(const json& response, const std::string& name) {
    const json* list = &response;
    if (response.is_object() && response.contains("results")) list = &response["results"];
    if (!list->is_array()) return {};
    std::string lname = lower_ascii(name), ci;
    for (auto& item : *list) {
        const json* n = first_field(item, {"name", "userName", "displayName", "platformUserHandle"});
        const json* i = first_field(item, {"id", "playerId", "personaId", "nucleusId"});
        if (!n || !n->is_string() || !i) continue;
        std::string id = json_id(*i), got = n->get<std::string>();
        if (id.empty()) continue;
        if (got == name) return id;  // exakter Treffer gewinnt
        if (ci.empty() && lower_ascii(got) == lname) ci = id;
    }
    return ci;
}
static std::optional<double> num(const json& j, const char* k) {
    if (!j.is_object() || !j.contains(k) || !j[k].is_number()) return std::nullopt;
    return j[k].get<double>();
}

static const json* profile(const json& data) {
    // Spielerprofil aus /profile – die API liefert zwei Formate (mit und ohne "other")
    const json* d = &data;
    if (!d->is_object()) return nullptr;
    if (d->contains("other")) {
        if (!(*d)["other"].is_array() || (*d)["other"].empty()) return nullptr;
        d = &(*d)["other"][0];
    }
    if (!d->is_object() || !d->contains("playerProfiles") || !(*d)["playerProfiles"].is_array() ||
        (*d)["playerProfiles"].empty())
        return nullptr;
    const json& pp = (*d)["playerProfiles"][0];
    if (!pp.is_object()) return nullptr;
    const json& card = pp.contains("playerCard") && pp["playerCard"].is_object() && !pp["playerCard"].empty() ? pp["playerCard"] : pp;
    return card.contains("rank") && !card["rank"].is_null() ? &pp : nullptr;
}

Bf6Stats::Bf6Stats(const ojson& cfg, std::filesystem::path cache) : cache_file_(std::move(cache)) {
    if (cfg.contains("players") && cfg["players"].is_array())
        for (auto& e : cfg["players"]) {
            std::string s = e.is_string() ? e.get<std::string>() : e.dump();
            if (!trim(s).empty()) entries_.push_back(s);
        }
    int mins = cfg.contains("refresh_minutes") && cfg["refresh_minutes"].is_number() ? cfg["refresh_minutes"].get<int>() : 15;
    refresh_ = std::max(5, mins) * 60;
    for (auto& e : entries_) {
        Bf6Player p;
        p.query = e;
        p.name = parse_entry(e).first;
        players_.push_back(p);
    }
    if (cache_file_.empty()) return;
    try {
        std::ifstream f(cache_file_, std::ios::binary);
        if (!f) return;
        const json all = json::parse(f);
        if (!all.is_object()) return;
        for (auto& [key, value] : all.items()) cache_[key] = player_from_json(value);
    } catch (const std::exception& ex) {
        LOGD("bf6", "BF6-Speicher nicht lesbar: %s", ex.what());
        return;
    }
    // Gespeicherte Werte sofort zeigen, bis der erste Abruf fertig ist
    for (auto& p : players_) {
        auto it = cache_.find(cache_key(p.query));
        if (it == cache_.end() || !it->second.as_of) continue;
        const std::string query = p.query, name = p.name;
        p = it->second;
        p.query = query;
        p.name = name;
        p.stale = true;
        if (!updated_ || *updated_ < p.as_of) updated_ = p.as_of;
    }
}

void Bf6Stats::save_cache() {
    if (cache_file_.empty()) return;
    try {
        json all = json::object();
        {
            std::lock_guard lk(mu_);
            for (auto& e : entries_)  // nur Spieler, die noch in der Liste stehen
                if (auto it = cache_.find(cache_key(e)); it != cache_.end()) all[it->first] = player_to_json(it->second);
        }
        std::filesystem::create_directories(cache_file_.parent_path());
        std::filesystem::path tmp = cache_file_;
        tmp += L".tmp";
        {
            std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
            f << all.dump(1, ' ', false, json::error_handler_t::replace);
            f.close();
            if (!f) return;  // z. B. Datenträger voll: alte Datei behalten
        }
        std::filesystem::rename(tmp, cache_file_);
    } catch (const std::exception& ex) {
        LOGD("bf6", "BF6-Speicher nicht geschrieben: %s", ex.what());
    }
}

Bf6Stats::~Bf6Stats() { stop(); }

void Bf6Stats::stop() {
    stop_ = true;
    if (th_.joinable()) th_.join();
}

bool Bf6Stats::sleep_for(double seconds) {
    double end = mono() + seconds;
    while (mono() < end) {
        if (stop_) return false;
        Sleep(100);
    }
    return !stop_;
}

std::vector<Bf6Player> Bf6Stats::players() {
    std::lock_guard lk(mu_);
    return players_;
}

std::optional<std::time_t> Bf6Stats::updated() {
    std::lock_guard lk(mu_);
    return updated_;
}

void Bf6Stats::start(std::function<void()> on_update) {
    th_ = std::thread([this, on_update] {
        while (!stop_) {
            double t = mono();
            std::vector<Bf6Player> fresh;
            for (auto& e : entries_) {
                if (stop_) return;
                fresh.push_back(fetch(e));
                if (!sleep_for(1)) return;  // API schonen
            }
            int ok = 0, old = 0;
            for (auto& p : fresh) {
                old += p.stale;
                ok += p.error.empty() && !p.stale;
            }
            {
                std::lock_guard lk(mu_);
                players_ = fresh;
                updated_ = std::time(nullptr);
            }
            LOGI("bf6", "BF6: %d/%d Profile aktualisiert, %d aus Speicher (%.1f s)", ok, (int)fresh.size(), old, mono() - t);
            save_cache();
            on_update();
            if (!sleep_for(refresh_)) return;
        }
    });
}

std::optional<json> Bf6Stats::get(const std::string& path, const std::vector<std::pair<std::string, std::string>>& params,
                                  int* status) {
    std::string url = std::string(API) + "/" + path + "/?" + http::query(params);
    auto r = http::get(url, {{"User-Agent", UA}}, 45000);
    if (status) *status = r.status;
    if (r.status != 200) {
        LOGD("bf6", "BF6 %s → HTTP %d %s", path.c_str(), r.status, r.error.c_str());
        return std::nullopt;
    }
    try {
        return json::parse(r.body);
    } catch (const std::exception& e) {
        LOGD("bf6", "BF6 %s → %s", path.c_str(), e.what());
        return std::nullopt;
    }
}

ImagePtr Bf6Stats::icon(const std::string& url) {
    if (url.empty()) return nullptr;
    {
        std::lock_guard lk(mu_);
        if (auto it = icons_.find(url); it != icons_.end()) return it->second;
    }
    auto r = http::get(url, {{"User-Agent", UA}}, 45000);
    if (r.status != 200) {
        LOGD("bf6", "Rang-Icon %s nicht geladen: HTTP %d", url.c_str(), r.status);
        return nullptr;
    }
    auto img = decode_image(r.body);
    if (!img) return nullptr;
    auto p = std::make_shared<const Image>(std::move(*img));
    std::lock_guard lk(mu_);
    icons_[url] = p;
    return p;
}

Bf6Player Bf6Stats::fetch(const std::string& entry) {
    Entry en = parse_entry_full(entry);
    const std::string& name = en.name;
    Bf6Player p;
    p.query = entry;
    p.name = name;
    // ID aus dem Eintrag, sonst aus dem Speicher (frühere Namenssuche); mit ID wird per playerid abgefragt, der Name dient nur der Anzeige
    std::string id = en.id;
    Bf6Player last;  // letzte gültige Werte (as_of == 0: keine)
    {
        std::lock_guard lk(mu_);
        if (auto it = ids_.find(entry); it != ids_.end()) id = it->second;  // gefunden/korrigiert hat Vorrang
        if (auto it = cache_.find(cache_key(entry)); it != cache_.end()) last = it->second;
    }
    if (!id.empty() && !last.id.empty() && last.id != id) last = {};  // anderes Konto unter gleichem Namen
    // EA-Konto-ID: damit liefert gametools auch Konten, die allein per Spieler-ID "nicht gefunden" sind
    std::string uid = !en.user_id.empty() && id == en.id ? en.user_id : last.id == id ? last.user_id : std::string();
    std::optional<json> stats;
    std::string used_name = name, used_plat = platform_candidates(en.platform).front();  // für /profile
    bool broken = false;   // HTTP 5xx, 429 oder keine Verbindung
    bool missing = false;  // HTTP 404: die Quelle kennt das Konto gerade nicht
    int last_status = 0;
    // true = weitere Plattform-Werte lohnen nicht (404 auf "pc" ist eindeutig, "ea" antwortet dann nur mit 500)
    auto note = [&](int status, const std::string& pl) {
        last_status = status;
        if (status == 404) missing = true;
        if (status == 0 || status == 429 || is_server_error(status)) broken = true;
        return status == 404 && pl == "pc";
    };
    bool by_name = false;  // Treffer kam aus der Namenssuche (nur dann wird die ID zurückgeschrieben)
    auto usable = [](const std::optional<json>& r) {
        return r && r->is_object() && !r->empty() &&
               !(r->contains("hasResults") && (*r)["hasResults"].is_boolean() && !(*r)["hasResults"].get<bool>());
    };
    auto stats_by_id = [&](const std::string& sid, const std::vector<std::string>& pls) {
        for (auto& pl : pls) {
            if (stop_) return false;
            int st = 0;
            std::vector<std::pair<std::string, std::string>> q{{"playerid", sid}, {"platform", pl}, {"format_values", "false"}, {"categories", "multiplayer"}};
            if (!uid.empty()) q.push_back({"nucleus_id", uid});
            auto r = get("stats", q, &st);
            if (usable(r)) {
                stats = std::move(r);
                used_plat = pl;
                return true;
            }
            if (note(st, pl)) break;
        }
        return false;
    };
    for (int i = 0; i < 2 && !stats; ++i) {  // die API antwortet gelegentlich sporadisch mit 404/500
        // zweite Runde (Wiederholung bei Aussetzern) nur mit dem ersten Paar, damit die API nicht überlastet wird
        auto pls = platform_candidates(en.platform);
        auto nms = name_candidates(name);
        if (i > 0) { pls.resize(1); nms.resize(1); }
        if (!id.empty()) nms.resize(1);  // mit bekannter ID reicht ein Versuch über den Namen
        if (!id.empty() && stats_by_id(id, pls)) break;
        if (stop_) return p;
        for (auto& pl : pls) {
            bool done = false;
            for (auto& nm : nms) {
                if (stop_) return p;
                int st = 0;
                auto r = get("stats", {{"name", nm}, {"platform", pl}, {"format_values", "false"}, {"categories", "multiplayer"}}, &st);
                if (usable(r)) {
                    stats = std::move(r);
                    used_name = nm;
                    used_plat = pl;
                    by_name = true;
                    break;
                }
                done = note(st, pl) || done;
            }
            if (stats || done) break;
        }
        // Wiederholen nur bei Störung; ein 404 ändert sich nicht innerhalb von Sekunden
        if (!stats && (missing || (i == 0 && !sleep_for(2)))) break;
    }
    // Die ID kann falsch oder veraltet sein: über den Namen bei allen Battlefield-Titeln nachschlagen
    if (!stats && !stop_) {
        const std::string first = platform_candidates(en.platform).front();
        const std::string global = first == "psn" ? "ps4" : first == "xboxseries" ? "xboxone" : "pc";
        int st = 0;
        auto r = get("../bfglobal/player", {{"name", name}, {"platform", global}}, &st);
        if (st != 200) note(st, "");
        if (r) {
            auto [pid, found] = pick_global_ids(*r, name);
            // gleiche IDs wie bisher: der Einzelabruf wurde schon versucht
            if (!pid.empty() && (pid != id || found != uid)) {
                const std::string before = uid;
                uid = found;
                if (stats_by_id(pid, platform_candidates(en.platform))) {
                    by_name = true;
                    id = pid;
                } else {
                    uid = before;
                }
            }
        }
    }
    // Letzter Ausweg: Spielersuche; nimmt nur Treffer mit gleichem Namen (ohne Groß/Klein) und fragt dann per ID ab
    if (!stats && id.empty() && !stop_) {
        for (auto& nm : name_candidates(name)) {
            int st = 0;
            auto r = get("player", {{"name", nm}, {"limit", "10"}}, &st);
            if (st != 200) note(st, "");
            std::string sid = r ? pick_search_id(*r, name) : std::string();
            if (!sid.empty() && sid != id && stats_by_id(sid, platform_candidates(en.platform))) {
                by_name = true;
                break;
            }
        }
    }
    if (stats) {
        if (auto it = stats->find("userId"); it != stats->end()) p.user_id = json_id(*it);
        if (p.user_id.empty()) p.user_id = uid;
        p.kd = num(*stats, "killDeath");
        p.win_pct = num(*stats, "winPercent");
        p.kpm = num(*stats, "killsPerMinute");
        if (auto secs = num(*stats, "secondsPlayed"); secs && *secs) p.hours = *secs / 3600;
        if (auto it = stats->find("id"); it != stats->end()) p.id = json_id(*it);
        if (p.id.empty()) p.id = id;
        // Auto-Heilung: gefundene ID merken und einmalig an den Aufrufer melden (Config), sofern der Name zur Antwort passt
        const json* got = first_field(*stats, {"userName", "name"});
        bool same = !got || !got->is_string() || got->get<std::string>().empty() || lower_ascii(got->get<std::string>()) == lower_ascii(name);
        if (by_name && !p.id.empty() && (p.id != en.id || (!uid.empty() && uid != en.user_id)) && same) {
            bool first = false;
            {
                std::lock_guard lk(mu_);
                first = ids_.emplace(entry, p.id).second;
                if (!first) ids_[entry] = p.id;
            }
            std::string base = trim(entry);
            // falsche ID(s) ersetzen
            for (int n = !en.id.empty() + !en.user_id.empty(); n > 0; --n) base = trim(base.substr(0, base.rfind('#')));
            if (first && on_heal_) on_heal_(entry, base + "#" + p.id + (uid.empty() ? "" : "#" + uid));
        }
    }
    std::vector<std::vector<std::pair<std::string, std::string>>> tries;
    if (!p.id.empty()) tries.push_back({{"playerid", p.id}, {"platform", used_plat}});
    tries.push_back({{"name", used_name}, {"platform", used_plat}});
    std::optional<json> pp;
    if (!stats && tries.size() > 1) tries.resize(1);
    if (!stats && !id.empty()) tries = {{{"playerid", id}, {"platform", used_plat}}};
    if (!uid.empty() && !tries.empty() && tries.front().front().first == "playerid") tries.front().push_back({"nucleus_id", uid});
    for (auto& params : tries) {
        int st = 0;
        auto data = get("profile", params, &st);
        if (st != 200) note(st, used_plat);
        if (data)
            if (const json* found = profile(*data)) {
                pp = *found;
                break;
            }
    }
    if (pp) {
        const json& card = pp->contains("playerCard") && (*pp)["playerCard"].is_object() && !(*pp)["playerCard"].empty()
                               ? (*pp)["playerCard"]
                               : *pp;
        if (card["rank"].is_number()) p.rank = card["rank"].get<int>();
        auto str = [](const json& j, const char* k) {
            return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string();
        };
        p.rank_name = str(*pp, "rankName");
        if (p.rank_name.empty()) p.rank_name = str(card, "rankName");
        if (card.contains("rankImage") && card["rankImage"].is_object()) p.rank_icon = icon(p.icon_url = str(card["rankImage"], "small"));
    }
    if (!stats && !pp) {
        LOGI("bf6", "BF6: %s ohne neue Daten (HTTP %d, %s)", name.c_str(), last_status,
             last.as_of ? "zeige gespeicherte Werte" : "nichts gespeichert");
        if (!last.as_of) {
            p.error = failure_text(broken && !missing);
            return p;
        }
        last.query = entry;
        last.name = name;
        last.stale = true;
        last.rank_icon = icon(last.icon_url);
        return last;
    }
    // Nur eine der beiden Antworten kam: fehlende Werte aus dem Speicher ergänzen
    if (!pp) {
        p.rank = last.rank;
        p.rank_name = last.rank_name;
        p.icon_url = last.icon_url;
        p.rank_icon = icon(p.icon_url);
    }
    if (!stats) {
        p.kd = last.kd;
        p.win_pct = last.win_pct;
        p.kpm = last.kpm;
        p.hours = last.hours;
    }
    if (p.id.empty()) p.id = !id.empty() ? id : last.id;
    if (p.user_id.empty()) p.user_id = last.user_id;
    if (p.rank || p.kd) {
        // alte Werte beigemischt: altes Datum behalten und als alt kennzeichnen
        p.stale = (!pp && last.rank) || (!stats && last.kd);
        p.as_of = p.stale ? last.as_of : std::time(nullptr);
        std::lock_guard lk(mu_);
        cache_[cache_key(entry)] = p;
    }
    return p;
}

}  // namespace fl::bf6
