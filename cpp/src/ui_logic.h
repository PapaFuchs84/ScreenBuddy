// © 2026 FuchsLabs
// Reine Logik der nativen Einstellungsseiten (ohne Fenster, ohne Netz) – testbar in fl-tests.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "config.h"
#include "gfx.h"

namespace fl::ui::logic {

// "abc", "#abc", "aabbcc", "#AABBCC" → "#AABBCC"; sonst nullopt. Leer ist keine Farbe (siehe Aufrufer).
std::optional<std::string> normalize_hex(const std::string& input);

// Nicht leere, getrimmte Zeilen (CR/LF/CRLF) und die Rückrichtung mit CRLF (EDIT-Felder).
std::vector<std::string> lines_of(const std::string& text);
std::string lines_join(const std::vector<std::string>& lines);

// Zahlen-IDs (Discord): alle Ziffernfolgen, ohne Doppelte, Reihenfolge bleibt. set_id fügt hinzu bzw. entfernt.
std::vector<std::string> id_list(const std::string& text);
std::string set_id(const std::string& text, const std::string& id, bool on);

// Verknüpfungen „Name|discord:ID|steam:ID|xbox:Name“. Beide Konten landen in derselben Zeile (vorhandene wird erweitert).
struct Account {
    std::string platform, id, name;
};
std::vector<std::string> link_accounts(std::vector<std::string> links, const Account& a, const Account& b);

// Anzeigenamen „Anzeigename|plattform:ID“ (eine Zeile je Konto). Leerer Name entfernt den Eintrag; '|' und Zeilenumbrüche
// werden entfernt, Länge höchstens 40 Zeichen. alias_of liefert den Anzeigenamen des Kontos oder "".
std::vector<std::string> set_alias(std::vector<std::string> aliases, const Account& a, const std::string& alias);
std::string alias_of(const std::vector<std::string>& aliases, const Account& a);

// Home-Assistant-Entitäten „sensor.x“ oder „sensor.x|Name“, höchstens max Einträge.
// Rückgabe leer bei Erfolg, sonst Fehlerschlüssel: "invalid" | "full".
std::string add_entity(std::vector<std::string>& lines, const std::string& id, size_t max);
void remove_entity(std::vector<std::string>& lines, const std::string& id);
bool has_entity(const std::vector<std::string>& lines, const std::string& id);
std::string entity_id_of(const std::string& line);  // Teil vor „|“, kleingeschrieben

// Lesbarkeit der eigenen Farben (WCAG wie auf dem Display). Schlüssel: bg, card, text, muted, accent (#RRGGBB).
// Rückgabe: Kennungen der zu schwachen Paare: "text_bg", "text_card", "muted_bg", "accent_bg".
std::vector<std::string> color_warnings(const std::map<std::string, std::string>& colors);

// Gefilterte Reihenfolge für Auswahllisten: Treffer der Suche (Groß/Kleinschreibung egal), Angehakte zuerst, höchstens cap.
// names: Anzeigename je Eintrag; selected: angehakt je Eintrag. Rückgabe: Indizes.
std::vector<size_t> filter_indices(const std::vector<std::string>& names, const std::vector<bool>& selected,
                                   const std::string& query, size_t cap);

// QR-Code als Bild (schwarz auf weiß mit Ruhezone), module_px Pixel je Modul.
Image qr_image(const std::string& text, int module_px = 6);

// ---------- Ausgabegeräte (display.outputs) und Game-Mode-Ziele ----------
// Einträge sind normalisierte Ausgänge im Sinn von fl::config::normalize_outputs (id, type, port|monitor, …).

struct Bilingual {
    std::string de, en;
    const std::string& get(bool english) const { return english ? en : de; }
};

// Kurzname eines Ausgangs: "USB-Display · COM3", "Bildschirm · \\.\DISPLAY2", "Netzwerk (Companion)".
std::string output_title(const ojson& entry, bool english);
// Zusammenfassung nach Typ in Reihenfolge des Auftretens: "USB + Bildschirm + Netzwerk"; mehrfach "2 × USB + Bildschirm".
std::string output_summary(const std::vector<ojson>& outputs, bool english);
// Prüft die Liste so wie config::merge, aber mit verständlicher, zweisprachiger Meldung (Ausgang n: …).
// nullopt = in Ordnung. Leere Liste ist hier ein Fehler (sonst fiele die Konfiguration auf die Altfelder zurück).
std::optional<Bilingual> check_outputs(const std::vector<ojson>& outputs);
// Neuer Eintrag mit freier ID. ports/monitors: erkannte COM-Ports bzw. Monitorkennungen (bevorzugte zuerst).
// serial: erster noch nicht belegter Port, sonst AUTO; monitor: erster freier Bildschirm, sonst "" (Standard).
ojson new_output(const std::string& type, const std::vector<ojson>& existing,
                 const std::vector<std::string>& ports, const std::vector<std::string>& monitors);
// Mehr als ein serielles Display: feste COM-Ports statt AUTO empfehlen.
bool recommends_fixed_ports(const std::vector<ojson>& outputs);
// Meldung aus config::merge/normalize_outputs ("Ausgang 1 / output 1: Port doppelt / duplicate port: COM3") in einer Sprache.
std::string localize_message(const std::string& message, bool english);

// Game-Mode-Ziele (game_mode.target_displays): "all" schließt alles andere aus, jede Einzelwahl löst "all" ab,
// leer wird "primary". Reihenfolge der Angehakten bleibt, ohne Doppelte.
std::vector<std::string> toggle_target(std::vector<std::string> targets, const std::string& id, bool on);

}  // namespace fl::ui::logic
