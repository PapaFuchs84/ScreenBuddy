// © 2026 FuchsLabs – FuchsDeck: Aktionen auf dem PC ausführen (eigener Thread).
#pragma once
#include "deck.h"
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace fl::deck {

// "ctrl+alt+s" → virtuelle Tastencodes in Drückreihenfolge; leer = ungültig.
std::vector<uint16_t> parse_hotkey(std::string_view combo);

// Trennbar für Tests: nichts davon wird dort wirklich ausgeführt.
struct Platform {
    std::function<bool()> locked;
    std::function<bool(const std::string& path, const std::string& args)> program;
    std::function<bool(const std::string& url)> url;
    std::function<bool(const std::vector<uint16_t>& keys)> hotkey;
    std::function<bool(const std::string& text)> text;
    std::function<bool(const std::string& media_key)> media;
    std::function<void(const std::string& entity)> home_assistant;
};
Platform windows_platform();   // home_assistant setzt der Aufrufer

class Runner {
public:
    explicit Runner(Platform platform);
    ~Runner();
    // Reiht Taste (Einzelaktion oder Makro) ein; false = Warteschlange voll oder PC gesperrt.
    bool run(const Key& key);

private:
    void loop(std::stop_token stop);
    bool execute(const Step& step, std::stop_token stop);
    Platform platform_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<std::vector<Step>> queue_;
    std::jthread thread_;   // zuletzt: endet vor den übrigen Membern
};

bool program_running(const std::string& path);   // Statuspunkt: Prozess mit diesem Dateinamen läuft
bool system_muted(bool microphone = false);      // Statusrand für die Stumm-Tasten

}  // namespace fl::deck
