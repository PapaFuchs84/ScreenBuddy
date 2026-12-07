// © 2026 FuchsLabs – FuchsDeck: Tastenseiten (reines Modell, ohne Grafik, Netz und Ausführung).
#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace fl::deck {

using Json = nlohmann::json;

inline constexpr size_t file_limit = 256 * 1024, folder_limit = 16, step_limit = 16;
inline constexpr size_t label_limit = 32, target_limit = 2048, text_limit = 1000;
inline constexpr int wait_limit_ms = 60000;

enum class Type { program, url, hotkey, text, media, home_assistant, macro, folder, back, wait };
enum class Effect { none, pulse, flame, bars, blink };

struct Step {
    Type type = Type::url;
    std::string target;   // Pfad, URL, Tastenkombi, Text, Medientaste, Entität oder Ordner-ID
    std::string args;     // nur bei program
    int wait_ms = 0;      // nur bei wait
};

struct Key {
    int slot = 0;                  // 0 … Spalten*Zeilen-1, zeilenweise
    std::string label, icon, image; // image: Dateiname im Deck-Ordner (PNG/GIF), ohne Pfad
    Effect effect = Effect::none;
    Step action;
    std::vector<Step> steps;       // nur bei macro
    bool confirm = false;          // Standard: an bei program und macro
};

struct Folder {
    std::string id, name;
    std::vector<Key> keys;
};

struct Deck {
    std::string id, name;
    int columns = 4, rows = 3;     // erlaubt: 3×2, 4×3, 5×3
    std::vector<Key> keys;
    std::vector<Folder> folders;   // eine Ebene

    const Folder* folder(std::string_view folder_id) const;
};

// Raster in logischen Koordinaten des 480×320-Entwurfs, skaliert auf die Zielgröße.
struct Rect { int x = 0, y = 0, w = 0, h = 0; };
Rect key_rect(const Deck& deck, int slot, int width, int height);
// Taste unter dem Punkt; Kopf, Fuß und Zwischenräume liefern nichts.
std::optional<int> slot_at(const Deck& deck, int x, int y, int width, int height);

bool valid_id(std::string_view id);
bool valid_grid(int columns, int rows);
bool confirm_by_default(Type type);
// Ungültige Dokumente werden ganz abgelehnt: eine Taste darf nie etwas anderes tun als angezeigt.
std::optional<Deck> parse(std::string_view bytes);
Json to_json(const Deck& deck);
// Makro im Editor: eine Zeile je Schritt, z. B. "hotkey ctrl+alt+s", "wait 3", "program C:\x.exe | args".
std::optional<std::vector<Step>> steps_from_text(std::string_view text);
std::string steps_to_text(const std::vector<Step>& steps);

}  // namespace fl::deck
