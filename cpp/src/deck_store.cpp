// © 2026 FuchsLabs – FuchsDeck: begrenzte lokale Dateien, atomar geschrieben.
#include "deck_store.h"

#include <windows.h>
#include <chrono>
#include <fstream>
#include <map>
#include <mutex>

namespace fl::deck {
namespace {
namespace fs = std::filesystem;

constexpr const wchar_t* devices_file = L"devices.allow";

bool reparse(const fs::path& path) {
    const auto attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

std::optional<std::string> read_bounded(const fs::path& path) {
    std::error_code ec;
    if (reparse(path) || !fs::is_regular_file(path, ec)) return {};
    const auto size = fs::file_size(path, ec);
    if (ec || size > file_limit) return {};
    std::ifstream in(path, std::ios::binary);
    std::string out(static_cast<size_t>(size), '\0');
    if (!in.read(out.data(), static_cast<std::streamsize>(out.size()))) return {};
    return out;
}

bool write_atomic(const fs::path& path, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    if (reparse(path.parent_path()) || reparse(path)) return false;
    auto temp = path;
    temp += L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()))) return false;
    }
    return MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

struct Cache {
    std::shared_ptr<const std::vector<Deck>> decks;
    std::chrono::steady_clock::time_point checked;
};
std::mutex cache_mutex;
std::map<std::wstring, Cache> cache;

std::vector<Deck> load(const fs::path& directory) {
    std::map<std::string, Deck> found;   // nach ID sortiert
    std::error_code ec;
    if (reparse(directory)) return {};
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end && found.size() < deck_limit; it.increment(ec)) {
        if (it->path().extension() != L".json") continue;
        const auto bytes = read_bounded(it->path());
        if (!bytes) continue;
        auto deck = parse(*bytes);
        if (!deck || it->path().stem().wstring() != std::wstring(deck->id.begin(), deck->id.end())) continue;
        found.emplace(deck->id, std::move(*deck));
    }
    std::vector<Deck> out;
    for (auto& [id, deck] : found) out.push_back(std::move(deck));
    return out;
}

void invalidate(const fs::path& directory) {
    std::lock_guard lock(cache_mutex);
    cache.erase(directory.wstring());
}

fs::path file_of(const fs::path& directory, const std::string& id) { return directory / (id + ".json"); }

}  // namespace

std::string save(const fs::path& directory, const Deck& deck) {
    const auto bytes = to_json(deck).dump(2);
    if (!parse(bytes)) return "Deck ungültig / invalid deck";
    std::error_code ec;
    if (!fs::exists(file_of(directory, deck.id), ec) && load(directory).size() >= deck_limit)
        return "Höchstens 16 Decks / at most 16 decks";
    if (!write_atomic(file_of(directory, deck.id), bytes)) return "Speichern fehlgeschlagen / save failed";
    invalidate(directory);
    return {};
}

std::string erase(const fs::path& directory, const std::string& id) {
    if (!valid_id(id)) return "Ungültige ID / invalid id";
    std::error_code ec;
    fs::remove(file_of(directory, id), ec);
    invalidate(directory);
    return ec ? "Löschen fehlgeschlagen / delete failed" : "";
}

std::shared_ptr<const std::vector<Deck>> cached_decks(const fs::path& directory) {
    std::lock_guard lock(cache_mutex);
    auto& entry = cache[directory.wstring()];
    const auto now = std::chrono::steady_clock::now();
    if (!entry.decks || now - entry.checked > std::chrono::milliseconds(500)) {
        entry.decks = std::make_shared<const std::vector<Deck>>(load(directory));
        entry.checked = now;
    }
    return entry.decks;
}

std::optional<Deck> cached_deck(const fs::path& directory, const std::string& id) {
    const auto decks = cached_decks(directory);
    for (const auto& deck : *decks) if (deck.id == id) return deck;
    return {};
}

std::set<std::string> allowed_devices(const fs::path& directory) {
    std::set<std::string> out;
    const auto bytes = read_bounded(directory / devices_file);
    if (!bytes) return out;
    const auto j = Json::parse(*bytes, nullptr, false);
    if (j.is_array())
        for (const auto& item : j)
            if (item.is_string()) out.insert(item.get<std::string>());
    return out;
}

std::string set_device_allowed(const fs::path& directory, const std::string& device, bool allowed) {
    if (device.empty() || device.size() > 128) return "Ungültiges Gerät / invalid device";
    auto devices = allowed_devices(directory);
    if (allowed) devices.insert(device);
    else devices.erase(device);
    return write_atomic(directory / devices_file, Json(devices).dump()) ? "" : "Speichern fehlgeschlagen / save failed";
}

}  // namespace fl::deck
