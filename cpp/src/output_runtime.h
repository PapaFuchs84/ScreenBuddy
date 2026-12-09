// © 2026 FuchsLabs
// Mehr-Ausgabe-Betrieb, Laufzeitlogik ohne Zugriff auf Geräte: Zielauswahl des Game-Mode, Erreichbarkeit und COM-Port-Wahl.
// Reine Funktionen, damit sie ohne Ports, Fenster und Netzwerk getestet werden können.
#pragma once

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <vector>

namespace fl::runtime {

// Gehört die Ansicht zu einem der Ziele aus game_mode.target_displays?
//   "all"      jede Ansicht (lokale Ausgänge und Companion-Geräte)
//   "primary"  der erste lokale Ausgang; gibt es keinen, die Netzwerkausgabe (primary = true für deren Ansichten)
//   "network"  jede Companion-Ansicht (phone)
//   sonst      Layout-ID eines lokalen Ausgangs oder Geräte-ID eines Companion-Geräts (view_id)
// view_id: Layout-ID des lokalen Ausgangs bzw. Geräte-ID; leer bei der gemeinsamen Companion-Ansicht.
inline bool game_target_matches(const std::vector<std::string>& targets, const std::string& view_id, bool phone, bool primary = false) {
    for (const auto& target : targets) {
        if (target == "all") return true;
        if (target == "primary") { if (primary) return true; continue; }
        if (target == "network") { if (phone) return true; continue; }
        if (!view_id.empty() && view_id == target) return true;
    }
    return false;
}

struct LocalState {
    std::string id;   // Layout-ID (leer, solange unbekannt)
    bool ok = false;  // Verbindung steht
};

// Ist dieses Ziel gerade erreichbar? locals: nur echte lokale Ausgänge in Konfigurationsreihenfolge, clients: verbundene Companion-Geräte.
inline bool target_reachable(const std::string& target, const std::vector<LocalState>& locals, const std::vector<std::string>& clients) {
    const bool any_client = !clients.empty();
    if (target == "all")
        return any_client || std::any_of(locals.begin(), locals.end(), [](const LocalState& l) { return l.ok; });
    if (target == "primary") return locals.empty() ? any_client : locals.front().ok;
    if (target == "network") return any_client;
    for (const auto& l : locals)
        if (!l.id.empty() && l.id == target) return l.ok;
    return std::find(clients.begin(), clients.end(), target) != clients.end();
}

inline std::vector<std::string> unreachable_targets(const std::vector<std::string>& targets, const std::vector<LocalState>& locals,
                                                    const std::vector<std::string>& clients) {
    std::vector<std::string> out;
    for (const auto& t : targets)
        if (!target_reachable(t, locals, clients)) out.push_back(t);
    return out;
}

// Erfüllt, wenn mindestens ein Ziel erreichbar ist (eine leere Liste gilt als "primary").
inline bool targets_satisfied(const std::vector<std::string>& targets, const std::vector<LocalState>& locals,
                              const std::vector<std::string>& clients) {
    if (targets.empty()) return target_reachable("primary", locals, clients);
    return unreachable_targets(targets, locals, clients).size() < targets.size();
}

inline bool same_port(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::toupper((unsigned char)a[i]) != std::toupper((unsigned char)b[i])) return false;
    return true;
}

// AUTO: der erste gefundene Anschluss, der weder von einem anderen Eintrag fest konfiguriert noch schon belegt ist.
inline std::optional<std::string> pick_port(const std::vector<std::string>& candidates, const std::vector<std::string>& exclude) {
    for (const auto& c : candidates) {
        const bool taken = std::any_of(exclude.begin(), exclude.end(), [&](const std::string& e) { return same_port(c, e); });
        if (!taken) return c;
    }
    return std::nullopt;
}

}  // namespace fl::runtime
