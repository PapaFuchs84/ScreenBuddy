// © 2026 FuchsLabs
// Mehr-Ausgabe-Betrieb, Konfigurationsschicht: display.outputs (Liste von Ausgängen) und game_mode.target_displays.
// Reine Logik auf dem Konfigurations-JSON; öffnet weder Ports noch Fenster.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "config.h"

namespace fl::config {

inline constexpr int CONFIG_VERSION = 2;       // meta.config_version
inline constexpr size_t MAX_OUTPUTS = 8;       // höchstens so viele Einträge in display.outputs
inline constexpr size_t MAX_TARGET_DISPLAYS = 16;

// Eintrag-Form (normalisiert, Schlüsselreihenfolge fest):
//   serial : id, type, port ("AUTO"|"COMn"|…), orientation, brightness 0–100, reset_on_start, [keepout]
//   monitor: id, type, monitor ("" = Standard | "\\.\DISPLAYn"), touch, orientation, [keepout]
//   network: id, type
// keepout nur, wenn angegeben: {top,right,bottom,left} ganze Pixel 0–1000.

bool valid_output_id(const std::string& id);   // [a-z0-9_-]{1,32}

// Prüft und normalisiert eine Ausgabenliste. Wirft std::invalid_argument (zweisprachige Meldung) bei:
// keine Liste / Eintrag kein Objekt / unbekannter type / ungültige oder doppelte id / mehr als MAX_OUTPUTS Einträge /
// mehr als ein network / doppelter COM-Port / doppelter Monitor / mehr als ein serieller Eintrag mit AUTO /
// ungültige orientation, Typen oder keepout. Fehlende id wird vergeben ("o1", "o2", … bzw. "net").
// brightness wird auf 0–100 begrenzt. Unbekannte Schlüssel entfallen. Leere Liste ist gültig.
ojson normalize_outputs(const ojson& list);

// Ausgänge aus den alten Feldern (display.output/port/monitor/orientation/brightness/touch/reset_on_start/keepout);
// bei companion.enabled und lokalem Ausgang zusätzlich {id="net", type="network"}. Nie leer, wirft nie.
ojson legacy_outputs(const ojson& cfg);

// Wirksame Ausgänge: display.outputs, wenn gültig und nicht leer, sonst legacy_outputs(cfg).
// Jeder Eintrag ist ein normalisiertes ojson-Objekt (siehe oben).
std::vector<ojson> outputs(const ojson& cfg);
bool has_network_output(const ojson& cfg);     // mindestens ein Eintrag type == "network"
bool has_local_output(const ojson& cfg);       // mindestens ein Eintrag type == "serial" oder "monitor"

// game_mode.target_displays: "all" | "primary" | "network" | Layout-ID (device::valid_layout_id).
// Prüft/normalisiert (trim, ohne Doppelte, leer → ["primary"]); wirft std::invalid_argument; höchstens MAX_TARGET_DISPLAYS.
ojson normalize_target_displays(const ojson& list);
// Wirksame Ziele: game_mode.target_displays, wenn gültig, sonst Alias [game_mode.target_display], sonst ["primary"].
std::vector<std::string> target_displays(const ojson& cfg);

}  // namespace fl::config
