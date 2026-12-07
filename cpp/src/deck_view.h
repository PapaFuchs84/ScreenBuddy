// © 2026 FuchsLabs – FuchsDeck: Seite zeichnen und Bedienzustand je Anzeige (Ordner, Bestätigung).
#pragma once
#include "custom_view.h"
#include "deck.h"
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace fl::deck {

inline constexpr double confirm_seconds = 4, flash_seconds = .35, hold_seconds = 30;

// Ergebnis eines Tipps; ausgeführt wird beim Aufrufer.
enum class Press { ignored, changed, run };

// Woher der laufende Tipp kommt (je Thread). Ohne Angabe darf nichts ausgeführt werden.
struct TapOrigin { bool local = false; std::string device; };
const TapOrigin& tap_origin();
class TapScope {
public:
    explicit TapScope(TapOrigin origin);
    ~TapScope();
    TapScope(const TapScope&) = delete;
    TapScope& operator=(const TapScope&) = delete;
private:
    TapOrigin previous_;
};
// Lokaler Touch immer; Companion nur mit freigegebener Geräte-ID.
bool may_run(const TapOrigin& origin, const std::set<std::string>& allowed);

class Session {
public:
    // view: Anzeige-Kennung (Gerät); deck: Deck-ID
    std::string folder(const std::string& view, const std::string& deck) const;
    bool armed(const std::string& view, const std::string& deck, int slot, double now) const;
    bool flashing(const std::string& view, const std::string& deck, int slot, double now) const;
    // Gerade bedient: die Seite soll nicht automatisch weiterblättern.
    bool held(const std::string& view, double now) const;
    // Fortschrittsbalken eines Makros (0…1), sonst negativ.
    void start_progress(const std::string& view, const std::string& deck, int slot, double now, double seconds);
    double progress(const std::string& view, const std::string& deck, int slot, double now) const;
    // Ordner wechseln, Bestätigung scharf schalten oder Ausführung melden.
    Press press(const std::string& view, const std::string& deck, const Key& key, double now);

private:
    struct State {
        std::string folder;
        int armed = -1, flash = -1;
        double armed_until = 0, flash_until = 0;
        int run = -1;
        double run_start = 0, run_seconds = 0;
    };
    std::map<std::string, double> touched_;
    mutable std::mutex mutex_;
    std::map<std::pair<std::string, std::string>, State> states_;
};

struct KeyStatus { bool on = false, running = false, muted = false; };

struct DrawInput {
    const Deck* deck = nullptr;
    std::string view;                                    // Anzeige-Kennung
    std::filesystem::path directory;                     // für eigene Bilder
    int width = 480, height = 320;
    double now = 0;
    std::string clock;                                   // "HH:MM"
    std::string notice;                                  // Hinweis neben der Uhr
    int page = 0, pages = 1;                             // Punkte unten: welches Deck von wie vielen
    std::function<KeyStatus(const Key&)> status;         // optional
    std::function<void(const Key&)> tapped;              // leer = keine Touch-Ziele
};
struct DrawOutput {
    custom::DrawOut page;
    bool animating = false;      // Effekt, GIF oder Fortschritt läuft
    double next_deadline = 0;    // 0 = keiner
};
DrawOutput draw(const Session& session, const DrawInput& input);

}  // namespace fl::deck
