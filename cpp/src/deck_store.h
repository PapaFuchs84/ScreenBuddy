// © 2026 FuchsLabs – FuchsDeck: Deck-Dateien und Geräte-Freigaben in <config>\decks\.
// Bewusst nicht in config.json: dort kann die lokale HTTP-Schnittstelle ohne Token schreiben.
#pragma once
#include "deck.h"
#include <filesystem>
#include <memory>
#include <set>

namespace fl::deck {

inline constexpr size_t deck_limit = 16;

// Leerer Rückgabetext = Erfolg.
std::string save(const std::filesystem::path& directory, const Deck& deck);
std::string erase(const std::filesystem::path& directory, const std::string& id);
// Zwischengespeichert (höchstens alle 0,5 s neu geprüft); save/erase frischen sofort auf.
std::shared_ptr<const std::vector<Deck>> cached_decks(const std::filesystem::path& directory);
std::optional<Deck> cached_deck(const std::filesystem::path& directory, const std::string& id);

// Companion-Geräte, die Aktionen auslösen dürfen. Standard: keines.
std::set<std::string> allowed_devices(const std::filesystem::path& directory);
std::string set_device_allowed(const std::filesystem::path& directory, const std::string& device, bool allowed);

}  // namespace fl::deck
