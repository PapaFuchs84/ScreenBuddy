// © 2026 FuchsLabs
#include "output_config.h"
#include "device_overlays.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

#include "util.h"

namespace fl::config {

namespace {

const std::vector<std::string> ORIENTATIONS = {"landscape", "reverse_landscape", "portrait", "reverse_portrait"};

[[noreturn]] void fail(size_t index, const std::string& msg) {
    throw std::invalid_argument("Ausgang " + std::to_string(index + 1) + " / output " + std::to_string(index + 1) + ": " + msg);
}

bool is_com(const std::string& s) {
    if (s.size() < 4 || s.size() > 7) return false;
    if (casefold(s.substr(0, 3)) != "com") return false;
    return std::all_of(s.begin() + 3, s.end(), [](unsigned char c) { return c >= '0' && c <= '9'; });
}

std::string text_field(const ojson& e, const char* key, size_t index, const std::string& def) {
    if (!e.contains(key)) return def;
    if (!e[key].is_string()) fail(index, std::string(key) + ": Text erwartet / text required");
    std::string v = trim(e[key].get<std::string>());
    if (v.size() > 300) fail(index, std::string(key) + ": Text zu lang / text too long");
    return v;
}

bool bool_field(const ojson& e, const char* key, size_t index, bool def) {
    if (!e.contains(key)) return def;
    if (!e[key].is_boolean()) fail(index, std::string(key) + ": Ja/Nein erwartet / boolean required");
    return e[key].get<bool>();
}

std::string orientation_field(const ojson& e, size_t index) {
    if (!e.contains("orientation")) return "landscape";
    if (!e["orientation"].is_string()) fail(index, "orientation: Text erwartet / text required");
    std::string v = trim(e["orientation"].get<std::string>());
    if (!std::count(ORIENTATIONS.begin(), ORIENTATIONS.end(), v))
        fail(index, "orientation erlaubt / allowed: " + join(ORIENTATIONS, ", "));
    return v;
}

long long brightness_field(const ojson& e, size_t index) {
    if (!e.contains("brightness")) return 50;
    const ojson& v = e["brightness"];
    double d = 0;
    if (v.is_number()) d = v.get<double>();
    else if (v.is_string()) {
        std::string s = trim(v.get<std::string>());
        char* end = nullptr;
        d = s.empty() ? 0 : strtod(s.c_str(), &end);
        if (s.empty() || !end || *end != '\0') fail(index, "brightness: Zahl erwartet / number required");
    } else fail(index, "brightness: Zahl erwartet / number required");
    if (!std::isfinite(d)) fail(index, "brightness: endliche Zahl erwartet / finite number required");
    return (long long)std::clamp(std::trunc(d), 0., 100.);
}

// Sperrzone wie display.keepout: nur top/right/bottom/left, ganze Pixel 0–1000
ojson keepout_field(const ojson& e, size_t index) {
    ojson out = {{"top", 0}, {"right", 0}, {"bottom", 0}, {"left", 0}};
    if (!e["keepout"].is_object()) fail(index, "keepout: Objekt erwartet / object required");
    for (auto& [edge, v] : e["keepout"].items()) {
        if (!out.contains(edge) || !v.is_number_integer() || v < 0 || v > 1000)
            fail(index, "keepout: ganze Pixel 0–1000 erwartet / integer pixels 0–1000 required");
        out[edge] = v;
    }
    return out;
}

std::string auto_id(const std::string& type, std::set<std::string>& used) {
    std::string id;
    if (type == "network" && !used.count("net")) id = "net";
    else
        for (int n = 1;; ++n) {
            id = (type == "network" ? "net" : "o") + std::to_string(n);
            if (!used.count(id)) break;
        }
    used.insert(id);
    return id;
}

}  // namespace

bool valid_output_id(const std::string& id) {
    if (id.empty() || id.size() > 32) return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

ojson normalize_outputs(const ojson& list) {
    if (!list.is_array()) throw std::invalid_argument("Liste erwartet / list required");
    if (list.size() > MAX_OUTPUTS)
        throw std::invalid_argument("Höchstens " + std::to_string(MAX_OUTPUTS) + " Ausgänge / at most " + std::to_string(MAX_OUTPUTS) + " outputs");
    std::set<std::string> ids, ports, monitors;
    int networks = 0, autos = 0;
    ojson out = ojson::array();
    std::vector<std::string> given;  // explizite ID je Eintrag, leer = fehlt
    for (size_t i = 0; i < list.size(); ++i) {
        const ojson& e = list[i];
        if (!e.is_object()) fail(i, "Objekt erwartet / object required");
        if (!e.contains("type") || !e["type"].is_string()) fail(i, "type fehlt / type missing (serial | monitor | network)");
        const std::string type = e["type"].get<std::string>();
        if (type != "serial" && type != "monitor" && type != "network") fail(i, "type erlaubt / allowed: serial, monitor, network");
        std::string id;
        if (e.contains("id")) {
            if (!e["id"].is_string()) fail(i, "id: Text erwartet / text required");
            id = e["id"].get<std::string>();
            if (!id.empty()) {
                if (!valid_output_id(id)) fail(i, "id muss [a-z0-9_-]{1,32} entsprechen / id must match [a-z0-9_-]{1,32}");
                if (!ids.insert(id).second) fail(i, "id doppelt / duplicate id: " + id);
            }
        }
        given.push_back(id);
        ojson o = {{"id", id}, {"type", type}};
        if (type == "serial") {
            std::string port = text_field(e, "port", i, "AUTO");
            if (port.empty() || casefold(port) == "auto") port = "AUTO";
            else if (is_com(port)) for (auto& c : port) c = (char)toupper((unsigned char)c);
            std::string key = port;
            for (auto& c : key) c = (char)toupper((unsigned char)c);
            if (port == "AUTO" && ++autos > 1) fail(i, "höchstens ein serieller Ausgang mit AUTO / at most one serial output with AUTO");
            if (port != "AUTO" && !ports.insert(key).second) fail(i, "Port doppelt / duplicate port: " + port);
            o["port"] = port;
            o["orientation"] = orientation_field(e, i);
            o["brightness"] = brightness_field(e, i);
            o["reset_on_start"] = bool_field(e, "reset_on_start", i, true);
        } else if (type == "monitor") {
            std::string mon = text_field(e, "monitor", i, "");
            if (!monitors.insert(casefold(mon)).second) fail(i, "Monitor doppelt / duplicate monitor: " + (mon.empty() ? "(Standard)" : mon));
            o["monitor"] = mon;
            o["touch"] = bool_field(e, "touch", i, true);
            o["orientation"] = orientation_field(e, i);
        } else if (++networks > 1) {
            fail(i, "höchstens ein network-Ausgang / at most one network output");
        }
        if (type != "network" && e.contains("keepout")) o["keepout"] = keepout_field(e, i);
        out.push_back(std::move(o));
    }
    for (size_t i = 0; i < out.size(); ++i)
        if (given[i].empty()) out[i]["id"] = auto_id(out[i]["type"].get<std::string>(), ids);
    return out;
}

ojson legacy_outputs(const ojson& cfg) {
    const ojson& dd = defaults()["display"];
    auto val = [&](const char* key) -> ojson {
        if (cfg.is_object() && cfg.contains("display") && cfg["display"].is_object() && cfg["display"].contains(key)) return cfg["display"][key];
        return dd[key];
    };
    ojson list = ojson::array();
    try {
        std::string type = val("output").is_string() ? val("output").get<std::string>() : "serial";
        ojson e = {{"type", type}};
        if (type == "network") e["id"] = "net";
        else {
            e["id"] = "o1";
            e["orientation"] = val("orientation");
            if (type == "serial") {
                e["port"] = val("port");
                e["brightness"] = val("brightness");
                e["reset_on_start"] = val("reset_on_start");
            } else {
                e["monitor"] = val("monitor");
                e["touch"] = val("touch");
            }
            ojson k = val("keepout");
            bool any = false;
            if (k.is_object()) for (auto& [edge, v] : k.items()) any = any || (v.is_number() && v.get<double>() != 0);
            if (any) e["keepout"] = k;
        }
        list.push_back(e);
        list = normalize_outputs(list);
    } catch (const std::exception&) {
        list = normalize_outputs(ojson::array({ojson{{"type", "serial"}, {"id", "o1"}}}));
    }
    const bool companion = cfg.is_object() && cfg.contains("companion") && cfg["companion"].is_object() &&
                           cfg["companion"].value("enabled", false);
    if (companion && list[0]["type"] != "network") list.push_back(ojson{{"id", "net"}, {"type", "network"}});
    return list;
}

std::vector<ojson> outputs(const ojson& cfg) {
    ojson list;
    if (cfg.is_object() && cfg.contains("display") && cfg["display"].is_object() && cfg["display"].contains("outputs") &&
        cfg["display"]["outputs"].is_array() && !cfg["display"]["outputs"].empty()) {
        try {
            list = normalize_outputs(cfg["display"]["outputs"]);
        } catch (const std::exception&) {
            list = ojson();
        }
    }
    if (!list.is_array()) list = legacy_outputs(cfg);
    return std::vector<ojson>(list.begin(), list.end());
}

bool has_network_output(const ojson& cfg) {
    auto list = outputs(cfg);
    return std::any_of(list.begin(), list.end(), [](const ojson& e) { return e["type"] == "network"; });
}

bool has_local_output(const ojson& cfg) {
    auto list = outputs(cfg);
    return std::any_of(list.begin(), list.end(), [](const ojson& e) { return e["type"] != "network"; });
}

ojson normalize_target_displays(const ojson& list) {
    if (!list.is_array()) throw std::invalid_argument("Liste erwartet / list required");
    ojson out = ojson::array();
    for (auto& x : list) {
        if (!x.is_string()) throw std::invalid_argument("Display-ID als Text erwartet / display ID as text required");
        std::string v = trim(x.get<std::string>());
        if (v.empty()) continue;
        if (v.size() > 300 || (v != "all" && v != "primary" && v != "network" && !device::valid_layout_id(v)))
            throw std::invalid_argument("Display-ID ungültig / invalid display ID");
        if (std::find(out.begin(), out.end(), ojson(v)) == out.end()) out.push_back(v);
    }
    if (out.size() > MAX_TARGET_DISPLAYS)
        throw std::invalid_argument("Höchstens " + std::to_string(MAX_TARGET_DISPLAYS) + " Ziele / at most " + std::to_string(MAX_TARGET_DISPLAYS) + " targets");
    if (out.empty()) out.push_back("primary");
    return out;
}

std::vector<std::string> target_displays(const ojson& cfg) {
    const ojson* g = cfg.is_object() && cfg.contains("game_mode") && cfg["game_mode"].is_object() ? &cfg["game_mode"] : nullptr;
    ojson list;
    try {
        if (g && g->contains("target_displays") && (*g)["target_displays"].is_array() && !(*g)["target_displays"].empty())
            list = normalize_target_displays((*g)["target_displays"]);
        else if (g && g->contains("target_display") && (*g)["target_display"].is_string())
            list = normalize_target_displays(ojson::array({(*g)["target_display"]}));
    } catch (const std::exception&) {
        list = ojson();
    }
    if (!list.is_array()) list = ojson::array({"primary"});
    return list.get<std::vector<std::string>>();
}

}  // namespace fl::config
