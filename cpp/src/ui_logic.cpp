// © 2026 FuchsLabs
#include "ui_logic.h"

#include <algorithm>
#include <cctype>
#include <set>

#include "qrcodegen.hpp"
#include "render.h"
#include "util.h"

namespace fl::ui::logic {

std::optional<std::string> normalize_hex(const std::string& input) {
    std::string s = trim(input);
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 3 && s.size() != 6) return std::nullopt;
    for (char c : s)
        if (!std::isxdigit(static_cast<unsigned char>(c))) return std::nullopt;
    std::string out = "#";
    for (char c : s) {
        char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        out += up;
        if (s.size() == 3) out += up;
    }
    return out;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    std::string line;
    auto flush = [&] {
        std::string t = trim(line);
        if (!t.empty()) out.push_back(t);
        line.clear();
    };
    for (char c : text) {
        if (c == '\r' || c == '\n') flush();
        else line += c;
    }
    flush();
    return out;
}

std::string lines_join(const std::vector<std::string>& lines) {
    std::string out;
    for (const auto& l : lines) {
        if (!out.empty()) out += "\r\n";
        out += l;
    }
    return out;
}

std::vector<std::string> id_list(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&] {
        if (!cur.empty() && std::find(out.begin(), out.end(), cur) == out.end()) out.push_back(cur);
        cur.clear();
    };
    for (char c : text) {
        if (c >= '0' && c <= '9') cur += c;
        else flush();
    }
    flush();
    return out;
}

std::string set_id(const std::string& text, const std::string& id, bool on) {
    auto ids = id_list(text);
    auto it = std::find(ids.begin(), ids.end(), id);
    if (on && it == ids.end()) ids.push_back(id);
    if (!on && it != ids.end()) ids.erase(it);
    return lines_join(ids);
}

std::vector<std::string> link_accounts(std::vector<std::string> links, const Account& a, const Account& b) {
    const std::string av = a.platform + ":" + a.id, bv = b.platform + ":" + b.id;
    auto split = [](const std::string& line) {
        std::vector<std::string> parts;
        std::string cur;
        for (char c : line) {
            if (c == '|') { parts.push_back(cur); cur.clear(); }
            else cur += c;
        }
        parts.push_back(cur);
        return parts;
    };
    auto same = [](const std::string& x, const std::string& y) { return casefold(x) == casefold(y); };
    for (auto& line : links) {
        auto parts = split(line);
        bool hit = false;
        for (size_t i = 1; i < parts.size(); ++i)
            if (same(parts[i], av) || same(parts[i], bv)) hit = true;
        if (!hit) continue;
        for (const auto& v : {av, bv})
            if (std::none_of(parts.begin() + 1, parts.end(), [&](const std::string& p) { return same(p, v); })) parts.push_back(v);
        std::string joined;
        for (size_t i = 0; i < parts.size(); ++i) joined += (i ? "|" : "") + parts[i];
        line = joined;
        return links;
    }
    links.push_back(a.name + "|" + av + "|" + bv);
    return links;
}

static bool alias_line_for(const std::string& line, const Account& a, std::string* alias = nullptr) {
    const auto bar = line.find('|');
    if (bar == std::string::npos) return false;
    const std::string key = a.platform + ":" + a.id;
    size_t pos = bar + 1;
    while (pos <= line.size()) {
        size_t next = line.find('|', pos);
        std::string part = trim(line.substr(pos, next == std::string::npos ? std::string::npos : next - pos));
        if (casefold(part) == casefold(key)) {
            if (alias) *alias = trim(line.substr(0, bar));
            return true;
        }
        if (next == std::string::npos) break;
        pos = next + 1;
    }
    return false;
}

std::vector<std::string> set_alias(std::vector<std::string> aliases, const Account& a, const std::string& alias) {
    std::string clean;
    for (char c : alias)
        if (c != '|' && c != '\r' && c != '\n') clean += c;
    clean = trim(clean);
    std::u32string u = to_u32(clean);  // 40 Zeichen (nicht Bytes), wie das Eingabefeld
    if (u.size() > 40) { u.resize(40); clean = trim(from_u32(u)); }
    // Nur den Eintrag dieses Kontos entfernen; Zeilen mit mehreren Konten behalten die übrigen
    std::vector<std::string> kept;
    for (const auto& l : aliases) {
        if (!alias_line_for(l, a)) { kept.push_back(l); continue; }
        const auto bar = l.find('|');
        std::string rest = trim(l.substr(0, bar));
        size_t others = 0;
        size_t pos = bar + 1;
        while (pos <= l.size()) {
            size_t next = l.find('|', pos);
            std::string part = trim(l.substr(pos, next == std::string::npos ? std::string::npos : next - pos));
            if (casefold(part) != casefold(a.platform + ":" + a.id) && !part.empty()) { rest += "|" + part; ++others; }
            if (next == std::string::npos) break;
            pos = next + 1;
        }
        if (others) kept.push_back(rest);
    }
    aliases = std::move(kept);
    if (!clean.empty()) aliases.push_back(clean + "|" + a.platform + ":" + a.id);
    return aliases;
}

std::string alias_of(const std::vector<std::string>& aliases, const Account& a) {
    for (const auto& l : aliases) {
        std::string alias;
        if (alias_line_for(l, a, &alias)) return alias;
    }
    return "";
}

std::string entity_id_of(const std::string& line) {
    std::string id = line.substr(0, line.find('|'));
    id = trim(id);
    std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return id;
}

static bool valid_entity(const std::string& id) {
    size_t dot = id.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= id.size() || id.find('.', dot + 1) != std::string::npos) return false;
    for (size_t i = 0; i < id.size(); ++i) {
        char c = id[i];
        if (i == dot) continue;
        if (!((c >= 'a' && c <= 'z') || c == '_' || (i > dot && c >= '0' && c <= '9'))) return false;
    }
    return true;
}

bool has_entity(const std::vector<std::string>& lines, const std::string& id) {
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return entity_id_of(l) == id; });
}

std::string add_entity(std::vector<std::string>& lines, const std::string& id_in, size_t max) {
    std::string id = entity_id_of(id_in);
    if (!valid_entity(id)) return "invalid";
    if (has_entity(lines, id)) return {};
    if (lines.size() >= max) return "full";
    lines.push_back(id);
    return {};
}

void remove_entity(std::vector<std::string>& lines, const std::string& id) {
    lines.erase(std::remove_if(lines.begin(), lines.end(), [&](const std::string& l) { return entity_id_of(l) == id; }), lines.end());
}

std::vector<std::string> color_warnings(const std::map<std::string, std::string>& colors) {
    auto get = [&](const char* k) -> std::optional<Color> {
        auto it = colors.find(k);
        return it == colors.end() ? std::nullopt : render::parse_color(it->second);
    };
    std::vector<std::string> out;
    auto check = [&](const char* a, const char* b, double need, const char* id) {
        auto ca = get(a), cb = get(b);
        if (ca && cb && render::contrast(*ca, *cb) < need) out.push_back(id);
    };
    check("text", "bg", 4.5, "text_bg");
    check("text", "card", 4.5, "text_card");
    check("muted", "bg", 3, "muted_bg");
    check("accent", "bg", 3, "accent_bg");
    return out;
}

std::vector<size_t> filter_indices(const std::vector<std::string>& names, const std::vector<bool>& selected,
                                   const std::string& query, size_t cap) {
    const std::string q = casefold(trim(query));
    std::vector<size_t> on, off;
    for (size_t i = 0; i < names.size(); ++i) {
        bool picked = i < selected.size() && selected[i];
        if (!q.empty() && casefold(names[i]).find(q) == std::string::npos) continue;
        (picked ? on : off).push_back(i);
    }
    on.insert(on.end(), off.begin(), off.end());
    if (on.size() > cap) on.resize(cap);
    return on;
}

Image qr_image(const std::string& text, int module_px) {
    using qrcodegen::QrCode;
    QrCode qr = QrCode::encodeText(text.c_str(), QrCode::Ecc::MEDIUM);
    const int border = 4, modules = qr.getSize() + 2 * border, px = modules * std::max(1, module_px);
    Image img(px, px, Color{255, 255, 255});
    for (int y = 0; y < px; ++y)
        for (int x = 0; x < px; ++x) {
            int mx = x / module_px - border, my = y / module_px - border;
            if (mx >= 0 && my >= 0 && mx < qr.getSize() && my < qr.getSize() && qr.getModule(mx, my)) img.px[size_t(y) * px + x] = 0xFF000000u;
        }
    return img;
}

// ---------------------------------------------------------------- Ausgabegeräte
namespace {

std::string upper(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
std::string type_of(const ojson& e) { return e.is_object() && e.contains("type") && e["type"].is_string() ? e["type"].get<std::string>() : std::string(); }
std::string port_of(const ojson& e) {
    const std::string p = e.is_object() && e.contains("port") && e["port"].is_string() ? trim(e["port"].get<std::string>()) : std::string();
    return p.empty() || casefold(p) == "auto" ? "AUTO" : upper(p);
}
std::string monitor_of(const ojson& e) {
    return e.is_object() && e.contains("monitor") && e["monitor"].is_string() ? casefold(trim(e["monitor"].get<std::string>())) : std::string();
}
std::string number(size_t n) { return std::to_string(n); }

}  // namespace

std::string output_title(const ojson& e, bool en) {
    const std::string type = type_of(e);
    if (type == "serial") {
        const std::string port = port_of(e);
        return std::string("USB-Display · ") + (port == "AUTO" ? (en ? "automatic" : "automatisch") : port);
    }
    if (type == "monitor") {
        const std::string mon = e.contains("monitor") && e["monitor"].is_string() ? trim(e["monitor"].get<std::string>()) : std::string();
        return std::string(en ? "Monitor · " : "Bildschirm · ") + (mon.empty() ? (en ? "automatic" : "automatisch") : mon);
    }
    if (type == "network") return en ? "Network (Companion)" : "Netzwerk (Companion)";
    return type.empty() ? "?" : type;
}

std::string output_summary(const std::vector<ojson>& outputs, bool en) {
    std::vector<std::pair<std::string, size_t>> groups;
    for (const auto& e : outputs) {
        const std::string type = type_of(e);
        auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.first == type; });
        if (it == groups.end()) groups.emplace_back(type, 1);
        else ++it->second;
    }
    std::string out;
    for (const auto& [type, count] : groups) {
        std::string name = type == "serial" ? "USB" : type == "monitor" ? (en ? "Monitor" : "Bildschirm") : type == "network" ? (en ? "Network" : "Netzwerk") : type;
        if (count > 1) name = number(count) + " × " + name;
        out += (out.empty() ? "" : " + ") + name;
    }
    return out.empty() ? (en ? "none" : "keine") : out;
}

std::optional<Bilingual> check_outputs(const std::vector<ojson>& outputs) {
    constexpr size_t MAX = 8;
    if (outputs.empty())
        return Bilingual{"Mindestens ein Ausgabegerät ist nötig.", "At least one output device is required."};
    if (outputs.size() > MAX)
        return Bilingual{"Höchstens " + number(MAX) + " Ausgabegeräte.", "At most " + number(MAX) + " output devices."};
    std::set<std::string> ports, monitors;
    int networks = 0, autos = 0;
    for (size_t i = 0; i < outputs.size(); ++i) {
        const ojson& e = outputs[i];
        const std::string n = number(i + 1);
        const std::string type = type_of(e);
        const std::string de = "Gerät " + n + " (" + output_title(e, false) + "): ", en = "Device " + n + " (" + output_title(e, true) + "): ";
        if (type == "serial") {
            const std::string port = port_of(e);
            if (port == "AUTO") {
                if (++autos > 1)
                    return Bilingual{de + "Nur ein USB-Display darf „automatisch“ suchen. Wähle für die anderen feste COM-Ports.",
                                     en + "Only one USB display may search automatically. Pick fixed COM ports for the others."};
            } else if (!ports.insert(port).second)
                return Bilingual{de + "Der Port " + port + " ist schon einem anderen Gerät zugeordnet.",
                                 en + "Port " + port + " is already assigned to another device."};
        } else if (type == "monitor") {
            if (!monitors.insert(monitor_of(e)).second)
                return Bilingual{de + "Dieser Bildschirm ist schon einem anderen Gerät zugeordnet.",
                                 en + "This monitor is already assigned to another device."};
        } else if (type == "network") {
            if (++networks > 1)
                return Bilingual{de + "Es gibt höchstens einen Netzwerk-Ausgang; Companion-Geräte teilen sich ihn.",
                                 en + "There is at most one network output; Companion devices share it."};
        } else
            return Bilingual{de + "Unbekannter Typ.", en + "Unknown type."};
    }
    return std::nullopt;
}

ojson new_output(const std::string& type, const std::vector<ojson>& existing, const std::vector<std::string>& ports,
                 const std::vector<std::string>& monitors) {
    std::set<std::string> ids, used_ports, used_monitors;
    for (const auto& e : existing) {
        if (e.is_object() && e.contains("id") && e["id"].is_string()) ids.insert(e["id"].get<std::string>());
        if (type_of(e) == "serial") {
            const std::string p = port_of(e);
            if (p != "AUTO") used_ports.insert(p);
        } else if (type_of(e) == "monitor")
            used_monitors.insert(monitor_of(e));
    }
    const std::string prefix = type == "network" ? "net" : "o";
    std::string id = type == "network" ? "net" : "";
    if (id.empty() || ids.count(id))
        for (int n = 1;; ++n) {
            id = prefix + std::to_string(n);
            if (!ids.count(id)) break;
        }
    ojson e = {{"id", id}, {"type", type}};
    if (type == "serial") {
        std::string port = "AUTO";
        bool found = false;
        for (const auto& p : ports)
            if (!used_ports.count(upper(p))) { port = upper(p); found = true; break; }
        if (!found) port = "AUTO";
        e["port"] = port;
        e["orientation"] = "landscape";
        e["brightness"] = 50;
        e["reset_on_start"] = true;
    } else if (type == "monitor") {
        std::string mon;
        for (const auto& m : monitors)
            if (!used_monitors.count(casefold(m))) { mon = m; break; }
        e["monitor"] = mon;
        e["touch"] = true;
        e["orientation"] = "landscape";
    }
    return e;
}

bool recommends_fixed_ports(const std::vector<ojson>& outputs) {
    return std::count_if(outputs.begin(), outputs.end(), [](const ojson& e) { return type_of(e) == "serial"; }) > 1;
}

std::string localize_message(const std::string& message, bool english) {
    const auto parts = split(message, " / ");
    if (parts.size() == 2) return trim(parts[english ? 1 : 0]);
    // Ausgang n / output n: <DE> / <EN>
    if (parts.size() == 3 && parts[0].rfind("Ausgang ", 0) == 0 && parts[1].rfind("output ", 0) == 0) {
        const auto colon = parts[1].find(": ");
        if (colon != std::string::npos)
            return english ? parts[1].substr(0, colon) + ": " + parts[2] : parts[0] + ": " + parts[1].substr(colon + 2);
    }
    return message;
}

std::vector<std::string> toggle_target(std::vector<std::string> targets, const std::string& id, bool on) {
    targets.erase(std::remove(targets.begin(), targets.end(), std::string()), targets.end());
    const auto has = [&](const std::string& x) { return std::find(targets.begin(), targets.end(), x) != targets.end(); };
    if (on) {
        if (id == "all") targets = {"all"};
        else {
            targets.erase(std::remove(targets.begin(), targets.end(), std::string("all")), targets.end());
            if (!has(id)) targets.push_back(id);
        }
    } else
        targets.erase(std::remove(targets.begin(), targets.end(), id), targets.end());
    if (targets.empty()) targets.push_back("primary");
    return targets;
}
}  // namespace fl::ui::logic
