#include "render_game.h"
#include "render_hardware_hud.h"
// © 2026 FuchsLabs
#include "app.h"
#include "football.h"
#include "frame_pacing.h"
#include <windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#include "custom_view.h"
#include "deck_store.h"
#include "output_config.h"
#include "output_runtime.h"
#include <set>
#include <cmath>

#include <windows.h>
#include <shellapi.h>

#include <fstream>
#include <chrono>
#include <ctime>
#include <set>

#include "bf6.h"
#include "page_samples.h"
#include "discord.h"
#include "friends.h"
#include "ha.h"
#include "i18n.h"
#include "native_settings.h"
#include "plugin_catalog_net.h"
#include "plugin_render.h"
#include "plugin_transport.h"
#include "rss.h"
#include "amp_logic.h"
#include "audio_levels.h"
#include "spotify.h"
#include "theme.h"
#include "tmdb.h"
#include "sysinfo.h"
#include "tray.h"
#include "update.h"
#include "distribution.h"
#include "util.h"
#include "webui.h"
#include "winsetup.h"

namespace fl {

namespace builtin {
namespace {
namespace fs=std::filesystem;
bool plain_path(const fs::path& path) {
    // Symlinks, Junctions und andere Reparse-Punkte einschließlich Eltern ablehnen.
    for (auto current = path; !current.empty();) {
        std::error_code ec;
        auto status = fs::symlink_status(current, ec);
        if (ec && ec != std::errc::no_such_file_or_directory) return false;
        if (!ec && fs::is_symlink(status)) return false;
#ifdef _WIN32
        const auto attr = GetFileAttributesW(current.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
#endif
        const auto parent = current.parent_path();
        if (parent == current) break;
        current = parent;
    }
    return true;
}
bool regular_or_missing(const fs::path& path) {
    if (!plain_path(path)) return false;
    std::error_code ec;
    auto status = fs::symlink_status(path, ec);
    if (ec == std::errc::no_such_file_or_directory) return true;
    return !ec && (status.type() == fs::file_type::not_found || fs::is_regular_file(status));
}
bool ready_directory(const fs::path& path, bool create) {
    if (!plain_path(path)) return false;
    std::error_code ec;
    if (create) fs::create_directories(path, ec);
    if (ec) return false;
    return fs::is_directory(path, ec) && !ec && plain_path(path);
}
bool read_bounded(const fs::path& path, std::string& out, size_t limit = plugins::manifest_limit) {
    if (!regular_or_missing(path)) return false;
#ifdef _WIN32
    HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok = GetFileInformationByHandle(handle, &info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) &&
        info.nFileSizeHigh == 0 && info.nFileSizeLow <= limit;
    if (ok) {
        out.resize(info.nFileSizeLow);
        DWORD bytes = 0;
        ok = ReadFile(handle, out.data(), static_cast<DWORD>(out.size()), &bytes, nullptr) && bytes == out.size();
    }
    CloseHandle(handle);
    return ok;
#else
    int fd = open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return false;
    struct stat info{};
    bool ok = fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && info.st_size >= 0 &&
        static_cast<uint64_t>(info.st_size) <= limit;
    if (ok) {
        out.resize(static_cast<size_t>(info.st_size));
        size_t total = 0;
        while (total < out.size()) {
            auto n = read(fd, out.data() + total, out.size() - total);
            if (n <= 0) { ok = false; break; }
            total += static_cast<size_t>(n);
        }
    }
    close(fd);
    return ok;
#endif
}
bool atomic_write(const fs::path& target, std::string_view data) {
    if (!regular_or_missing(target) || !ready_directory(target.parent_path(), false)) return false;
    static std::atomic<uint64_t> sequence{0};
    // Exklusiv anlegen: keine bestehenden Links verfolgen oder temporäre Dateien überschreiben.
    const auto token = std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path temporary = target;
    temporary += ".tmp-" + std::to_string(token) + "-" + std::to_string(++sequence);
#ifdef _WIN32
    HANDLE handle = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    DWORD count = 0;
    bool ok = WriteFile(handle, data.data(), static_cast<DWORD>(data.size()), &count, nullptr) && count == data.size();
    if (ok) ok = FlushFileBuffers(handle) != 0;
    if (!CloseHandle(handle)) ok = false;
    if (ok) ok = regular_or_missing(target) && MoveFileExW(temporary.c_str(), target.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd < 0) return false;
    bool ok = true;
    size_t total = 0;
    while (total < data.size()) {
        auto n = write(fd, data.data() + total, data.size() - total);
        if (n <= 0) { ok = false; break; }
        total += static_cast<size_t>(n);
    }
    if (ok) ok = fsync(fd) == 0;
    if (close(fd) != 0) ok = false;
    if (ok) {
        std::error_code ec;
        if (!regular_or_missing(target)) ok = false;
        else { fs::rename(temporary, target, ec); ok = !ec; }
    }
#endif
    if (!ok) { std::error_code ignored; fs::remove(temporary, ignored); }
    return ok;
}

std::string write_devices(const fs::path& path,const device::OverlayMap& next,bool reset=false) {
    const auto backup=fs::path(path.wstring()+L".bak");
    if(!regular_or_missing(path) || !regular_or_missing(backup) || !ready_directory(path.parent_path(),false)) return "Unsafe device arrangement path.";
    std::error_code ec;
    if(reset) {fs::remove(backup,ec);if(ec) return "Device backup removal failed.";}
    else if(fs::exists(path,ec)) {std::string old;if(!read_bounded(path,old,device::overlay_bytes_limit) || !atomic_write(backup,old)) return "Device backup failed.";}
    if(ec || !atomic_write(path,device::overlays_json(next).dump())) return "Device arrangement write failed.";
    return {};
}
}
LayoutStore::LayoutStore(fs::path directory):directory_(std::move(directory)) {
    const bool ready=ready_directory(directory_,true);
    for(const auto& c:catalogs()) {
        auto& state=states_[c.key];
        auto path=directory_/("builtin."+c.key+".layout.json");
        std::error_code ec;
        if(!ready || !regular_or_missing(path)) state.state="invalid";
        else if(fs::exists(path,ec)) {
            std::string text;
            if(!read_bounded(path,text,plugins::arrangement_limit)) state.state="invalid";
            else {
                auto parsed=parse(c,text);
                if(parsed) { if(!is_standard(c,*parsed.overlay)) state.overlay=std::move(parsed.overlay); state.state=state.overlay?"ok":"none"; }
                else state.state=parsed.error=="Catalog version is stale."?"stale":"invalid";
            }
        } else if(ec) state.state="invalid";
        const auto devices_path=directory_/("builtin."+c.key+".devices.json");
        if(ready && fs::exists(devices_path,ec)) {
            std::string text;
            if(!read_bounded(devices_path,text,device::overlay_bytes_limit) ||
               !device::parse_overlays(text,state.devices,[&](const auto& bytes){return bool(parse(c,bytes));}))
                LOGW("layout","Geräte-Anordnungen ungültig; Standard aktiv");
        }
        if(state.state=="stale" || state.state=="invalid") LOGW("layout","Eingebaute Anordnung %s: %s; Standard aktiv",c.key.c_str(),state.state.c_str());
    }
}
LayoutState LayoutStore::get(const std::string& key,const std::string& device) const {
    std::lock_guard lock(mutex_); auto it=states_.find(key);
    if(it==states_.end()) return {};
    auto state=it->second;
    if(auto own=state.devices.find(device);own!=state.devices.end()) {
        auto parsed=parse(*find(key),own->second.dump());
        if(parsed) { state.overlay=std::move(parsed.overlay);state.state="ok"; }
    }
    return state;
}
Json LayoutStore::view(const std::string& key,const std::string& device) const {
    auto c=find(key); if(!c) return {};
    auto state=get(key,device);
    return {{"inherited",!device.empty() && !state.devices.contains(device)},{"state",state.state},{"layout_revision",state.revision},{"overlay",to_json(state.overlay.value_or(standard(*c)))}};
}
std::string LayoutStore::apply(const std::string& key,std::string_view text,const std::string& device) {
    auto c=find(key); if(!c) return "Unknown built-in page.";
    auto parsed=parse(*c,text); if(!parsed) return parsed.error;
    std::lock_guard lock(mutex_);
    if(!device.empty()) {
        if(!device::valid_layout_id(device)) return "Invalid device ID.";
        auto next=states_.at(key).devices;
        next[device]=to_json(*parsed.overlay);
        if(!device::overlay_fits(next)) return "Device overlay limit exceeded.";
        const auto error=write_devices(directory_/("builtin."+key+".devices.json"),next);
        if(!error.empty()) return error;
        states_.at(key).devices=std::move(next);++states_.at(key).revision;return {};
    }
    if(is_standard(*c,*parsed.overlay)) return reset_locked(key);
    auto next=states_.at(key);
    if(next.overlay && to_json(*next.overlay)==to_json(*parsed.overlay)) return {};
    next.overlay=std::move(parsed.overlay); next.state="ok"; ++next.revision;
    const auto bytes=to_json(*next.overlay).dump();
    const auto path=directory_/("builtin."+key+".layout.json"), backup=fs::path(path.wstring()+L".bak");
    if(!ready_directory(directory_,false) || !regular_or_missing(path) || !regular_or_missing(backup)) return "Unsafe arrangement path.";
    std::error_code ec; const bool exists=fs::exists(path,ec); if(ec) return "Arrangement unavailable.";
    if(exists) { std::string old; if(!read_bounded(path,old,plugins::arrangement_limit) || !atomic_write(backup,old)) return "Arrangement backup failed."; }
    if(!atomic_write(path,bytes)) return "Atomic arrangement write failed.";
    states_.at(key)=std::move(next); return {};
}
std::string LayoutStore::reset_locked(const std::string& key) {
    const auto path=directory_/("builtin."+key+".layout.json"), backup=fs::path(path.wstring()+L".bak");
    if(!ready_directory(directory_,false) || !regular_or_missing(path) || !regular_or_missing(backup)) return "Unsafe arrangement path.";
    std::error_code ec; fs::remove(backup,ec); if(ec) return "Arrangement backup removal failed.";
    fs::remove(path,ec); if(ec) return "Arrangement removal failed.";
    auto& state=states_.at(key);
    if(state.overlay || state.state!="none") ++state.revision;
    state.overlay.reset(); state.state="none"; return {};
}
std::string LayoutStore::reset(const std::string& key,const std::string& device) {
    std::lock_guard lock(mutex_); if(!find(key)) return "Unknown built-in page.";
    if(device.empty()) return reset_locked(key);
    if(!device::valid_layout_id(device)) return "Invalid device ID.";
    auto next=states_.at(key).devices;next.erase(device);
    const auto error=write_devices(directory_/("builtin."+key+".devices.json"),next,true);
    if(!error.empty()) return error;
    states_.at(key).devices=std::move(next);++states_.at(key).revision;return {};
}
} // namespace builtin

struct App::RendererSet {
    int width, height;
    render::Renderer discord, friends;
    render::Bf6Renderer bf6;
    render::RssRenderer rss;
    render::StreamRenderer stream;
    render::FootballRenderer football;
    render::SysRenderer system;
    render::HaRenderer ha;
    render::SpotifyRenderer spotify;
    render::AiRenderer ai;
    RendererSet(int w, int h, const ojson& cfg)
        : width(w), height(h), discord(w, h, cfg["display"].value("title", "Discord-Freunde")),
          friends(w, h, cfg["friends"].value("title", "Freunde")),
          bf6(w, h, cfg["bf6"].value("title", "Battlefield 6 · Rangliste")),
          rss(w, h, cfg["rss"].value("title", "Blog-Updates")),
          stream(w, h, cfg["streaming"].value("title", "Neu bei Streaming")),
          football(w,h,cfg["football"].value("title","Fußball")),
          system(w, h, cfg["system"].value("title", "System"), cfg["system"].value("net_unit", "bit")),
          ha(w, h, cfg["homeassistant"].value("title", "Home Assistant")),
          spotify(w, h, cfg["spotify"].value("title", "Spotify")), ai(w,h) {}
};

static bool b(const ojson& j, const char* k, bool def = false) {
    return j.contains(k) && j[k].is_boolean() ? j[k].get<bool>() : def;
}
static std::string s(const ojson& j, const char* k, const char* def = "") {
    return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(def);
}

static int animation_fps(const ojson& cfg) {
    return std::clamp(cfg["display"].value("animation_fps", 60), 5, 60);
}

static void configure_animation_budget(plugins::schedule::Budget& budget, int fps) {
    using namespace plugins::schedule;
    // Serial reveal/cut decisions retain their measured transfer budget.
    if (budget.shape != Shape::fade || budget.steps < 2 || budget.step_seconds <= 0) return;
    const double duration = budget.steps * budget.step_seconds;
    budget.steps = std::clamp(int(std::lround(duration * fps)), 2, 36);
    budget.step_seconds = duration / budget.steps;
}

void App::ViewState::track_ai_animation(const ai::Snapshot& snapshot, const std::string& provider,
                                       double tick, bool transitions) {
    uint64_t fingerprint = 14695981039346656037ULL;
    bool selected = false, active = false;
    const auto byte = [&](uint8_t value) { fingerprint = (fingerprint ^ value) * 1099511628211ULL; };
    const auto text = [&](std::string_view value) { for (const unsigned char value_byte : value) byte(value_byte); byte(255); };
    const auto inspect = [&](const ai::Session& session) {
        if (!provider.empty() && session.provider != provider) return;
        selected = true;
        text(session.provider); text(session.id); text(session.state);
        for (int shift = 0; shift < 64; shift += 8) byte(uint8_t(session.revision >> shift));
        active = active || session.state == "working" || session.state == "waiting";
    };
    for (const auto& session : snapshot.sessions) inspect(session);
    for (const auto& [key, session] : snapshot.representatives) inspect(session);
    if (!selected) fingerprint = 0;
    auto& motion = ai_motion[provider];
    // Removing an older idle row may leave the maximum visible revision unchanged.
    if (motion.first != fingerprint) {
        motion.first = fingerprint;
        motion.second = tick + .7;
    }
    animating = animating || active || (transitions && tick < motion.second);
}

App::App(ojson cfg, std::filesystem::path cfg_path, std::unique_ptr<Output> out, std::optional<std::filesystem::path> preview_dir, bool show_settings_on_start)
    : App(std::move(cfg), std::move(cfg_path), [&out] { std::vector<std::unique_ptr<Output>> v; if (out) v.push_back(std::move(out)); return v; }(),
          std::move(preview_dir), show_settings_on_start) {}

// Ausgänge in Konfigurationsreihenfolge den Einträgen aus display.outputs zuordnen und die Netzwerkausgabe herauslösen.
void App::build_locals(std::vector<std::unique_ptr<Output>> outs) {
    const auto entries = config::outputs(cfg_);
    std::vector<ojson> local_entries;
    for (const auto& e : entries) if (e.value("type", "") != "network") local_entries.push_back(e);
    std::unique_ptr<Output> network;
    std::vector<std::unique_ptr<Output>> locals;
    for (auto& o : outs) {
        if (!o) continue;
        if (!companion_ && dynamic_cast<NetworkDisplay*>(o.get())) { network = std::move(o); companion_ = static_cast<NetworkDisplay*>(network.get()); }
        else locals.push_back(std::move(o));
    }
    const auto make = [&](std::unique_ptr<Output> out, const ojson& entry) {
        auto lo = std::make_unique<LocalOutput>();
        lo->index = locals_.size();
        lo->out = std::move(out);
        if (entry.is_object()) { lo->cfg = entry; lo->id = entry.value("id", ""); lo->type = entry.value("type", ""); }
        // Ohne Eintrag (nur Zeichnen, Tests): Altfelder display.*
        if (lo->type.empty()) lo->type = lo->out ? (lo->out->is_monitor() ? "monitor" : "serial") : s(dp_, "output", "serial");
        if (!lo->out && !entry.is_object() && config::has_network_output(cfg_) && !config::has_local_output(cfg_)) lo->type = "network";
        if (lo->out) lo->size = lo->out->size();
        else {
            const std::string orientation = lo->cfg.value("orientation", s(dp_, "orientation", "landscape"));
            lo->size = orientation.find("landscape") != std::string::npos ? std::make_pair(480, 320) : std::make_pair(320, 480);
        }
        lo->ok = lo->out == nullptr;
        lo->view.switched = lo->last_full = mono();
        if (lo->out && !lo->out->is_monitor() && lo->out.get() != (Output*)companion_) {
            auto* raw = lo.get();
            lo->pump = std::make_unique<FramePump>([this, raw](const FramePump::Job& job) { transfer(*raw, job); });
        }
        locals_.push_back(std::move(lo));
    };
    if (network && locals.empty()) {
        // Alter Einzelausgang "network": die Companion-Ausgabe ist zugleich der Primärausgang
        network_only_ = true;
        make(std::move(network), ojson());
        locals_.front()->type = "network";
        if (!entries.empty() && entries.front().value("type", "") == "network") { locals_.front()->cfg = entries.front(); locals_.front()->id = entries.front().value("id", ""); }
    } else {
        if (locals.empty()) make(nullptr, local_entries.empty() ? ojson() : local_entries.front());
        else for (size_t i = 0; i < locals.size(); ++i) make(std::move(locals[i]), i < local_entries.size() ? local_entries[i] : ojson());
        if (network) companion_output_ = std::unique_ptr<NetworkDisplay>(static_cast<NetworkDisplay*>(network.release()));
    }
}

App::App(ojson cfg, std::filesystem::path cfg_path, std::vector<std::unique_ptr<Output>> outs, std::optional<std::filesystem::path> preview_dir, bool show_settings_on_start)
    : cfg_(std::move(cfg)), cfg_path_(std::move(cfg_path)), preview_dir_(std::move(preview_dir)), show_settings_on_start_(show_settings_on_start) {
    dp_ = cfg_["display"];
    game_targets_ = config::target_displays(cfg_);
    const bool no_outputs = outs.empty();
    build_locals(std::move(outs));
    companion_view_.switched = mono();
    // Companion-App: entweder der Ausgang selbst (nur Netzwerkausgabe) oder zusätzlich zu den lokalen Ausgängen
    if (companion_output_) companion_ = companion_output_.get();
    if (!companion_ && !preview_dir_ && (no_outputs ? b(cfg_["companion"], "enabled") : (b(cfg_["companion"], "enabled") || config::has_network_output(cfg_)))) {
        auto size = locals_.front()->size;
        companion_output_ = std::make_unique<NetworkDisplay>(cfg_["companion"].value("port", 8777), cfg_["ui"].value("port", 8765),
                                                             cfg_path_.parent_path() / L"companion.json", size.first, size.second);
        companion_ = companion_output_.get();
    }
    // Einzelausgang "network" (auch ohne Gerät: Vorschau/Tests): Seitenliste der Companion-App wie bisher
    if (locals_.front()->type == "network") network_only_ = true;
    // Betriebsart gilt von Anfang an, auch für Geräte, die sich vor der ersten Zeichenrunde verbinden
    was_independent_ = independent();
    if (companion_) companion_->set_independent(true);
    render::apply_theme(dp_);
    const ojson &bf = cfg_["bf6"], &rs = cfg_["rss"], &sy = cfg_["system"], &dc = cfg_["discord"], &fr = cfg_["friends"];
    auto dirty = [this] { mark_dirty(); };
    ai_=std::make_unique<ai::Service>(cfg_path_.parent_path()/L"ai-status");
    if(b(cfg_["ai"],"enabled") && !preview_dir_) {ai_->start(cfg_["ai"].value("port",ai::PORT));ai_->enable_usage(b(cfg_["ai"],"automatic_usage"),b(cfg_["ai"],"codex_real_account"),b(cfg_["ai"],"claude_real_account"));}
    if (b(bf, "enabled") && bf.contains("players") && bf["players"].is_array() && !bf["players"].empty()) {
        bf6_ = std::make_unique<bf6::Bf6Stats>(bf, preview_dir_ ? std::filesystem::path() : cfg_path_.parent_path() / L"cache" / L"bf6.json");
        // Auto-Heilung: gefundene Spieler-ID als "#id" in config.toml nachtragen (Datei neu laden, cfg_ bleibt unverändert)
        if (!preview_dir_)
            bf6_->set_on_heal([this](const std::string& entry, const std::string& healed) {
                try {
                    std::lock_guard lk(cfg_mu_);
                    ojson disk = config::load(cfg_path_);
                    if (!disk.contains("bf6") || !disk["bf6"].contains("players") || !disk["bf6"]["players"].is_array()) return;
                    bool changed = false;
                    for (auto& e : disk["bf6"]["players"])
                        if (e.is_string() && e.get<std::string>() == entry) { e = healed; changed = true; }
                    if (changed) config::save(cfg_path_, disk);
                } catch (const std::exception& ex) {
                    LOGD("bf6", "BF6: ID nicht gespeichert: %s", ex.what());
                }
            });
    }
    if (b(rs, "enabled") && rs.contains("feeds") && rs["feeds"].is_array() && !rs["feeds"].empty())
        rss_ = std::make_unique<rss::RssFeeds>(rs);
    // Streaming-Neustarts: auch ohne Key anlegen, damit die Seite „Kein Key“ zeigt (Anfragen gibt es erst mit Key)
    if (b(cfg_["streaming"], "enabled") && !preview_dir_)
        streaming_ = std::make_unique<tmdb::TmdbFeed>(cfg_["streaming"], cfg_["ui"].value("language", "de"),
                                                      cfg_path_.parent_path() / L"cache" / L"tmdb-logos");
    auto football_favourites=football::parse_favourites(cfg_["football"].value("favourites",ojson::array()));
    if(b(cfg_["football"],"enabled")&&!preview_dir_&&football_favourites.valid&&!football_favourites.values.empty())
        football_=std::make_unique<football::Feed>(std::move(football_favourites.values));
    if (b(sy,"enabled",true) || b(cfg_["game_mode"],"enabled")) {
        auto settings=sy;if(b(cfg_["game_mode"],"enabled"))settings["ping_target"]=cfg_["game_mode"]["ping_target"];
        sys_=std::make_unique<sysinfo::SysMonitor>(settings);
    }
    if(b(cfg_["game_mode"],"enabled") && !preview_dir_)game_=std::make_unique<game::Runtime>(cfg_path_.parent_path()/L"cache/game-logos",s(cfg_["game_mode"],"additional_games"),s(cfg_["game_mode"],"exclusions"),[this](uint32_t pid){if(sys_)sys_->set_game_pid(pid);mark_dirty();});
    if(game_ && sys_)sys_->set_trace_warm(true);
    // Discord wird gebraucht, wenn seine Seite an ist oder die gemeinsame Freundesliste es einbezieht
    bool want_discord = b(dc, "enabled", true) || (b(fr, "enabled") && b(fr, "include_discord", true));
    if (want_discord && !trim(s(dc, "token")).empty()) discord_ = std::make_unique<discord::DiscordFeed>(dc, dirty);
    if (b(cfg_["homeassistant"], "enabled")) {
        ha_ = std::make_unique<ha::HaClient>(cfg_["homeassistant"], touch_enabled(), dirty);
        if (!ha_->configured()) ha_.reset();
    }
    if (b(cfg_["spotify"], "enabled")) {
        spotify_ = std::make_unique<spotify::SpotifyClient>(cfg_["spotify"], cfg_["ui"].value("port", 8765), touch_enabled(),
                                                            cfg_path_.parent_path() / L"spotify.token", dirty);
        if (!spotify_->configured()) spotify_.reset();
        else if (b(cfg_["spotify"], "amp", true)) meter_ = std::make_unique<audio::LevelMeter>(dirty);
    }
    if (b(fr, "enabled"))
        friends_ = std::make_unique<friends::FriendsHub>(fr, b(fr, "include_discord", true) ? discord_.get() : nullptr, dirty);
    builtin_layouts_=std::make_unique<builtin::LayoutStore>(cfg_path_.parent_path()/L"layouts");
    plugins_ = std::make_unique<plugins::Store>(cfg_path_.parent_path() / L"plugins");
    if (auto result = plugins_->load(); !result) LOGW("plugins", "Plugin-Bibliothek: %s", result.error.c_str());
    plugin_settings_ = std::make_unique<plugins::SettingsStore>(cfg_path_.parent_path() / L"plugin-settings");
    for (const auto& entry : plugins_->entries())
        if (auto result = plugin_settings_->load(entry.manifest); !result)
            LOGW("plugins", "Plugin-Einstellungen: %s", result.error.c_str());
    // Update-Hinweis: nie in einer Testinstanz und nur, wenn in den Einstellungen nicht abgeschaltet
    if (b(cfg_["ui"], "update_check", true) && !test_instance() && !preview_dir_)
        update_ = std::make_unique<update::UpdateChecker>(cfg_path_.parent_path() / L"update-check.json", [this](const update::Release& rel) {
            bool en = i18n::lang() == "en";
            std::lock_guard lk(notify_mu_);
            if (tray_)
                tray_->notify(en ? "New version available" : "Neue Version verfügbar",
                              strprintf(en ? "Version %s is available. Click for details." : "Version %s ist verfügbar. Zum Ansehen klicken.",
                                        rel.version.c_str()));
        });
}

ojson App::update_info() {
    if (distribution::packaged()) return {{"channel", "microsoft-store"}, {"current", VERSION}, {"available", false}};
    return update_ ? ojson::parse(update_->info().dump()) : ojson();
}
bool App::update_check_now() { return update_ && update_->check_now(); }

ojson App::plugin_catalog() {
    ojson catalog = ojson::array();
    if (!plugins_) return catalog;
    for (const auto& entry : plugins_->entries()) {
        ojson hosts = ojson::array();
        for (const auto& source : entry.manifest.sources) hosts.push_back(source.host);
        catalog.push_back({{"id", entry.manifest.id}, {"name", entry.manifest.name},
                           {"version", entry.manifest.version}, {"description", entry.manifest.description},
                           {"enabled", entry.enabled}, {"network_required", !entry.manifest.sources.empty()},
                           {"source_hosts", hosts}});
    }
    return catalog;
}

bool App::plugin_import(std::string_view manifest, std::string& error, bool force_disabled) {
    if (!plugins_) { error = "Plugin-Bibliothek nicht verfügbar"; return false; }
    auto parsed = plugins::parse_manifest(manifest);
    if (!parsed) { error = parsed.error; return false; }
    // Fingerprint of the installed version (if any) before the update replaces it.
    const auto previous = plugins_->find(parsed.manifest->id);
    auto result = plugins_->import_manifest(manifest, force_disabled);
    if (!result) { error = result.error; return false; }
    if (plugin_settings_) {
        // Stored credentials were entered for the old hosts/URLs/headers. If those change (or no
        // installed version is known), discard them so an update cannot redirect them to new hosts.
        if (!previous || plugins::source_fingerprint(previous->manifest) != plugins::source_fingerprint(*parsed.manifest)) {
            auto discarded = plugin_settings_->discard_secrets(parsed.manifest->id);
            if (!discarded) {
                error = "Plugin importiert, aber gespeicherte Zugangsdaten konnten nicht verworfen werden: " + discarded.error;
                LOGW("plugins", "%s", error.c_str());
                ++plugin_settings_revision_;
                mark_dirty();
                return false;
            }
        }
        auto settings = plugin_settings_->load(*parsed.manifest);
        if (!settings) {
            error = "Plugin importiert, aber Einstellungen konnten nicht sicher geladen werden: " + settings.error;
            LOGW("plugins", "%s", error.c_str());
            mark_dirty();
            return false;
        }
        ++plugin_settings_revision_;
    }
    mark_dirty();
    return true;
}

bool App::plugin_set_enabled(const std::string& id, bool enabled, std::string& error) {
    if (!plugins_) { error = "Plugin-Bibliothek nicht verfügbar"; return false; }
    if (enabled) {
        auto entry = plugins_->find(id);
        if (!entry) { error = "Plugin nicht installiert"; return false; }
        if (!entry->manifest.sources.empty() && plugin_settings_) {
            auto values = plugin_settings_->runtime_values(entry->manifest);
            if (!values) { error = "Erforderliche Plugin-Einstellungen fehlen"; return false; }
        }
    }
    auto result = plugins_->set_enabled(id, enabled);
    if (!result) { error = result.error; return false; }
    mark_dirty();
    return true;
}

bool App::plugin_set_host_consent(const std::string& id, const std::string& host, bool allowed, std::string& error) {
    if (!plugins_) { error = "Plugin-Bibliothek nicht verfügbar"; return false; }
    auto result = plugins_->set_host_consent(id, host, allowed);
    if (!result) { error = result.error; return false; }
    mark_dirty();
    return true;
}

bool App::plugin_set_link_consent(const std::string& id, bool allowed, std::string& error) {
    if(!plugins_) {error="Plugin store unavailable";return false;}
    auto result=plugins_->set_link_consent(id,allowed);
    if(!result) {error=result.error;return false;}
    mark_dirty();return true;
}
ojson App::plugin_settings_view(const std::string& id) {
    auto entry = plugins_ ? plugins_->find(id) : std::nullopt;
    if (!entry || !plugin_settings_) return ojson::object();
    return ojson::parse(plugin_settings_->public_view(entry->manifest).dump());
}

bool App::plugin_save_settings(const std::string& id, const ojson& patch, std::string& error) {
    auto entry = plugins_ ? plugins_->find(id) : std::nullopt;
    if (!entry || !plugin_settings_) { error = "Plugin nicht verfügbar"; return false; }
    auto result = plugin_settings_->save(entry->manifest, plugins::Json::parse(patch.dump()));
    if (!result) { error = result.error; return false; }
    ++plugin_settings_revision_;
    mark_dirty();
    return true;
}

bool App::plugin_remove(const std::string& id, std::string& error) {
    if (!plugins_) { error = "Plugin-Bibliothek nicht verfügbar"; return false; }
    if (!plugins_->find(id)) { error = "Plugin nicht installiert"; return false; }
    if (plugin_settings_) {
        auto settings = plugin_settings_->remove(id);
        if (!settings) { error = settings.error; return false; }
        ++plugin_settings_revision_;
    }
    auto result = plugins_->remove(id);
    if (!result) { error = result.error; return false; }
    mark_dirty();
    return true;
}

std::optional<Image> App::plugin_preview(std::string_view manifest, std::string& error) {
    return plugin_preview(manifest, error, size());
}
std::optional<Image> App::plugin_preview(std::string_view manifest, std::string& error, std::pair<int,int> dimensions, bool fixed_sample_clock) {
    error.clear();
    if (dimensions.first <= 0 || dimensions.second <= 0 || dimensions.first > 4096 || dimensions.second > 4096) {
        error = "Invalid preview size."; return std::nullopt;
    }
    auto result = plugins::parse_manifest(manifest);
    if (!result) { error = result.error; return std::nullopt; }
    plugins::RenderContext context;
    context.sources = plugins::sample_data(*result.manifest);
    context.time = clock_hhmm();
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    char date[32] = {};
    std::strftime(date, sizeof date, "%Y-%m-%d", &local);
    context.date = date;
    // Nur der Editor wählt reproduzierbare Beispiele; bestehende Vorschauaufrufe bleiben unverändert.
    if(fixed_sample_clock) { context.time="12:34"; context.date="2026-01-01"; }
    auto page = plugins::render_page(*result.manifest, context);
    std::lock_guard draw_lock(render::mutex());
    render::apply_theme(dp_);
    auto [width, height] = dimensions;
    return plugins::draw_page(page, width, height, true);
}

nlohmann::json App::builtin_layout_get(const std::string& key,const std::string& device) { return builtin_layouts_->view(key,device); }
void App::builtin_layout_apply(const std::string& key,const nlohmann::json& overlay,const std::string& device) {
    const auto c=builtin::find(key);
    if(!c || !c->enabled) throw std::runtime_error("Built-in page is not enabled for editing.");
    auto error=builtin_layouts_->apply(key,overlay.dump(),device); if(!error.empty()) throw std::runtime_error(error);
    mark_dirty();
}
void App::builtin_layout_reset(const std::string& key,const std::string& device) {
    const auto c=builtin::find(key);
    if(!c || !c->enabled) throw std::runtime_error("Built-in page is not enabled for editing.");
    auto error=builtin_layouts_->reset(key,device); if(!error.empty()) throw std::runtime_error(error);
    mark_dirty();
}
std::optional<Image> App::page_preview(const std::string& key,const nlohmann::json& overlay,
                                     std::pair<int,int> dimensions,std::string& error) {
    error.clear(); const auto c=builtin::find(key);
    if(!c) { error="Unknown built-in page."; return {}; }
    auto parsed=builtin::parse(*c,overlay.dump()); if(!parsed) {error=parsed.error;return {};}
    if(!c->enabled && !builtin::is_standard(*c,*parsed.overlay)) {error="Built-in arranged renderer is not enabled yet.";return {};}
    const auto [width,height]=dimensions;
    if(width<1 || height<1 || width>4096 || height>4096) {error="Invalid preview size.";return {};}
    std::lock_guard lock(render::mutex()); render::apply_theme(dp_);
    // Dieselben Renderer und fest eingefrorenen Daten wie im Built-in-Baseline-Test.
    RendererSet rs(width,height,cfg_); using namespace render::samples;
    if(key=="ai") {ai::Model sample;return rs.ai.render_arranged(sample.snapshot(CLOCK),*parsed.overlay,0,CLOCK).image;}
    if(key=="rss") return rs.rss.render_arranged(posts(i18n::lang()),CLOCK,*parsed.overlay,0,CLOCK).image;
    if(key=="streaming") {auto logos=stream_logos();return rs.stream.render_arranged(tmdb::State::Ok,stream(),CLOCK,*parsed.overlay,0,CLOCK,&logos).image;}
    if(key=="football") return rs.football.render_arranged(render::samples::football(),*parsed.overlay,render::samples::CLOCK).image;
    if(key=="bf6") return rs.bf6.render_arranged(players(),CLOCK,*parsed.overlay,0,CLOCK).image;
    if(key=="friends") return rs.friends.render_friends_arranged(render::samples::friends(),true,"",*parsed.overlay,0,CLOCK).image;
    if(key=="discord") return rs.discord.render_friends_arranged(render::samples::friends(),true,"",*parsed.overlay,0,CLOCK).image;
    if(key=="system") return rs.system.render_arranged(system(),*parsed.overlay,CLOCK).image;
    if(key=="spotify") {
        // Eingefrorene Beispielpegel statt Zugriff auf Audiohardware in der Editorvorschau.
        const std::vector<float> levels={.05f,.35f,.55f,.8f,.65f,.9f,1.f,.7f,.5f,.75f,.85f,.6f,.45f,.25f,.15f};
        return rs.spotify.render_arranged(render::samples::spotify(),*parsed.overlay,1000,&levels,1,true,CLOCK).image;
    }
    error="Unknown built-in page.";return {};
}

std::vector<custom::Tile> App::custom_palette() {
    std::vector<custom::Tile> result;
    for(const auto& c:builtin::catalogs()) for(const auto& b:c.blocks) {
        custom::Tile tile;tile.source=c.key;tile.block=b.id;tile.zone={"tile",0,0,1,1};result.push_back(tile);
    }
    for(const auto& entry:cfg_["homeassistant"]["entities"]) if(entry.is_string()) {
        if(auto spec=ha::parse_spec(entry.get<std::string>())) {
            custom::Tile tile;tile.source="homeassistant";tile.block=spec->id;tile.zone={"tile",0,0,1,1};result.push_back(tile);
        }
    }
    if(plugins_) for(const auto& entry:plugins_->entries()) if(entry.enabled && entry.manifest.schema_version==2)
        for(const auto& widget:entry.manifest.widgets) {
            if(result.size()>=256) return result;
            custom::Tile tile;tile.source="plugin:"+entry.manifest.id;tile.block=widget.id;tile.zone={"tile",0,0,1,1};result.push_back(tile);
        }
    return result;
}
std::optional<Image> App::custom_preview(const custom::View& view,const std::string& device,std::pair<int,int> dimensions) {
    auto [width,height]=dimensions;
    if(width<1 || height<1 || width>4096 || height>4096 || !custom::parse(custom::to_json(view).dump())) return {};
    std::lock_guard lock(render::mutex());render::apply_theme(dp_);
    RendererSet rs(width,height,cfg_);using namespace render::samples;
    return custom::draw(view,device,width,height,[&](const custom::Tile& tile,const custom::Layout& layout,int w,int h)->std::optional<Image> {
        if(tile.source=="system" && game::metric_tile(tile.block)) {
            auto snap=system();snap.fps=120;snap.frametime_ms=8.33;snap.fps_low=90;snap.gpu_mhz=2400;snap.gpu_watts=180;snap.ping_ms=12;snap.jitter_ms=1;snap.cpu_cores={24,50,80,12};snap.frametime_hist.clear();snap.fps_hist.clear();for(int i=0;i<60;++i){snap.frametime_hist.push_back(8+(i%7)*.6);snap.fps_hist.push_back(120-(i%7)*3);}
            if(!custom::visible(tile,game::metric_values(snap,"Example Game",3600)))return {};
            return game::draw_metric(tile,layout,w,h,snap,"Example Game",3600);
        }
        if(tile.source=="ai") {
            auto overlay=custom::single_builtin(tile,layout);const auto snap=render::samples::ai_status();
            if(!overlay || !custom::visible(tile,ai::tile_values(snap,CLOCK))) return {};
            return rs.ai.render_arranged(snap,*overlay,0,CLOCK).image;
        }
        if(tile.source=="homeassistant") {
            HaEntity entity{tile.block,"Beispiel / Sample","21.5","°C",false,false,true};
            const float scale=render::scale_for(w,h);
            auto plan=plugins::zones::plan({8,36,std::round(w/scale)-16,std::round(h/scale)-54},custom::tile_layout(tile,layout),{},6);
            if(!custom::visible(tile,{{"state",entity.state},{"available",true},{"on",false}}) || plan.zones.empty()) return {};
            return rs.ha.render_entity(entity,plan.zones[0].area,tile.density);
        }
        if(tile.source.starts_with("plugin:")) {
            auto entry=plugins_?plugins_->find(tile.source.substr(7)):std::nullopt;
            if(!entry || !entry->enabled) return {};
            auto manifest=entry->effective(device);plugins::RenderContext context;context.time="12:34";context.date="2026-11-07";
            for(const auto& source:manifest.sources) context.sources[source.id]=source.sample;
            for(const auto& setting:manifest.settings) if(setting.type!="secret") context.settings[setting.key]=setting.default_value;
            return custom::draw_plugin(tile,layout,std::move(manifest),context,w,h);
        }
        auto overlay=custom::single_builtin(tile,layout);if(!overlay) return {};
        plugins::Json data={{"ready",true}};
        if(tile.source=="system") {
            const auto snapshot=system();data=plugins::Json::object();
            auto add=[&](const char* key,const auto& value){if(value)data[key]=*value;};
            add("cpu_pct",snapshot.cpu_pct);add("gpu_pct",snapshot.gpu_pct);add("ram_pct",snapshot.ram_pct);
            add("disk_pct",snapshot.disk_pct);add("net_down",snapshot.net_down);add("net_up",snapshot.net_up);
        }
        if(tile.source=="rss") data["count"]=posts(i18n::lang()).size();
        if(tile.source=="streaming") data["count"]=stream().size();
        if(tile.source=="football") data["count"]=render::samples::football().matches.size();
        if(tile.source=="bf6") data["count"]=players().size();
        if(tile.source=="friends" || tile.source=="discord") data["count"]=render::samples::friends().size();
        if(tile.source=="spotify") {auto snap=render::samples::spotify();data={{"playing",snap.playing},{"title",snap.title},{"artist",snap.artist}};}
        if(!custom::visible(tile,data)) return {};
        if(tile.source=="system") return rs.system.render_arranged(system(),*overlay,CLOCK).image;
        if(tile.source=="rss") return rs.rss.render_arranged(posts(i18n::lang()),CLOCK,*overlay,0,CLOCK).image;
        if(tile.source=="streaming") {auto logos=stream_logos();return rs.stream.render_arranged(tmdb::State::Ok,stream(),CLOCK,*overlay,0,CLOCK,&logos).image;}
        if(tile.source=="football") return rs.football.render_arranged(render::samples::football(),*overlay,render::samples::CLOCK).image;
        if(tile.source=="bf6") return rs.bf6.render_arranged(players(),CLOCK,*overlay,0,CLOCK).image;
        if(tile.source=="friends") return rs.friends.render_friends_arranged(render::samples::friends(),true,"",*overlay,0,CLOCK).image;
        if(tile.source=="discord") return rs.discord.render_friends_arranged(render::samples::friends(),true,"",*overlay,0,CLOCK).image;
        if(tile.source=="spotify") {const std::vector<float> levels={.2f,.4f,.8f,.6f,.9f,.5f};return rs.spotify.render_arranged(render::samples::spotify(),*overlay,1000,&levels,1,true,CLOCK).image;}
        return {};
    });
}

bool App::touch_enabled() const {
    // Schalter brauchen Touch: nur bei Ausgabe auf einen Bildschirm, mit eingeschaltetem Touch und erkanntem Touchscreen
    // Die Companion-App meldet Tipps immer (Touchscreen des Handys/Tablets)
    if (companion_) return true;
    const bool monitor_touch = std::any_of(locals_.begin(), locals_.end(), [&](const auto& lo) { return lo->type == "monitor" && touch_on(*lo); });
    return monitor_touch && touch_info().value("available", false);
}

App::~App() {
    deck_runner_.reset();
    stop_pumps();   // their workers use App state; stop them before anything else goes away
    { std::lock_guard lock(stop_threads_mu_); stop_threads_.clear(); }
    if (update_) update_->stop();
    if (ha_) ha_->stop();
    if (meter_) meter_->stop();
    if (spotify_) spotify_->stop();
    if (friends_) friends_->stop();
    if (discord_) discord_->stop();
    if (bf6_) bf6_->stop();
    if (rss_) rss_->stop();
    if (streaming_) streaming_->stop();
    if (football_) football_->stop();
    if (game_) game_->stop();
    if (sys_) sys_->stop();
}

App::RendererSet& App::renderers_for(int w, int h) {
    // Zeichner je Kachelgröße (eine Kachel = ganzes Display, bei breiten Leisten mehrere nebeneinander)
    auto& p = sets_[{w, h}];
    if (!p) p = std::make_unique<RendererSet>(w, h, cfg_);
    return *p;
}

void App::mark_dirty() {
    {
        std::lock_guard lk(mu_);
        dirty_ = true;
    }
    cv_.notify_all();
}

void App::step_page(int delta, bool companion) {
    if (companion && companion_) {
        if(!independent()) (companion_output_?companion_view_:primary_view()).step+=delta;
        else {std::lock_guard lk(dev_mu_);for (auto& [id, d] : devices_) d->view.step += delta;}
    } else {
        (companion && companion_output_ ? companion_view_.step : primary_view().step) += delta;
    }
    mark_dirty();
}

void App::step_local(size_t index, int delta) {
    if (index >= locals_.size()) return;
    // Synchron: alle lokalen Ausgänge zeigen die Seite des ersten
    (sync_locals() ? primary_view() : locals_[index]->view).step += delta;
    mark_dirty();
}

// Alle Übertragungs-Worker gleichzeitig anhalten (ein hängendes Verbinden wartet sonst Ausgang für Ausgang).
void App::stop_pumps() {
    // Zuerst laufende Verbindungsversuche abbrechen (serielles open/connect schläft sonst bis ~35 s), dann die Worker anhalten
    for (auto& lo : locals_) if (lo->out) lo->out->request_stop();
    for (auto& lo : locals_) if (lo->pump) lo->pump->request_stop();
    for (auto& lo : locals_) lo->pump.reset();
}

bool App::sync_locals() const { return b(dp_, "sync", true); }

bool App::touch_on(const LocalOutput& lo) const {
    // Eintrag aus display.outputs; ohne Eintrag (nur Zeichnen) die Altfelder
    return lo.cfg.is_object() && lo.cfg.contains("touch") ? b(lo.cfg, "touch", true) : b(dp_, "touch", true);
}

Output* App::output_of(const ViewState* view) const {
    for (const auto& lo : locals_) if (&lo->view == view) return lo->out.get();
    return locals_.front()->out.get();
}

void App::request_stop(double delay) {
    if (delay <= 0) { stop_ = true; cv_.notify_all(); return; }
    std::lock_guard lock(stop_threads_mu_);
    stop_threads_.emplace_back([this, delay] {
        Sleep(static_cast<DWORD>(delay * 1000));
        stop_ = true;
        cv_.notify_all();
    });
}

void App::request_restart(double delay) {
    restart_ = true;
    request_stop(delay);
}

ojson App::cfg() {
    // cfg_ bleibt während der Laufzeit unverändert (Änderungen führen zum Neustart); nur setup_done kommt dazu
    ojson c = cfg_;
    if (setup_done_) c["ui"]["setup_done"] = true;
    return c;
}

void App::set_setup_done() {
    std::lock_guard lk(cfg_mu_);
    setup_done_ = true;
    config::save(cfg_path_, cfg());
}

bool App::discord_ready() { return discord_ && discord_->ready(); }

ojson App::member_list() { return discord_ ? discord_->member_list() : ojson::array(); }

std::optional<std::string> App::discord_status() {
    if (!discord_) return std::nullopt;
    return discord_->status();
}

ojson App::friend_accounts() {
    ojson accounts = friends_ ? friends_->all_accounts() : ojson::array();
    const ojson& fr = cfg_["friends"];
    std::vector<std::string> links;
    if (fr.contains("links") && fr["links"].is_array())
        for (auto& l : fr["links"])
            if (l.is_string()) links.push_back(l.get<std::string>());
    return {{"accounts", accounts}, {"suggestions", friends::suggest_links(accounts, links, b(fr, "auto_merge", true))}};
}

std::vector<std::string> App::active_pages(bool companion, const std::vector<std::string>* pages_override) {
    // Die reine Discord-Seite entfällt, solange die gemeinsame Freundesliste Discord schon enthält
    // (sonst stünden dieselben Leute auf zwei Seiten).
    const ojson& fr = cfg_["friends"];
    bool discord_page = b(cfg_["discord"], "enabled", true) && !(friends_ && b(fr, "include_discord", true));
    std::map<std::string, bool> have = {{"ai", b(cfg_["ai"],"enabled")}, {"system", sys_ != nullptr},
                                        {"discord", discord_page && discord_ != nullptr},
                                        {"friends", friends_ != nullptr},
                                        {"bf6", bf6_ != nullptr},
                                        {"rss", rss_ != nullptr},
                                        {"streaming", streaming_ != nullptr},
                                        {"football", football_ != nullptr},
                                        {"homeassistant", ha_ != nullptr}, {"spotify", spotify_ != nullptr}};
    std::vector<std::string> out;
    const bool network = network_only_;
    const ojson own = pages_override ? ojson(*pages_override) : ojson();   // eigene Liste eines Geräts ersetzt companion.pages
    const auto& selected = (companion || network) ? (pages_override ? own : cfg_["companion"]["pages"]) : dp_["visible_pages"];
    const auto& order = (companion || network) ? selected : dp_["pages"];
    auto chosen = [&](const std::string& key) {
        return std::find_if(selected.begin(), selected.end(), [&](const ojson& v) { return v.is_string() && v.get<std::string>() == key; }) != selected.end();
    };
    // Validated declarative plugins appear as pages. Live data remains absent until
    // every source has a current host grant and the worker has fetched it.
    std::vector<std::string> plugin_keys;
    if (plugins_) for (const auto& entry : plugins_->entries())
        if (entry.enabled) plugin_keys.push_back("plugin:" + entry.manifest.id);
    std::vector<std::string> listed;
    for (auto& p : order) {
        if (!p.is_string()) continue;
        const std::string key = p.get<std::string>();
        const bool is_plugin = key.rfind("plugin:", 0) == 0;
        if (key.starts_with("deck:")) {
            if (!deck_available() || !deck::cached_deck(deck_directory(),key.substr(5))) continue;
        } else if (key.starts_with("custom:")) {
            if (!custom::cached_view(cfg_path_.parent_path()/L"views",key.substr(7))) continue;
        } else if (is_plugin ? std::find(plugin_keys.begin(), plugin_keys.end(), key) == plugin_keys.end() : !have[key]) continue;
        if (is_plugin) listed.push_back(key);
        if (chosen(key)) out.push_back(key);
    }
    // Plugins, die in der Reihenfolge noch nicht vorkommen (frisch aktiviert), erscheinen hinten.
    // Eine eigene Geräteliste ist dagegen verbindlich: was dort fehlt, wird auf dem Gerät nicht gezeigt.
    if (!pages_override) for (const auto& key : plugin_keys)
        if (std::find(listed.begin(), listed.end(), key) == listed.end()) out.push_back(key);
    if(!pages_override) for(const auto& view:*custom::cached_views(cfg_path_.parent_path()/L"views")) {
        auto key="custom:"+view.id;
        if(std::none_of(order.begin(),order.end(),[&](const auto& p){return p==key;})) out.push_back(key);
    }
    if(!pages_override && deck_available()) for(const auto& item:*deck::cached_decks(deck_directory())) {
        auto key="deck:"+item.id;
        if(std::none_of(order.begin(),order.end(),[&](const auto& p){return p==key;})) out.push_back(key);
    }
    // Reserved on every output, including device overrides and implicit custom pages.
    // page_list() also uses this list to grant navigation/tap destinations.
    if(b(cfg_["game_mode"],"enabled")) {
        const auto reserved=s(cfg_["game_mode"],"view");
        std::erase(out,reserved);
    }
    return out;
}

bool App::deck_available() const {
    // Nur wenn jemand tippen kann: Touch-Bildschirm am PC oder eine verbundene Companion-App.
    if (companion_ && !companion_->client_ids().empty()) return true;
    const int digitizer = GetSystemMetrics(SM_DIGITIZER);
    return std::any_of(locals_.begin(), locals_.end(), [&](const auto& lo) { return lo->out && lo->out->is_monitor() && touch_on(*lo); }) &&
           (digitizer & (NID_INTEGRATED_TOUCH | NID_EXTERNAL_TOUCH));
}

void App::deck_tapped(const std::string& view, const std::string& deck_id, const deck::Key& key) {
    const bool navigation = key.action.type == deck::Type::folder || key.action.type == deck::Type::back;
    if (!navigation && !deck::may_run(deck::tap_origin(), deck::allowed_devices(deck_directory()))) {
        LOGI("deck", "Taste ignoriert: Gerät darf keine Aktionen auslösen");
        return;
    }
    const double now = mono();
    if (deck_session_.press(view, deck_id, key, now) == deck::Press::run && deck_runner_ && deck_runner_->run(key) &&
        key.action.type == deck::Type::macro) {
        double seconds = 1;   // Dauer ist durch die Pausen bestimmt
        for (const auto& step : key.steps) seconds += step.wait_ms / 1000.0;
        deck_session_.start_progress(view, deck_id, key.slot, now, seconds);
    }
    mark_dirty();
}

ojson App::connections() {
    // Dauerhafter Verbindungsstatus für Discord, Steam und Xbox (Einstellungsseite).
    // state: ok = verbunden · bad = Fehler · idle = Zugang gespeichert, aber nicht in Benutzung · off = nicht eingerichtet
    const ojson &dc = cfg_["discord"], &fr = cfg_["friends"];
    ojson out = ojson::object();
    if (discord_) {
        std::string st = discord_->status();
        if (st.empty())
            out["discord"] = {{"state", "ok"}, {"name", discord_->bot_name()},
                              {"detail", std::to_string(discord_->server_count()) + " Server"}, {"live", true}};
        else  // "Verbinde …" ist kein Fehler, alles andere schon
            out["discord"] = {{"state", st.rfind("Verbinde", 0) == 0 ? "idle" : "bad"}, {"error", st}};
    } else {
        out["discord"] = {{"state", !s(dc, "token").empty() ? "idle" : "off"}};
    }
    {
        const ojson& hc = cfg_["homeassistant"];
        bool set = !s(hc, "url").empty() && !s(hc, "token").empty();
        ojson info = ha_ ? ha_->info() : ojson();
        if (info.is_object() && b(info, "ok"))
            out["homeassistant"] = {{"state", "ok"}, {"detail", std::to_string(info.value("count", 0)) + " Entitäten"}, {"at", info["at"]}};
        else if (info.is_object() && !s(info, "error").empty())
            out["homeassistant"] = {{"state", "bad"}, {"error", s(info, "error")}, {"at", info.contains("at") ? info["at"] : ojson()}};
        else
            out["homeassistant"] = {{"state", set ? "idle" : "off"}};
    }
    {
        const ojson& sc = cfg_["spotify"];
        bool set = !s(sc, "client_id").empty();
        ojson info = spotify_ ? spotify_->info() : ojson();
        if (info.is_object() && b(info, "ok")) out["spotify"] = {{"state", "ok"}};
        else if (info.is_object() && !s(info, "error").empty()) out["spotify"] = {{"state", "bad"}, {"error", s(info, "error")}};
        else if (info.is_object() && b(info, "logged_in")) out["spotify"] = {{"state", "idle"}};
        else out["spotify"] = {{"state", set ? "idle" : "off"}};
    }
    for (auto plat : {"steam", "xbox", "psn"}) {
        bool key_set = std::string(plat) == "steam" ? !s(fr, "steam_api_key").empty() && !s(fr, "steam_id").empty()
                       : std::string(plat) == "psn" ? !s(fr, "psn_npsso").empty()
                                                    : !s(fr, "xbox_api_key").empty();
        ojson info = friends_ ? friends_->info(plat) : ojson();
        if (info.is_object()) {
            out[plat] = {{"state", b(info, "ok") ? "ok" : "bad"}, {"name", s(info, "name")},
                         {"detail", strprintf("%d Freunde, %d online", info.value("count", 0), info.value("online", 0))},
                         {"at", info.contains("at") ? info["at"] : ojson()}, {"error", s(info, "error")}};
        } else {
            out[plat] = {{"state", key_set ? "idle" : "off"}};
        }
    }
    return out;
}

std::pair<int, int> App::size() const {
    std::lock_guard lk(mu_);
    const auto& first = *locals_.front();
    return first.frame ? std::make_pair(first.frame->w, first.frame->h) : first.size;
}

std::optional<Image> App::last_frame(bool companion) {
    // The shared Companion view (main or secondary output) and the first device both publish into the
    // Companion preview. Since page transitions animate the shared view for a moment, it could overwrite
    // the device frame. The Companion preview follows the first connected device, as render_devices intends.
    if (companion && companion_ && (companion_output_ || primary().out.get() == companion_)) {
        const auto ids = companion_->client_ids();
        if (!ids.empty()) {
            std::lock_guard dl(dev_mu_);
            if (auto it = devices_.find(ids.front()); it != devices_.end() && it->second && !it->second->frame.empty())
                return it->second->frame;
        }
    }
    std::lock_guard lk(mu_);
    return companion && companion_output_ ? companion_frame_ : primary().frame;
}

std::optional<Image> App::device_frame(const std::string& device_id) {
    if (auto* nd = companion())
        if (auto f = nd->frame_for(device_id)) return f;
    return last_frame(true);
}

ojson App::page_navigation(bool companion) {
    std::lock_guard lk(mu_);
    return companion && companion_output_ ? companion_navigation_ : primary().navigation;
}

bool App::display_ok() {
    std::lock_guard lk(mu_);
    return primary().ok;
}

std::string App::display_error() {
    std::lock_guard lk(mu_);
    return primary().error;
}

ojson App::output_status() {
    ojson list = ojson::array();
    for (const auto& lo : locals_) {
        ojson e = {{"index", lo->index}, {"id", lo->id}, {"type", lo->type}, {"layout_id", layout_id_of(*lo)},
                   {"name", lo->out ? lo->out->layout_name() : std::string()}, {"width", lo->size.first}, {"height", lo->size.second}};
        std::lock_guard lk(mu_);
        e["ok"] = lo->ok;
        e["error"] = lo->error;
        e["navigation"] = lo->navigation;   // {index,total,visible,current,can_step} dieses Ausgangs
        list.push_back(std::move(e));
    }
    return list;
}

std::optional<Image> App::local_frame(size_t index) {
    if (index >= locals_.size()) return std::nullopt;
    std::lock_guard lk(mu_);
    return locals_[index]->frame;
}

void App::system_theme_changed() {
    const std::string key = s(dp_, "theme", "hell");
    if (key != "windows" && key.rfind("custom:", 0) != 0) return;
    {
        std::lock_guard rl(render::mutex());
        render::apply_theme(dp_);
    }
    mark_dirty();
}

std::optional<Image> App::preview_theme(const ojson& override) {
    // Aktuelles Bild mit anderen Farben zeichnen, ohne sie zu übernehmen (unter der Zeichensperre, die Anzeige kann
    // also nicht dazwischen mit den Vorschaufarben zeichnen)
    std::function<Image()> redraw;
    {
        std::lock_guard lk(mu_);
        redraw = redraw_;
    }
    if (!redraw) return std::nullopt;
    std::lock_guard rl(render::mutex());
    ojson dp = dp_;
    for (auto& [k, v] : override.items()) dp[k] = v;
    render::apply_theme(dp);
    std::optional<Image> img;
    try {
        img = redraw();
    } catch (const std::exception& e) {
        LOGW("app", "Vorschau: %s", e.what());
    }
    render::apply_theme(dp_);
    return img;
}

std::string App::friends_message() {
    // Hinweis für die Freunde-Seite, solange keine Daten da sind oder etwas nicht klappt
    const ojson& fr = cfg_["friends"];
    std::vector<std::string> problems;
    if (std::string st = friends_->status(); !st.empty()) problems.push_back(st);
    bool inc = b(fr, "include_discord", true);
    if (discord_ && inc)
        if (std::string ds = discord_->status(); !ds.empty()) problems.push_back(ds);
    bool has_source = (discord_ && inc) || !s(fr, "steam_api_key").empty() || !s(fr, "xbox_api_key").empty() || !s(fr, "psn_npsso").empty();
    if (!has_source) return "Noch keine Konten verbunden – bitte in den Einstellungen einrichten";
    return join(problems, " · ");
}

// Discord-Seite ohne Freundesliste: individuelle Anzeigenamen (Einstellung friends.aliases) ebenfalls anwenden
static std::vector<Friend> with_aliases(std::vector<Friend> list, const ojson& cfg) {
    if (cfg.contains("friends")) friends::apply_aliases(list, friends::aliases_from_config(cfg["friends"]));
    return list;
}

std::vector<App::PageEntry> App::page_list(const std::vector<Friend>& friends, const std::vector<Friend>& people, RendererSet& r, bool companion,
                                           const std::vector<std::string>* pages_override, ViewState* view, double tick, bool phone, const std::string& device, const std::string& forced_custom) {
    // [(Name, Seitenanzahl, Zeichenfunktion(seite, zeichner))] in der eingestellten Reihenfolge
    std::vector<PageEntry> out;
    Output* const vout = output_of(view);   // the local output this view belongs to (transfer budget of animated plugin zones)
    for (auto& key : (forced_custom.empty()?active_pages(companion,pages_override):std::vector<std::string>{forced_custom})) {
        if(key=="ai") {
            auto snapshot=ai_->model().snapshot(std::time(nullptr));
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            out.push_back({key,1,[this,snapshot,arrangement,view](int,RendererSet& rs){
                if (view && on_display_thread()) view->track_ai_animation(snapshot, "", mono(), true);
                return arrangement ? rs.ai.render_arranged(snapshot,*arrangement,mono(),std::time(nullptr)).image
                                   : rs.ai.render(snapshot,mono(),std::time(nullptr));
            }});
            continue;
        }
        if(view && builtin::find(key)) {
            const auto revision=builtin_layouts_->get(key,device).revision;
            if(view->builtin_revisions[key]!=revision) {
                view->cycles.erase("builtin:"+key); view->fade_caches.erase("builtin:"+key);
                view->builtin_revisions[key]=revision;
            }
        }
        if (key.starts_with("deck:")) {
            auto document=deck::cached_deck(deck_directory(),key.substr(5));
            if(!document) continue;
            PageEntry entry{key,1,{}};
            // Companion-Ansichten ohne Freigabe sagen es, statt Tipps still zu verschlucken.
            const bool locked_out=phone && device!="network" && !deck::allowed_devices(deck_directory()).contains(device);
            entry.custom_draw=[this,document=*document,device,view,locked_out](RendererSet& rs) {
                deck::DrawInput input;
                input.deck=&document; input.view=device; input.directory=deck_directory();
                input.width=rs.width; input.height=rs.height; input.now=mono();
                const auto all=deck::cached_decks(deck_directory());
                input.pages=int(all->size());
                if(locked_out) input.notice=i18n::tr("Nur Anzeige");
                for(size_t i=0;i<all->size();++i) if((*all)[i].id==document.id) input.page=int(i);
                SYSTEMTIME time{}; GetLocalTime(&time);
                input.clock=strprintf("%02d:%02d",time.wHour,time.wMinute);
                const auto entities=ha_?ha_->entities():std::vector<HaEntity>{};
                input.status=[&entities](const deck::Key& k) {
                    deck::KeyStatus status;
                    if(k.action.type==deck::Type::program) status.running=deck::program_running(k.action.target);
                    else if(k.action.type==deck::Type::media && (k.action.target=="mute" || k.action.target=="mic_mute")) status.muted=deck::system_muted(k.action.target=="mic_mute");
                    else if(k.action.type==deck::Type::home_assistant)
                        for(const auto& entity:entities) if(entity.id==k.action.target) status.on=entity.on;
                    return status;
                };
                input.tapped=[this,device,id=document.id](const deck::Key& k){deck_tapped(device,id,k);};
                auto drawn=deck::draw(deck_session_,input);
                if(view && on_display_thread()) {
                    view->animating=view->animating || drawn.animating;
                    // Statuspunkte und die Bestätigungsfrist auch ohne Datenänderung auffrischen.
                    view->next_deadline=std::min(view->next_deadline,drawn.next_deadline>0?drawn.next_deadline:input.now+1.);
                }
                return std::move(drawn.page);
            };
            out.push_back(std::move(entry));
            continue;
        }
        if (key.starts_with("custom:")) {
            auto custom_view=custom::cached_view(cfg_path_.parent_path()/L"views",key.substr(7));
            if(!custom_view) continue;
            PageEntry entry{key,1,{}};
            const auto allowed_pages=active_pages(phone,pages_override);
            entry.custom_draw=[this,vout,custom_view=*custom_view,device,friends,people,phone,allowed_pages,view,tick,game_snapshot=game_?game_->snapshot():game::Snapshot{}](RendererSet& rs) {
                return custom::draw_out(custom_view,device,rs.width,rs.height,
                    [&](const custom::Tile& tile,const custom::Layout& layout,int w,int h)->std::optional<custom::TileDraw> {
                    if(tile.source.starts_with("plugin:")) {
                        auto installed=plugins_?plugins_->find(tile.source.substr(7)):std::nullopt;
                        if(!installed || !installed->enabled) return {};
                        auto manifest=installed->effective(device);
                        plugins::RenderContext context;
                        if(plugin_settings_) {
                            auto settings=plugin_settings_->public_view(manifest);
                            if(settings.contains("values") && settings["values"].is_object()) context.settings=settings["values"];
                        }
                        {
                            std::lock_guard lock(plugin_data_mu_);
                            auto snapshot=plugin_data_.find(manifest.id);
                            if(snapshot!=plugin_data_.end() && snapshot->second.generation==installed->generation &&
                               snapshot->second.settings_revision==plugin_settings_revision_.load())
                                for(const auto& source:manifest.sources)
                                    if(plugins_->source_authorized(manifest.id,source.id,installed->generation)) {
                                        auto data=snapshot->second.data.find(source.id);
                                        if(data!=snapshot->second.data.end()) context.sources.emplace(source.id,data->second);
                                    }
                        }
                        context.time=clock_hhmm();
                        std::time_t now=std::time(nullptr);std::tm local{};localtime_s(&local,&now);
                        char date[32]={};std::strftime(date,sizeof date,"%Y-%m-%d",&local);context.date=date;
                        auto widget=std::find_if(manifest.widgets.begin(),manifest.widgets.end(),[&](const auto& w){return w.id==tile.block;});
                        if(widget==manifest.widgets.end() || manifest.schema_version!=2)return {};
                        plugins::Json data=plugins::Json::object();for(const auto& [id,value]:context.sources)data[id]=value;
                        if(!custom::visible(tile,data))return {};
                        auto original_zone=manifest.layout?std::find_if(manifest.layout->zones.begin(),manifest.layout->zones.end(),[&](const auto& z){return z.id==widget->zone;}):std::vector<plugins::zones::Zone>::iterator{};
                        const bool cycling=view && manifest.layout && original_zone!=manifest.layout->zones.end() && original_zone->cycle.has_value();
                        const auto cycle_key="custom:"+custom_view.id+"/"+tile.zone.id+"/"+tile.block;
                        const auto cycle=cycling?original_zone->cycle:std::nullopt;
                        auto selected=*widget;selected.zone=tile.zone.id;
                        if(!cycling && selected.tap && selected.tap->action=="next")selected.tap.reset();
                        std::vector<plugins::Widget> widgets{selected};
                        if(cycling)for(const auto& candidate:manifest.widgets)if(candidate.zone==widget->zone && candidate.id!=widget->id) {auto next=candidate;next.zone=tile.zone.id;widgets.push_back(next);}
                        manifest.widgets=widgets;manifest.layout=custom::tile_layout(tile,layout);
                        if(cycling)manifest.layout->zones.front().cycle=cycle;
                        auto page=plugins::render_page(manifest,context);page.density_cap=tile.density;
                        if(page.widgets.empty())return {};
                        plugins::DrawOut drawn;
                        if(cycling) {
                            using namespace plugins::schedule;
                            // Cached redraws also run for the settings preview (other thread):
                            // they draw from a fresh local cycle and never touch live scheduling.
                            const bool live_state=on_display_thread();
                            std::map<std::string,ZoneState> preview_state;
                            auto& state=live_state?view->cycles[cycle_key]:preview_state;
                            if(live_state) {
                                if(view->cycle_generations[cycle_key]!=std::pair{installed->generation,installed->layout_revision}) {reset(state,true,false);view->fade_caches.erase(cycle_key);}
                                view->cycle_generations[cycle_key]={installed->generation,installed->layout_revision};
                            }
                            ZoneInput input{tile.zone.id,Mode::first_available,cycle->transition=="fade",{}};
                            for(const auto& widget:widgets) {auto found=std::find_if(page.widgets.begin(),page.widgets.end(),[&](const auto& w){return w.id==widget.id;});input.entries.push_back({widget.id,widget.seconds,found!=page.widgets.end() && !found->missing});}
                            std::vector<std::string> requests;
                            if(live_state && std::find(view->frame_next_requests.begin(),view->frame_next_requests.end(),installed->manifest.id+"/"+cycle_key)!=view->frame_next_requests.end())requests.push_back(tile.zone.id);
                            auto kind=phone?OutputKind::companion:!vout?OutputKind::none:vout->is_monitor()?OutputKind::monitor:OutputKind::serial;
                            auto transfer=phone || !vout?TransferStats{}:vout->transfer();
                            auto budget=budget_for(kind,transfer.bytes_per_second,transfer.last_seconds,live_state?view->render_ms.value_or(0):0,h,w,companion_?companion_->client_ids().size():0); configure_animation_budget(budget, animation_fps(cfg_));
                            auto choices=advance({input},state,tick,budget,requests);
                            if(live_state) {view->next_deadline=std::min(view->next_deadline,choices.next_deadline);view->animating=view->animating || choices.animating;}
                            std::shared_ptr<plugins::FadeCache> preview_cache;
                            auto& cache=live_state?view->fade_caches[cycle_key]:preview_cache;if(!cache)cache=std::make_shared<plugins::FadeCache>();
                            std::map<std::string,std::shared_ptr<plugins::FadeCache>> caches{{manifest.id,cache}};
                            drawn=plugins::draw_choices_out(page,w,h,choices.zones,caches);
                            // An explicit next override covers the same published zone, including transition guards.
                            if(tile.tap && tile.tap->action=="next") {
                                const float scale=render::scale_for(w,h),spacing=theme::design(render::theme().style).spacing/12.f,margin=10*spacing;
                                auto plan=plugins::zones::plan({margin,39,w/scale-2*margin,h/scale-58-margin},*manifest.layout,{},7*spacing);
                                if(!plan.zones.empty() && choices.zones.front().block) {const auto& a=plan.zones.front().area;
                                    drawn.targets={{{int(std::round(a.x*scale)),int(std::round(a.y*scale)),int(std::round((a.x+a.width)*scale))-int(std::round(a.x*scale)),int(std::round((a.y+a.height)*scale))-int(std::round(a.y*scale))},manifest.id,tile.block,cycle_key,"next","",installed->generation,0,choices.animating}};
                                }
                            }
                        } else {
                            if(page.widgets.front().missing)return {};
                            drawn=plugins::draw_page_out(page,w,h);
                        }
                        for(auto& target:drawn.targets) {target.generation=installed->generation;if(target.action=="next")target.zone=cycle_key;}
                        return custom::TileDraw{std::move(drawn.image),{},std::move(drawn.targets)};
                    }
                    if(tile.source=="ai") {
                        if(!b(cfg_["ai"],"enabled")) return {};
                        const auto now=std::time(nullptr);const auto snap=ai_->model().snapshot(now);
                        auto overlay=custom::single_builtin(tile,layout);
                        if(!overlay || !ai::tile_present(snap,tile.block) || !custom::visible(tile,ai::tile_values(snap,now))) return {};
                        if (view && on_display_thread() && (tile.block == "ai.claude" || tile.block == "ai.codex"))
                            view->track_ai_animation(snap, tile.block.substr(3), tick, false);
                        return custom::TileDraw{rs.ai.render_arranged(snap,*overlay,tick,now).image};
                    }
                    if(tile.source=="homeassistant" && ha_ && ha_->has_data()) {
                        for(const auto& entity:ha_->entities()) if(entity.id==tile.block) {
                            if(!custom::visible(tile,{{"state",entity.state},{"available",entity.available},{"on",entity.on}})) return {};
                            const auto scale=render::scale_for(w,h);
                            auto plan=plugins::zones::plan({8,36,std::round(w/scale)-16,std::round(h/scale)-54},custom::tile_layout(tile,layout),{},6);
                            if(!plan.zones.empty()) return custom::TileDraw{rs.ha.render_entity(entity,plan.zones[0].area,tile.density),{}, {}};
                        }
                        return {};
                    }
                    auto arrangement=custom::single_builtin(tile,layout);
                    if(!arrangement) return {};
                    using Json=plugins::Json;
                    if(tile.source=="system" && game::metric_tile(tile.block)) {
                        auto snap=sys_?sys_->snapshot():SysSnapshot{};
                        const auto name=game_snapshot.game?game_snapshot.game->name:std::string();
                        std::optional<double> elapsed=game_snapshot.game?std::optional<double>(std::max(0.,mono()-game_snapshot.started)):std::nullopt;
                        if(!custom::visible(tile,game::metric_values(snap,name,elapsed)))return {};
                        return custom::TileDraw{game::draw_metric(tile,layout,w,h,snap,name,elapsed,game_snapshot.logo)};
                    }
                    if(tile.source=="system" && sys_) {
                        auto snap=sys_->snapshot();Json data=Json::object();
                        auto add=[&](const char* key,const auto& value){if(value) data[key]=*value;};
                        add("cpu_pct",snap.cpu_pct);add("gpu_pct",snap.gpu_pct);add("ram_pct",snap.ram_pct);
                        add("disk_pct",snap.disk_pct);add("net_down",snap.net_down);add("net_up",snap.net_up);
                        bool present=tile.block=="system.cpu"?snap.cpu_pct.has_value():tile.block=="system.gpu"?snap.gpu_pct.has_value():
                            tile.block=="system.ram"?snap.ram_pct.has_value():tile.block=="system.datentraeger"?snap.disk_pct.has_value():
                            snap.net_down.has_value() || snap.net_up.has_value();
                        if(!present || !custom::visible(tile,data)) return {};
                        auto drawn=rs.system.render_arranged(snap,*arrangement);custom::TileDraw out{std::move(drawn.image)};
                        for(const auto& target:drawn.targets)out.targets.push_back({target.rect_px,{},[zone=int(target.item)]{touch::open_system(zone);}});return out;
                    }
                    if(tile.source=="spotify" && spotify_) {
                        auto snap=spotify_->snapshot();
                        if(!custom::visible(tile,{{"playing",snap.playing},{"title",snap.title},{"artist",snap.artist}})) return {};
                        std::vector<float> levels;bool simulated=false;
                        if (view && on_display_thread() && snap.playing && (tile.block == "spotify.pegel" || tile.block == "spotify.fortschritt"))
                            view->animating = true;
                        if(tile.block=="spotify.pegel" && meter_ && snap.playing) {
                            meter_->touch(audio::amp_seed(snap.title,snap.artist));levels=meter_->levels();simulated=meter_->simulated();
                        }
                        const auto mode=audio::parse_amp_color(cfg_["spotify"].value("amp_color",std::string("level")));
                        auto drawn=rs.spotify.render_arranged(snap,*arrangement,0,levels.empty()?nullptr:&levels,
                            mode==audio::AmpColor::Theme?0:mode==audio::AmpColor::Level?1:2,simulated);
                        return custom::TileDraw{std::move(drawn.image)};
                    }
                    if(tile.source=="rss" && rss_) {
                        auto posts=rss_->posts();auto updated=rss_->updated();
                        if(!custom::visible(tile,{{"count",posts.size()},{"ready",updated.has_value()}})) return {};
                        auto drawn=rs.rss.render_arranged(posts,updated,*arrangement);custom::TileDraw out{std::move(drawn.image)};auto rows=touch::post_rows(posts);
                        for(const auto& target:drawn.targets)if(target.item<rows.size())out.targets.push_back({target.rect_px,rows[target.item],{}});return out;
                    }
                    if(tile.source=="streaming" && streaming_) {
                        auto snap=streaming_->snapshot();
                        if(!custom::visible(tile,{{"count",snap.items.size()},{"ready",snap.state==tmdb::State::Ok}})) return {};
                        auto drawn=rs.stream.render_arranged(snap.state,snap.items,snap.updated,*arrangement,0,0,&snap.logos);custom::TileDraw out{std::move(drawn.image)};auto rows=touch::stream_rows(snap.items);
                        for(const auto& target:drawn.targets)if(target.item<rows.size())out.targets.push_back({target.rect_px,rows[target.item],{}});return out;
                    }
                    if(tile.source=="football" && football_) {
                        auto snap=football_->snapshot();
                        if(!custom::visible(tile,{{"count",snap.matches.size()},{"ready",snap.updated>0}})) return {};
                        return custom::TileDraw{rs.football.render_arranged(snap,*arrangement).image};
                    }
                    if(tile.source=="bf6" && bf6_) {
                        auto players=bf6_->players();auto updated=bf6_->updated();
                        if(!custom::visible(tile,{{"count",players.size()},{"ready",updated.has_value()}})) return {};
                        auto drawn=rs.bf6.render_arranged(players,updated,*arrangement);custom::TileDraw out{std::move(drawn.image)};auto rows=touch::player_rows(players,0,int(players.size()));
                        for(const auto& target:drawn.targets)if(target.item<rows.size())out.targets.push_back({target.rect_px,rows[target.item],{}});return out;
                    }
                    if(tile.source=="friends" && friends_) {
                        auto message=friends_message();bool connected=message.empty() || !people.empty();
                        if(!custom::visible(tile,{{"count",people.size()},{"ready",connected}})) return {};
                        auto drawn=rs.friends.render_friends_arranged(people,connected,message,*arrangement);custom::TileDraw out{std::move(drawn.image)};auto rows=touch::friend_rows(people,0,1000);
                        for(const auto& target:drawn.targets)if(target.item<rows.size())out.targets.push_back({target.rect_px,rows[target.item],{}});return out;
                    }
                    if(tile.source=="discord" && discord_) {
                        auto status=discord_->status();
                        if(!custom::visible(tile,{{"count",friends.size()},{"ready",status.empty()}})) return {};
                        auto drawn=rs.discord.render_friends_arranged(friends,status.empty(),status,*arrangement);custom::TileDraw out{std::move(drawn.image)};auto rows=touch::friend_rows(friends,0,1000);
                        for(const auto& target:drawn.targets)if(target.item<rows.size())out.targets.push_back({target.rect_px,rows[target.item],{}});return out;
                    }
                    return {}; // Missing or disabled sources stay blank.
                },custom::tap_override(custom_view.id,custom::TapEnv{allowed_pages,
                    [this](const std::string& id)->std::optional<custom::LinkGrant> {
                        auto installed=plugins_?plugins_->find(id):std::nullopt;
                        if(!installed || !installed->enabled || !installed->links_allowed)return {};
                        return custom::LinkGrant{installed->manifest.id,installed->generation,[manifest=installed->manifest](const std::string& url){return plugins::link_allowed(manifest,url);}};
                    },
                    [this,phone,device](const std::string& page){queue_custom_page(page,phone,device);}}));
            };
            out.push_back(std::move(entry));
        } else if (key.rfind("plugin:", 0) == 0) {
            auto installed = plugins_ ? plugins_->find(key.substr(7)) : std::nullopt;
            if (!installed || !installed->enabled) continue;
            auto manifest = installed->effective(device);
            if(view && manifest.definition.dump().find("ai.")!=std::string::npos)
                view->next_deadline=std::min(view->next_deadline,tick+1);
            plugins::RenderContext context;
            context.sources.emplace("ai",ai_->model().tiles(std::time(nullptr)));
            if (plugin_settings_) {
                auto public_settings = plugin_settings_->public_view(manifest);
                if (public_settings.contains("values") && public_settings["values"].is_object())
                    context.settings = public_settings["values"];
            }
            if (!manifest.sources.empty()) {
                std::lock_guard lk(plugin_data_mu_);
                auto snapshot = plugin_data_.find(manifest.id);
                if (snapshot != plugin_data_.end() && snapshot->second.generation == installed->generation &&
                    snapshot->second.settings_revision == plugin_settings_revision_.load()) {
                    for (const auto& source : manifest.sources)
                        if (plugins_->source_authorized(manifest.id, source.id, installed->generation)) {
                            auto value = snapshot->second.data.find(source.id);
                            if (value != snapshot->second.data.end()) context.sources.emplace(source.id, value->second);
                        }
                }
            }
            context.time = clock_hhmm();
            std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_s(&local, &now);
            char date[32] = {};
            std::strftime(date, sizeof date, "%Y-%m-%d", &local);
            context.date = date;
            const auto page = plugins::render_page(manifest, context);
            PageEntry entry{key, 1, [page](int, RendererSet& rs) { return plugins::draw_page(page,rs.width,rs.height); }};
            entry.plugin_draw=[page,generation=installed->generation](RendererSet& rs) {
                auto out=plugins::draw_page_out(page,rs.width,rs.height);
                for(auto& target:out.targets) target.generation=generation;
                return out;
            };
            if (view && manifest.layout && std::any_of(manifest.layout->zones.begin(),manifest.layout->zones.end(),[](const auto& z){return z.cycle.has_value();})) {
                entry.prepare = [this,vout,view,tick,phone,page,manifest,generation=installed->generation,layout_revision=installed->layout_revision,tile_width=r.width,tile_height=r.height](PageEntry& entry) {
                    using namespace plugins::schedule;
                    // Settings-preview redraws run on another thread: fresh local cycle, no live scheduling.
                    const bool live_state=on_display_thread();
                    std::map<std::string,ZoneState> preview_state;
                    auto& state=live_state?view->cycles[manifest.id]:preview_state;
                    if (live_state) {
                        if (view->cycle_generations[manifest.id]!=std::pair{generation,layout_revision}) { plugins::schedule::reset(state,true,false); view->fade_caches.erase(manifest.id); }
                        view->cycle_generations[manifest.id]={generation,layout_revision};
                    }
                    std::vector<ZoneInput> inputs;
                    for (const auto& z:manifest.layout->zones) if (z.cycle) {
                        ZoneInput input{z.id,z.cycle->mode=="rotate" ? Mode::rotate : Mode::first_available,z.cycle->transition=="fade",{}};
                        for (const auto& w:manifest.widgets) if (w.zone==z.id) {
                            auto found=std::find_if(page.widgets.begin(),page.widgets.end(),[&](const auto& r){return r.id==w.id;});
                            input.entries.push_back({w.id,w.seconds,found!=page.widgets.end() && !found->missing});
                        }
                        inputs.push_back(std::move(input));
                    }
                    auto kind=phone ? OutputKind::companion : !vout ? OutputKind::none : vout->is_monitor() ? OutputKind::monitor :
                        vout==companion_ ? OutputKind::companion : OutputKind::serial;
                    auto transfer=phone || !vout ? TransferStats{} : vout->transfer();
                    const float scale=render::scale_for(tile_width,tile_height);
                    const float spacing=theme::design(render::theme().style).spacing/12.f;
                    const float margin=10*spacing;
                    auto geometry=plugins::zones::plan({margin,39,tile_width/scale-2*margin,tile_height/scale-58-margin},*manifest.layout,{},7*spacing);
                    int zone_rows=0;
                    for(const auto& zone:geometry.zones)
                        if(std::any_of(inputs.begin(),inputs.end(),[&](const auto& input){return input.zone==zone.id;}))
                            zone_rows=std::max(zone_rows,int(std::ceil(zone.area.height*scale)));
                    auto budget=budget_for(kind,transfer.bytes_per_second,transfer.last_seconds,live_state?view->render_ms.value_or(0):0,zone_rows,live_state?view->size.first:tile_width,
                        companion_ ? companion_->client_ids().size() : 0); configure_animation_budget(budget, animation_fps(cfg_));
                    std::vector<std::string> requests;
                    const auto prefix=manifest.id+"/";
                    if (live_state) for(const auto& request:view->frame_next_requests)
                        if(request.starts_with(prefix)) requests.push_back(request.substr(prefix.size()));
                    auto result=advance(inputs,state,tick,budget,requests);
                    std::shared_ptr<plugins::FadeCache> preview_cache;
                    if (live_state) {
                        if (std::any_of(state.begin(),state.end(),[&](const auto& pair){return pair.second.fade && pair.second.fade->start==tick;}))
                            view->fade_caches.erase(manifest.id);
                        view->next_deadline=std::min(view->next_deadline,result.next_deadline);
                        view->animating=view->animating || result.animating;
                    }
                    auto& cache=live_state?view->fade_caches[manifest.id]:preview_cache; if (!cache) cache=std::make_shared<plugins::FadeCache>();
                    std::map<std::string,std::shared_ptr<plugins::FadeCache>> caches{{manifest.id,cache}};
                    entry.plugin_draw=[page,choices=result.zones,caches,generation](RendererSet& rs) mutable {
                        auto out=plugins::draw_choices_out(page,rs.width,rs.height,choices,caches);
                        for(auto& target:out.targets) target.generation=generation;
                        return out;
                    };
                    entry.fn=[page,choices=result.zones,caches](int,RendererSet& rs) mutable { return plugins::draw_choices(page,rs.width,rs.height,choices,caches); };
                };
            }
            out.push_back(std::move(entry));
        } else if (key == "system") {
            if (b(cfg_["system"], "hardware_hud")) {
                // HUD fills the system page; ordinary card hit targets do not apply.
                out.push_back({key, 1, [this](int, RendererSet& rs) {
                    return render::hardware_hud(rs.width, rs.height, sys_->snapshot(), mono(), 8, render::hud_palette(cfg_["system"], render::theme()));
                }});
                continue;
            }
            PageEntry pe{key, 1, [this](int, RendererSet& rs) { return rs.system.render(sys_->snapshot()); }};
            // Tippen auf RAM / Datenträger / Netzwerk öffnet das passende Windows-Werkzeug bzw. den Geschwindigkeitstest
            for (int zone : {render::SysRenderer::ZONE_RAM, render::SysRenderer::ZONE_DISK, render::SysRenderer::ZONE_NET})
                pe.actions.push_back([zone] {
                    if (touch::open_system(zone)) LOGI("app", "Touch: Systemwerkzeug %d geöffnet", zone);
                    else LOGW("app", "Touch: Systemwerkzeug %d ließ sich nicht öffnen", zone);
                });
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(arrangement && r.system.uses_arrangement(*arrangement)) {
                const auto snap=sys_->snapshot();const auto actions=pe.actions;
                pe.fn=[snap,arrangement](int,RendererSet& rs){return rs.system.render_arranged(snap,*arrangement).image;};
                pe.builtin_draw=[snap,arrangement,actions](int,RendererSet& rs) {
                    auto drawn=rs.system.render_arranged(snap,*arrangement);
                    std::vector<touch::ArrangedTarget> targets;
                    for(const auto& target:drawn.targets) targets.push_back({target.rect_px,{},actions.at(target.item)});
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
            }
            out.push_back(std::move(pe));
        } else if (key == "discord") {
            std::string st = discord_->status();
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(!arrangement || !r.discord.uses_friends_arrangement(*arrangement)) {
            out.push_back({key, r.discord.pages(friends.size()), [friends, st](int i, RendererSet& rs) {
                               return rs.discord.render_friends(friends, i, st.empty(), st);
                           }, [friends, st](int i, RendererSet& rs) {
                               return st.empty() ? touch::friend_rows(friends, i, rs.discord.rows_per_page()) : touch::Rows{};
                           }});
            } else {
                const auto sorted=render::sort_friends(friends);
                const bool connected=st.empty();
                PageEntry entry{key,connected?r.discord.friend_pages(sorted.size(),*arrangement):1,{}};
                entry.builtin_draw=[sorted,connected,st,arrangement](int page,RendererSet& rs) {
                    auto drawn=rs.discord.render_friends_arranged(sorted,connected,st,*arrangement,page);
                    std::vector<touch::ArrangedTarget> targets;
                    // Profilziele stammen ausschließlich vom gezeichneten sortierten Schnappschuss.
                    for(const auto& target:drawn.targets)
                        targets.push_back({target.rect_px,touch::friend_targets(sorted.at(target.item)),{}});
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
                entry.fn=[sorted,connected,st,arrangement](int page,RendererSet& rs){return rs.discord.render_friends_arranged(sorted,connected,st,*arrangement,page).image;};
                out.push_back(std::move(entry));
            }
        } else if (key == "friends") {
            std::string msg = friends_message();
            bool bad = !msg.empty() && people.empty();
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(!arrangement || !r.friends.uses_friends_arrangement(*arrangement)) {
            out.push_back({key, r.friends.pages(people.size()), [people, msg, bad](int i, RendererSet& rs) {
                               return rs.friends.render_friends(people, i, !bad, msg);
                           }, [people, bad](int i, RendererSet& rs) {
                               return bad ? touch::Rows{} : touch::friend_rows(people, i, rs.friends.rows_per_page());
                           }});
            } else {
                const auto sorted=render::sort_friends(people);
                const bool connected=!bad;
                PageEntry entry{key,connected?r.friends.friend_pages(sorted.size(),*arrangement):1,{}};
                entry.builtin_draw=[sorted,connected,msg,arrangement](int page,RendererSet& rs) {
                    auto drawn=rs.friends.render_friends_arranged(sorted,connected,msg,*arrangement,page);
                    std::vector<touch::ArrangedTarget> targets;
                    // Profilziele stammen ausschließlich vom gezeichneten sortierten Schnappschuss.
                    for(const auto& target:drawn.targets)
                        targets.push_back({target.rect_px,touch::friend_targets(sorted.at(target.item)),{}});
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
                entry.fn=[sorted,connected,msg,arrangement](int page,RendererSet& rs){return rs.friends.render_friends_arranged(sorted,connected,msg,*arrangement,page).image;};
                out.push_back(std::move(entry));
            }
        } else if (key == "bf6") {
            auto players = bf6_->players();
            auto updated = bf6_->updated();
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(!arrangement || !r.bf6.uses_arrangement(*arrangement)) {
            out.push_back({key, r.bf6.pages(players.size()), [players, updated](int i, RendererSet& rs) {
                               return rs.bf6.render(players, i, updated);
                           }, [players, updated](int i, RendererSet& rs) {
                               return updated ? touch::player_rows(players, i, rs.bf6.rows_per_page()) : touch::Rows{};
                           }});
            } else {
                // Derselbe sortierte Schnappschuss für Rangfolge, Zeichnen und Spielerlinks.
                players=render::sort_players(std::move(players));
                PageEntry entry{key,updated?r.bf6.pages(players.size(),*arrangement):1,{}};
                entry.builtin_draw=[players,updated,arrangement](int page,RendererSet& rs) {
                    auto drawn=rs.bf6.render_arranged(players,updated,*arrangement,page);
                    std::vector<touch::ArrangedTarget> targets;
                    for(const auto& target:drawn.targets)
                        targets.push_back({target.rect_px,touch::player_targets(players.at(target.item)),{}});
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
                entry.fn=[players,updated,arrangement](int page,RendererSet& rs){return rs.bf6.render_arranged(players,updated,*arrangement,page).image;};
                out.push_back(std::move(entry));
            }
        } else if (key == "homeassistant") {
            auto entities = ha_->entities();
            std::string err = ha_->status();
            bool data = ha_->has_data();
            ojson inf = ha_->info();
            std::optional<std::time_t> updated;
            if (data && inf.contains("at") && inf["at"].is_number()) updated = (std::time_t)inf["at"].get<long long>();
            PageEntry pe{key, 1, [entities, err, data, updated](int, RendererSet& rs) { return rs.ha.render(entities, data, err, updated); }};
            for (auto& e : entities)
                pe.actions.push_back(e.toggle ? std::function<void()>([this, id = e.id] { ha_->request_toggle(id); }) : std::function<void()>());
            out.push_back(std::move(pe));
        } else if (key == "spotify") {
            spotify::Snapshot snap = spotify_->snapshot();
            const std::string amp_color = cfg_["spotify"].value("amp_color", std::string("level"));
            PageEntry pe{key, 1, [this, snap, amp_color, view](int, RendererSet& rs) {
                if (view && snap.playing && on_display_thread()) view->animating = true;
                std::vector<float> lv;
                bool sim = false;
                // Erst beim Zeichnen einer sichtbaren Kachel aktivieren, nicht beim Auflisten aller Seiten.
                if (meter_ && snap.playing) {
                    meter_->touch(audio::amp_seed(snap.title, snap.artist));
                    lv = meter_->levels();
                    sim = meter_->simulated();   // Wiedergabe läuft woanders (Handy/Lautsprecher/Connect): Animation statt Messung
                }
                const auto mode = audio::parse_amp_color(amp_color);
                return rs.spotify.render(snap, 0, lv.empty() ? nullptr : &lv, mode == audio::AmpColor::Theme ? 0 : mode == audio::AmpColor::Level ? 1 : 2, sim);
            }};
            if (snap.controls && (snap.state == spotify::State::Playing || snap.state == spotify::State::Paused)) {
                using Cmd = spotify::SpotifyClient::Command;
                for (Cmd c : {Cmd::Previous, Cmd::PlayPause, Cmd::Next})
                    pe.actions.push_back([this, c] { if (spotify_) spotify_->request_command(c); });
            }
            pe.actions.resize(4);
            if (snap.cover && !snap.cover->empty() &&
                (snap.state == spotify::State::Playing || snap.state == spotify::State::Paused ||
                 (snap.state == spotify::State::Idle && snap.last_played))) {
                pe.actions[render::SpotifyRenderer::COVER] = [] {
                    if (!touch::open({{"spotify:", "spotify"}}))
                        LOGW("app", "Spotify-App konnte nicht geöffnet werden");
                };
            }
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(arrangement && r.spotify.uses_arrangement(*arrangement)) {
                auto draw=[this,snap,amp_color,arrangement,view](RendererSet& rs) {
                    if (view && snap.playing && on_display_thread()) view->animating = true;
                    std::vector<float> levels;bool simulated=false;
                    if(meter_ && snap.playing) {meter_->touch(audio::amp_seed(snap.title,snap.artist));levels=meter_->levels();simulated=meter_->simulated();}
                    const auto mode=audio::parse_amp_color(amp_color);
                    return rs.spotify.render_arranged(snap,*arrangement,0,levels.empty()?nullptr:&levels,
                        mode==audio::AmpColor::Theme?0:mode==audio::AmpColor::Level?1:2,simulated);
                };
                const auto actions=pe.actions;
                pe.fn=[draw](int,RendererSet& rs){return draw(rs).image;};
                pe.builtin_draw=[draw,actions](int,RendererSet& rs) {
                    auto drawn=draw(rs);std::vector<touch::ArrangedTarget> targets;
                    for(const auto& target:drawn.targets) if(actions.at(target.item)) targets.push_back({target.rect_px,{},actions.at(target.item)});
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
            }
            out.push_back(std::move(pe));
        } else if (key == "football") {
            const auto snap=football_?football_->snapshot():football::Snapshot{};
            auto selected=builtin_layouts_->get(key,device);auto arrangement=selected.overlay;
            if(arrangement&&r.football.uses_arrangement(*arrangement))
                out.push_back({key,1,[snap,arrangement](int,RendererSet& rs){return rs.football.render_arranged(snap,*arrangement).image;}});
            else out.push_back({key,1,[snap](int,RendererSet& rs){return rs.football.render(snap);}});
        } else if (key == "streaming") {
            auto snap = streaming_->snapshot();
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(!arrangement || !r.stream.uses_arrangement(*arrangement)) {
            out.push_back({key, 1, [snap](int, RendererSet& rs) { return rs.stream.render(snap.state, snap.items, snap.updated, 0, &snap.logos); },
                [snap](int, RendererSet&) { return snap.state == tmdb::State::Ok ? touch::stream_rows(snap.items) : touch::Rows{}; }});
            } else {
                PageEntry entry{key,snap.state==tmdb::State::Ok?r.stream.pages(snap.items.size(),*arrangement):1,{}};
                entry.builtin_draw=[snap,arrangement](int page,RendererSet& rs) {
                    auto drawn=rs.stream.render_arranged(snap.state,snap.items,snap.updated,*arrangement,page,0,&snap.logos);
                    std::vector<touch::ArrangedTarget> targets;
                    // Ziele bleiben an den gezeichneten Titel-Schnappschuss gebunden (Film/Serie).
                    for(const auto& target:drawn.targets) {
                        auto links=touch::stream_rows({snap.items.at(target.item)});
                        targets.push_back({target.rect_px,links.empty()?touch::Targets{}:std::move(links.front()),{}});
                    }
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
                entry.fn=[snap,arrangement](int page,RendererSet& rs){return rs.stream.render_arranged(snap.state,snap.items,snap.updated,*arrangement,page,0,&snap.logos).image;};
                out.push_back(std::move(entry));
            }
        } else if (key == "rss") {
            auto posts = rss_->posts();
            auto updated = rss_->updated();
            auto selected=builtin_layouts_->get(key,device);
            auto arrangement=selected.overlay;
            if(!arrangement || !r.rss.uses_arrangement(*arrangement)) {
                out.push_back({key, 1, [posts, updated](int, RendererSet& rs) { return rs.rss.render(posts, updated); },
                               [posts, updated](int, RendererSet&) { return updated ? touch::post_rows(posts) : touch::Rows{}; }});
            } else {
                PageEntry entry{key,updated?r.rss.pages(posts.size(),*arrangement):1,{}};
                entry.builtin_draw=[posts,updated,arrangement](int page,RendererSet& rs) {
                    auto drawn=rs.rss.render_arranged(posts,updated,*arrangement,page);
                    std::vector<touch::ArrangedTarget> targets;
                    // Alle Links werden an genau den gezeichneten Feed-Schnappschuss gebunden.
                    for(const auto& target:drawn.targets) {
                        auto links=touch::post_rows({posts.at(target.item)});
                        targets.push_back({target.rect_px,links.empty()?touch::Targets{}:std::move(links.front()),{}});
                    }
                    return std::pair{std::move(drawn.image),std::move(targets)};
                };
                entry.fn=[posts,updated,arrangement](int page,RendererSet& rs){return rs.rss.render_arranged(posts,updated,*arrangement,page).image;};
                out.push_back(std::move(entry));
            }
        }
    }
    return out;
}

App::DrawResult App::draw(const std::vector<PageEntry>& pages, const std::vector<render::Box>& boxes, int start, std::pair<int, int> size, device::Area area) {
    // Seiten ab start auf die Kacheln verteilen (eine Kachel = normales Display)
    int total = 0;
    for (auto& p : pages) total += p.n;
    std::vector<Image> frames;
    std::vector<std::string> keys;
    std::vector<touch::Tile> taps;
    for (size_t k = 0; k < boxes.size(); ++k) {
        int idx = (start + (int)k) % total;
        for (auto& p : pages) {
            if (idx < p.n) {
                plugins::DrawOut plugin_out;
                std::vector<touch::ArrangedTarget> arranged_targets;
                auto& renderer=renderers_for(boxes[k].w,boxes[k].h);
                const double page_start=mono();
                custom::DrawOut custom_out;
                if(p.custom_draw) {custom_out=p.custom_draw(renderer);frames.push_back(std::move(custom_out.image));arranged_targets=std::move(custom_out.targets);plugin_out.targets=std::move(custom_out.plugin);}
                else if(p.builtin_draw) { auto out=p.builtin_draw(idx,renderer); frames.push_back(std::move(out.first)); arranged_targets=std::move(out.second); }
                else if(p.plugin_draw) { plugin_out=p.plugin_draw(renderer);frames.push_back(std::move(plugin_out.image)); }
                else frames.push_back(p.fn(idx,renderer));
                LOGD("app", "Seite %s gezeichnet in %.1f ms (%dx%d)", p.key.c_str(), (mono()-page_start)*1000, boxes[k].w, boxes[k].h);
                keys.push_back(p.key);
                touch::Tile tile{boxes[k], p.key == "rss", p.targets ? p.targets(idx, renderers_for(boxes[k].w, boxes[k].h)) : touch::Rows{}};
                tile.ha = p.key == "homeassistant";
                tile.sys = p.key == "system" && !b(cfg_["system"], "hardware_hud");
                tile.spotify = p.key == "spotify";
                tile.streaming = p.key == "streaming";
                tile.cells = p.actions;
                tile.arranged=bool(p.builtin_draw) || bool(p.custom_draw); tile.arranged_targets=std::move(arranged_targets);
                tile.plugin=std::move(plugin_out.targets);
                taps.push_back(std::move(tile));
                break;
            }
            idx -= p.n;
        }
    }
    const double compose_start = mono();
    const size_t tile_count = frames.size();
    auto image = render::compose(area.w, area.h, boxes, std::move(frames));
    device::shift_tiles(taps, area);
    auto composed = device::compose_view(std::move(image), size, area, render::theme().bg);
    LOGD("app", "Komposition %.1f ms (%zu Kacheln)", (mono() - compose_start) * 1000, tile_count);
    return {std::move(composed), keys, taps};
}

Image App::welcome(std::pair<int, int> size) {
    int port = cfg_["ui"].value("port", 8765);
    return renderers_for(size.first, size.second)
        .discord.welcome("Willkommen!", "Öffne die Einstellungen über das Fuchs-Symbol im Infobereich. Lokale Adresse: 127.0.0.1:" +
                                            std::to_string(port));
}

bool App::connect_local(LocalOutput& lo) {
    // Kann blockieren (seriell bis ~20 s): läuft für serielle Ausgänge auf deren Worker, sonst auf dem Anzeige-Thread.
    std::string err;
    try {
        lo.out->connect();
    } catch (const std::exception& e) {
        if (lo.out.get() == companion_) {
            err = std::string("Companion-App · ") + e.what();
            LOGW("app", "Companion: %s", e.what());
        } else if (lo.out->is_monitor()) {
            err = std::string(e.what()) + " – Bildschirm in den Einstellungen prüfen";
            LOGW("app", "Bildschirm: %s", e.what());
        } else {
            err = winsetup::vendor_running() ? "Die Hersteller-App des Displays läuft und belegt den Anschluss"
                                             : "Display nicht gefunden – USB-Kabel und Anschluss prüfen";
            LOGW("app", "Display: %s (%s)", err.c_str(), e.what());
        }
    } catch (...) {
        err = "Ausgang meldet einen unbekannten Fehler";
        LOGW("app", "Ausgang %s: unbekannter Fehler beim Verbinden", lo.id.c_str());
    }
    if (!err.empty()) {
        lo.retry_at = mono() + 10;
        std::lock_guard lk(mu_);
        lo.error = err;
        return false;
    }
    {
        std::lock_guard lk(mu_);
        lo.ok = true;
        lo.error.clear();
    }
    mark_dirty();   // das nächste Bild sofort senden
    return true;
}

// Verbindungsaufbau und Wiederverbinden je Ausgang; ein Ausgang, der hängt oder fehlt, blockiert nur sich selbst.
void App::start_connect(LocalOutput& lo) {
    if (lo.connecting.exchange(true)) return;
    auto run = [this, &lo] {
        connect_local(lo);
        lo.connecting = false;
    };
    if (lo.pump) lo.pump->post(run);
    else run();
}

void App::service_outputs() {
    for (auto& lo : locals_) {
        if (!lo->out || lo->connecting) continue;
        bool ok;
        { std::lock_guard lk(mu_); ok = lo->ok; }
        if (!ok && mono() >= lo->retry_at) start_connect(*lo);
    }
}

void App::output(LocalOutput& lo, const Image& frame, bool transition, const ojson& navigation, std::function<void()> done) {
    {
        std::lock_guard lk(mu_);
        lo.frame = frame;
        lo.navigation = navigation;
    }
    if (preview_dir_ && lo.index == 0) {
        std::ofstream f(*preview_dir_ / "live.png", std::ios::binary);
        std::string png = encode_png(frame);
        f.write(png.data(), (std::streamsize)png.size());
    }
    bool ok;
    { std::lock_guard lk(mu_); ok = lo.ok; }
    if (!lo.out || !ok) { if (done) done(); return; }
    // Teil-Updates übertragen nur geänderte Bänder; ein verlorenes Datenpaket bliebe sonst als Streifen stehen.
    // Deshalb bei jedem Seitenwechsel und alle 5 Minuten ein Vollbild.
    double now = mono();
    const bool full = transition || now - lo.last_full > 300;
    if (full) lo.last_full = now;
    // Decided on the display thread; the transfer worker must not read view state.
    const bool playback = meter_ && spotify_ && spotify_->snapshot().playing &&
        (std::count(lo.view.current.begin(), lo.view.current.end(), "spotify") ||
         (meter_->active() && std::any_of(lo.view.current.begin(),lo.view.current.end(),[](const auto& key){return key.starts_with("custom:");})));
    if (lo.pump) {
        // USB transfers take ~0.5 s per animated frame. Hand the newest frame
        // to the worker instead of stalling Companion rendering in this loop.
        lo.pump->submit({frame, full, playback, std::move(done)});
        return;
    }
    transfer(lo, {frame, full, playback, std::move(done)});
}

void App::transfer(LocalOutput& lo, const FramePump::Job& job) {
    struct Done { const std::function<void()>& f; ~Done() { if (f) f(); } } done{job.done};
    // After a failed transfer the display loop owns reconnecting; a frame queued
    // before the failure must not reopen the port behind its back.
    {
        std::lock_guard lk(mu_);
        if (!lo.ok) return;
    }
    if (job.full) lo.out->invalidate();
    try {
        // A slow serial transfer still displays this playback page. Keep the
        // meter alive until it completes, including exception cleanup.
        struct PlaybackTransfer {
            audio::LevelMeter* meter;
            explicit PlaybackTransfer(audio::LevelMeter* m) : meter(m) { if (meter) meter->visible_transfer(true); }
            ~PlaybackTransfer() { if (meter) { meter->touch(); meter->visible_transfer(false); } }
        } playback_transfer(job.playback ? meter_.get() : nullptr);
        int rows = lo.out->show(job.frame);
        auto transfer = lo.out->transfer();
        LOGD("app", "%d Zeilen, %.0f ms, %.0f kB/s", rows, transfer.last_seconds*1000, transfer.bytes_per_second.value_or(0)/1000);
    } catch (const std::exception& e) {
        std::lock_guard lk(mu_);
        lo.ok = false;
        lo.error = "Verbindung zum Display verloren – wird erneut versucht";
        LOGW("app", "Display: %s", e.what());
    } catch (...) {
        std::lock_guard lk(mu_);
        lo.ok = false;
        lo.error = "Verbindung zum Display verloren – wird erneut versucht";
        LOGW("app", "Display: unbekannter Fehler");
    }
}

std::string App::primary_layout_id() const { return layout_id_of(*locals_.front()); }
nlohmann::json App::layout_displays() {
    auto result=nlohmann::json::array();
    const auto cache_path=cfg_path_.parent_path()/L"layouts"/L"displays.json";
    std::string previous;
    if(builtin::read_bounded(cache_path,previous,16384)) {
        auto cache=plugins::parse_strict_json(previous,16384);
        if(cache && cache->is_array() && cache->size()<=16) for(auto d:*cache) {
            if(!d.is_object() || !d.contains("id") || !d["id"].is_string() || !device::valid_layout_id(d["id"].get<std::string>()) ||
               !d.contains("name") || !d["name"].is_string() || d["name"].get<std::string>().size()>256) continue;
            bool valid=true;
            for(const auto* key:{"width","height","usable_width","usable_height"})
                valid=valid && d.contains(key) && d[key].is_number_integer() && d[key]>=1 && d[key]<=16384;
            if(valid) {d["online"]=false;d["tv"]=false;result.push_back(std::move(d));}
        }
    }
    auto add=[&](std::string id,std::string name,std::pair<int,int> size,bool online,bool tv,device::Profile profile) {
        size=device::layout_size(size,tv);auto area=device::usable(size,profile);
        for(auto it=result.begin();it!=result.end();) {if(it->value("id",std::string())==id) it=result.erase(it);else ++it;}
        result.push_back({{"id",id},{"name",name},{"width",size.first},{"height",size.second},
            {"usable_width",area.w},{"usable_height",area.h},{"online",online},{"tv",tv}});
    };
    for(const auto& lo:locals_) {
        if(!lo->out || lo->out.get()==companion_) continue;
        auto id=layout_id_of(*lo);
        if(id.empty()) continue;
        bool ok;{std::lock_guard lk(mu_);ok=lo->ok;}
        add(id,lo->out->layout_name(),lo->out->size(),ok,false,profile_for(false,{},lo.get()));
    }
    // Nur bekannte lokale Ausgänge cachen; Companion-Profile sind bereits gespeichert.
    if(result.size()>16) result.erase(result.begin(),result.end()-16);
    auto cache=result;for(auto& d:cache)d["online"]=false;
    if(cache.dump()!=previous && cache.dump().size()<=16384) builtin::atomic_write(cache_path,cache.dump());
    if(companion_) {
        const auto clients=companion_->client_ids();
        add("network","Netzwerk / Network",companion_->size(),companion_->running() && !clients.empty(),false,profile_for(true));
        auto status=companion_->status();
        for(const auto& d:status["devices"]) {
            const auto id=d.value("id",std::string());
            add(id,d.value("name",id),{d.value("width",480),d.value("height",320)},
                std::find(clients.begin(),clients.end(),id)!=clients.end(),d.value("tv",false),profile_for(true,id));
        }
    }
    return result;
}

device::Profile App::profile_for(bool phone, const std::string& id, const LocalOutput* lo) {
    device::Profile p;
    if (!phone && !lo) lo = locals_.front().get();
    // Einträge aus display.outputs haben eigene Sperrzone/Ausrichtung; der erste Ausgang fällt ohne Angabe auf display.keepout zurück.
    const bool entry = !phone && lo->cfg.is_object() && !lo->cfg.empty() && lo->out;
    auto& settings = phone ? cfg_["companion"] : dp_;
    if (entry && (lo->index > 0 || lo->cfg.contains("keepout"))) p.keepout_physical = device::parse_insets(lo->cfg.value("keepout", ojson()));
    else p.keepout_physical = device::parse_insets(settings.value("keepout", ojson()));
    if (phone) p.keepout_physical = device::select_keepout(p.keepout_physical,
        id.empty() ? std::nullopt : companion_->device_keepout(id), cfg_["companion"].value("sync", true));
    if (!phone) {
        auto o = entry ? s(lo->cfg, "orientation", "landscape") : s(dp_, "orientation", "landscape");
        p.orientation = o == "portrait" ? Orientation::Portrait : o == "reverse_portrait" ? Orientation::ReversePortrait :
                        o == "reverse_landscape" ? Orientation::ReverseLandscape : Orientation::Landscape;
        p.physical_rotates = entry ? lo->type == "serial" : s(dp_, "output", "serial") == "serial";
    }
    return p;
}

bool App::independent() const { return companion_ && !b(cfg_["companion"], "sync", true); }

App::RenderOut App::render_core(ViewState& view, std::pair<int, int> size, double page_seconds, bool phone,
                                const std::vector<std::string>* pages_override, bool dirty, bool register_redraw, const std::string& id, LocalOutput* lo) {
    RenderOut out;
    const double now = mono();
    // The local output this view belongs to (null for Companion views); several local outputs each have their own.
    Output* const lout = phone ? nullptr : (lo ? lo->out.get() : locals_.front()->out.get());
    const std::string local_layout = phone ? std::string() : (lo ? layout_id_of(*lo) : primary_layout_id());
    const std::string view_layout = phone ? (id.empty() ? std::string("network") : id) : local_layout;
    const auto frame_interval = [&] {
        const double desired = 1.0 / animation_fps(cfg_);
        if (phone || !lout || lout->is_monitor() || lout == companion_) return desired;
        // Serial writes are synchronous; pace native animation to the measured
        // previous transfer plus a short controller idle period, not a fixed 1 s.
        return std::max(desired, .05 + std::max(0.0, lout->transfer().last_seconds));
    };
    // Fixed animation cadence: the next frame is due one interval after the previous ideal
    // frame time, not after the (slightly late) wake-up. Otherwise ~1 ms of timer overshoot per
    // frame accumulates and 60/s becomes ~57/s. Falls back to "now" after a stall.
    const auto paced_deadline = [&](ViewState& v, double t) {
        return pacing::advance(v.cadence, t, frame_interval());
    };
    auto profile = profile_for(phone, id, lo);
    const double m_profile = mono();
    auto area = device::usable(size, profile);
    auto inset = profile.physical_rotates ? device::to_frame(profile.keepout_physical, profile.orientation) : profile.keepout_physical;
    if (area == device::Area{0,0,size.first,size.second} &&
        (inset.top > 0 || inset.right > 0 || inset.bottom > 0 || inset.left > 0) && mono()-view.keepout_warning >= 60) {
        LOGW("app", "Sperrzone ignoriert: nutzbare Fläche zu klein");
        view.keepout_warning = mono();
    }
    out.area = area;
    // Page transition (monitor and Companion; the serial panel keeps instant cuts because
    // every intermediate frame would cost a multi-second transfer there). Also used when the
    // Game-Mode view comes in without the logo intro.
    // locked: the caller already holds render::mutex() (the theme is only read under that lock).
    const auto apply_transition = [&](bool switched, bool locked = false) {
        const std::string kind = s(dp_, "page_transition", "auto");
        const bool smooth_output = phone || (lout && lout->is_monitor());
        const bool same_size = !view.previous_frame.empty() && view.previous_frame.w == out.frame.w && view.previous_frame.h == out.frame.h;
        const auto style_of = [&] {
            return kind == "slide" ? render::PageTransition::Slide : kind == "fade" ? render::PageTransition::Fade : render::PageTransition::Hud;
        };
        const auto palette_now = [&] {
            if (locked) return render::hud_palette(cfg_["system"], render::theme());
            std::lock_guard theme_lock(render::mutex());
            return render::hud_palette(cfg_["system"], render::theme());
        };
        if (switched && kind != "none" && smooth_output && same_size) {
            // Capable device (xfade1): no intermediate frames here. The target frame goes out with a transition
            // message and the device animates itself; the transport then pauses this device for ms + 80 ms.
            // Everything else (old app, monitor, serial panel) keeps the server-computed frames below.
            if (phone && !id.empty() && companion_ && companion_->device_has_cap(id, companion::CAP_XFADE1)) {
                const auto palette = palette_now();
                const auto rgb = [](Color c) { return companion::Rgb{c.r, c.g, c.b}; };
                companion::Transition t;
                const auto style = style_of();
                t.style = style == render::PageTransition::Slide ? "slide" : style == render::PageTransition::Fade ? "fade" : "hud";
                t.dir = view.transition_dir < 0 ? -1 : 1;
                t.ms = int(std::lround(render::PAGE_TRANSITION_SECONDS * 1000));
                t.accent = rgb(palette.primary); t.accent2 = rgb(palette.secondary);
                t.shade = rgb(render::transition_shade(palette.bg, palette.text));
                out.transition = t;
                view.transition_from = {};
                view.transition_start = -1;
                return;
            }
            view.transition_from = view.previous_frame;
            view.transition_start = now;
        }
        if (view.transition_start >= 0) {
            const double progress = (now - view.transition_start) / render::PAGE_TRANSITION_SECONDS;
            if (progress >= 1 || view.transition_from.w != out.frame.w || view.transition_from.h != out.frame.h) {
                view.transition_from = {};
                view.transition_start = -1;
            } else {
                // Default: HUD scan in the Hardware-HUD colours (design, neon or custom).
                const auto style = style_of();
                const render::HudPalette palette = palette_now();
                out.frame = render::page_transition(view.transition_from, out.frame, progress, style, view.transition_dir,
                                                    palette.primary, palette.secondary,
                                                    render::transition_shade(palette.bg, palette.text));
                view.animating = true;
            }
        }
    };
    // The override never mutates the configured rotation or normal page index.
    const auto game_snapshot=game_?game_->snapshot():game::Snapshot{};
    const double m_game = mono();
    const auto& game_cfg=cfg_["game_mode"];
    // game_mode.target_displays: "all" = every view, "primary" = the first local output (the network output when it is the only one),
    // "network" = every Companion view, otherwise a layout ID (local output) or paired device ID.
    const bool primary_view_target = &view == &primary_view() || (phone && network_only_ && !companion_output_);
    const bool selected = runtime::game_target_matches(game_targets_, phone ? id : local_layout, phone, primary_view_target);
    const auto key=s(game_cfg,"view");
    auto document=game_snapshot.game && selected && key.starts_with("custom:")?custom::cached_view(cfg_path_.parent_path()/L"views",key.substr(7)):std::nullopt;
    auto content_frame=[&](const Image& source){Image content(area.w,area.h,Color{});if(source.w!=size.first || source.h!=size.second)return content;
        for(int y=0;y<area.h;++y)std::copy_n(source.px.begin()+size_t(y+area.y)*source.w+area.x,area.w,content.px.begin()+size_t(y)*area.w);return content;};
    if(document) {
        const bool entering=!view.game_active;
        const bool changed=entering || view.game_generation!=game_snapshot.generation;
        if(entering){view.transition_dir=1;view.game_entered=now;view.saved_switched=view.switched;view.saved_page=view.page;}
        if(changed){view.game_active=true;view.game_generation=game_snapshot.generation;
            if(b(game_cfg,"intro",true))view.game_intro.begin(content_frame(view.previous_frame),now,b(game_cfg,"reduce_motion"));else view.game_intro.reset();}
        const bool resizing=view.size!=size || view.area!=area;
        if(resizing && !entering){view.game_intro.reset();view.cycles.clear();view.fade_caches.clear();}
        view.step.exchange(0);
        {std::lock_guard lock(view.next_mu);view.page_request.clear();view.frame_next_requests.clear();view.frame_next_requests.swap(view.next_requests);}
        // Data notifications do not push an animating game view past the selected rate.
        if(dirty && !changed && !resizing && view.animating) {
            const double next_frame=pacing::earliest_next(view.cadence,view.last_render,1.0/animation_fps(cfg_));   // grid time, no drift
            if(now<next_frame){dirty=false;view.next_deadline=std::min(view.next_deadline,next_frame);}
        }
        if(!dirty && !changed && !resizing && now<view.next_deadline)return out;
        view.next_deadline=plugins::schedule::never;view.animating=false;
        std::lock_guard lock(render::mutex());
        auto pages=page_list(discord_?with_aliases(discord_->friends(),cfg_):std::vector<Friend>{},friends_?friends_->people():std::vector<Friend>{},renderers_for(area.w,area.h),phone,pages_override,&view,now,phone,view_layout,key);
        if(!pages.empty() && pages.front().custom_draw) {
            // draw() shares the existing keepout and arranged-touch transform.
            auto drawn=draw(pages,{{0,0,area.w,area.h}},0,size,area);
            out.frame=std::move(drawn.frame);out.taps=std::move(drawn.taps);
            if(view.game_intro.active(now)) {auto content=view.game_intro.draw(content_frame(out.frame),game_snapshot.logo,game_snapshot.game->name,now,
                                                 game::intro_colors(render::hud_palette(cfg_["system"],render::theme())));
                out.frame=device::compose_view(std::move(content),size,area,render::theme().bg);out.taps.clear();view.animating=true;}
            else apply_transition(changed, true);   // without the intro the game view sweeps in like a page (render lock held)
            view.next_deadline=std::min(view.next_deadline,view.animating?paced_deadline(view,now):now+1.);
            view.current={key};view.size=size;view.area=area;out.skipped=false;out.switched=changed;
            out.navigation={{"index",0},{"total",1},{"visible",1},{"current",view.current},{"can_step",false},{"game_mode",true}};
            view.last_render=now;view.previous_frame=out.frame;return out;
        }
    }
    bool leaving_game=false;   // the normal page sweeps back in over the game view
    if(view.game_active){leaving_game=true;view.game_active=false;view.transition_dir=-1;view.game_intro.reset();view.page=view.saved_page;view.switched=now-(view.game_entered-view.saved_switched);view.current.clear();dirty=true;}
    bool due = now - view.switched >= page_seconds;
    if (view.follow) due = false;
    // Eine gerade bediente Deck-Seite bleibt stehen.
    if (due && std::any_of(view.current.begin(), view.current.end(), [](const auto& k) { return k.starts_with("deck:"); }) &&
        deck_session_.held(!independent() ? std::string() : view_layout, now)) due = false;
    auto minute = clock_hhmm();
    // The animated HUD has its own per-output deadline. Leaving it in the
    // unconditional live path would redraw slower outputs on every monitor wake.
    bool live = std::count(view.current.begin(), view.current.end(), "system") > 0 &&
                !b(cfg_["system"], "hardware_hud");
    live = live || std::count(view.current.begin(),view.current.end(),"ai") > 0;
    for(const auto& key:view.current) if(key.starts_with("custom:")) {
        if(auto doc=custom::cached_view(cfg_path_.parent_path()/L"views",key.substr(7))) for(const auto& tile:doc->effective(!phone && lo && lo->index > 0 ? local_layout : id).tiles) if(tile.source=="ai" || tile.source=="system") live=true;
    }
    live = live && now - view.last_render >= .5;
    // Keep visible playback alive even when silent capture publishes no changes.
    // Otherwise the 3 s activity lease expires before the 4 s simulation delay.
    live = live || (now - view.last_render >= std::max(.1, 1.0 / animation_fps(cfg_)) && meter_ && spotify_ && spotify_->snapshot().playing &&
                    (std::count(view.current.begin(), view.current.end(), "spotify") > 0 ||
                     (meter_->active() && std::any_of(view.current.begin(),view.current.end(),[](const auto& key){return key.starts_with("custom:");}))));
    // Data notifications (e.g. audio levels) mark everything dirty. An animating
    // view still renders at most at the selected rate; navigation and resizes
    // are not delayed.
    bool navigation_pending = false;
    { std::lock_guard lk(view.next_mu); navigation_pending = !view.page_request.empty() || !view.next_requests.empty(); }
    if (dirty && !navigation_pending && view.animating && view.step == 0 && view.size == size && view.area == area) {
        const double next_frame = pacing::earliest_next(view.cadence, view.last_render, 1.0 / animation_fps(cfg_));   // grid time, not last_render + interval
        if (now < next_frame) { dirty = false; view.next_deadline = std::min(view.next_deadline, next_frame); }
    }
    const double m_live = mono();
    if (!plugins::schedule::should_render(dirty,due,live,view.step,view.size!=size || view.area!=area,view.minute!=minute,now,view.next_deadline)) return out;
    if (view.size!=size || view.area!=area) { for (auto& [plugin,zones]:view.cycles) plugins::schedule::reset(zones,false,true); view.fade_caches.clear(); }
    { std::lock_guard lk(view.next_mu); view.frame_next_requests.clear(); view.frame_next_requests.swap(view.next_requests); }
    view.next_deadline=plugins::schedule::never; view.animating=false;
    out.skipped = false;
    view.minute = minute;
    view.size = size;
    view.area = area;
    auto active = active_pages(phone, pages_override);
    std::vector<Friend> friends, people;
    if (discord_ && std::count(active.begin(), active.end(), "discord")) friends = with_aliases(discord_->friends(), cfg_);
    if (friends_) people = friends_->people();
    const double m_active = mono();
    LOGD("app", "Vorlauf: Profil %.1f, Spiel %.1f, Live %.1f, Seiten/Freunde %.1f ms", (m_profile - now) * 1000, (m_game - m_profile) * 1000, (m_live - m_game) * 1000, (m_active - m_live) * 1000);
    out.navigation = {{"index", 0}, {"total", 0}, {"visible", 0}, {"current", ojson::array()}, {"can_step", false}};
    double t_locked = now, t_pages = now, t_drawn = now;
    {
        std::lock_guard rl(render::mutex());
        t_locked = mono();
        // Bound cached renderer sets when a resizable window reports many intermediate sizes.
        if (sets_.size() > 16) sets_.clear();
        // A dedicated HUD system page uses the full width instead of automatic
        // side-by-side page cards, including on very wide case displays.
        const auto layout = [&](int count = 99) {
            return b(cfg_["system"], "hardware_hud") && active.size() == 1 && active.front() == "system"
                ? std::vector<render::Box>{{0, 0, area.w, area.h}}
                : render::tile_layout(area.w, area.h, count);
        };
        auto boxes = layout();
        const double t_layout = mono();
        auto pages = page_list(friends, people, renderers_for(boxes[0].w, boxes[0].h), phone, pages_override, &view, now, phone, view_layout);
        const double t_list1 = mono();
        int total = 0;
        for (auto& p : pages) total += p.n;
        double t_list2 = t_list1;
        if (0 < total && total < (int)boxes.size()) {
            boxes = layout(total);
            pages = page_list(friends, people, renderers_for(boxes[0].w, boxes[0].h), phone, pages_override, &view, now, phone, view_layout);
            total = 0; for (auto& p : pages) total += p.n;
            t_list2 = mono();
        }
        LOGD("app", "Seitenaufbau: Raster %.1f, Liste %.1f, zweite Liste %.1f ms", (t_layout - t_locked) * 1000, (t_list1 - t_layout) * 1000, (t_list2 - t_list1) * 1000);
        std::string requested;
        {std::lock_guard lk(view.next_mu);requested.swap(view.page_request);}
        int requested_index=-1,offset_requested=0;
        for(const auto& page:pages) {if(page.key==requested)requested_index=offset_requested;offset_requested+=page.n;}
        int step = view.step.exchange(0);
        if(requested_index>=0) {view.page=requested_index;view.switched=mono();step=0;due=false;}
        if (!total) {
            out.frame = device::compose_view(welcome({area.w, area.h}), size, area, render::theme().bg); view.current.clear(); view.cycles.clear(); view.fade_caches.clear();
            if (register_redraw) { std::lock_guard lk(mu_); redraw_ = [this, size, area] { return device::compose_view(welcome({area.w, area.h}), size, area, render::theme().bg); }; }
        } else {
            int cols = std::min((int)boxes.size(), total);
            if (due || step) {
                if (total > cols) {
                    out.switched = true;
                    view.transition_dir = step < 0 ? -1 : 1;
                    view.transition_manual = step != 0;
                    view.page = (((view.page + (step ? step : 1) * cols) % total) + total) % total;
                }
                view.switched = mono();
            }
            if (view.follow_switch) {   // display.sync: the first output turned the page
                view.follow_switch = false;
                if (total > cols) { out.switched = true; view.transition_dir = view.follow_dir; view.transition_manual = false; }
            }
            view.page = total > cols ? view.page % total : 0;
            int start = view.page;
            std::set<std::string> visible_plugins;
            int offset=0;
            for (auto& entry:pages) {
                bool visible=false;
                for (int i=0;i<cols;++i) { int index=(start+i)%total; if (index>=offset && index<offset+entry.n) visible=true; }
                if (visible && entry.prepare) { entry.prepare(entry); visible_plugins.insert(entry.key.substr(7)); }
                if(visible && entry.custom_draw)visible_plugins.insert(entry.key+"/");
                offset+=entry.n;
            }
            std::erase_if(view.cycles,[&](const auto& pair){return !visible_plugins.contains(pair.first) && std::none_of(visible_plugins.begin(),visible_plugins.end(),[&](const auto& key){return key.starts_with("custom:") && pair.first.starts_with(key);});});
            std::erase_if(view.fade_caches,[&](const auto& pair){return !visible_plugins.contains(pair.first) && std::none_of(visible_plugins.begin(),visible_plugins.end(),[&](const auto& key){return key.starts_with("custom:") && pair.first.starts_with(key);});});
            // Wechselfeld-Frames setzen nie out.switched; nur die bestehende Seitennavigation tut das.

            if (register_redraw) {
                std::lock_guard lk(mu_);
                redraw_ = [this, pages, boxes, start, size, area] { return draw(pages, boxes, start, size, area).frame; };
            }
            t_pages = mono();
            auto [f, keys, targets] = draw(pages, boxes, start, size, area);
            t_drawn = mono();
            // First frame at this size: draw every other built-in page once off-screen so the
            // first real switch to it does not pay one-time font/layout/bitmap costs (35-220 ms).
            // Plugin and custom pages are skipped: their draw functions advance zone cycles.
            if (view.warmed_size != size) {
                view.warmed_size = size;
                const double warm_start = mono();
                int index = 0;
                for (auto& entry : pages) {
                    for (int sub = 0; sub < entry.n; ++sub, ++index) {
                        if (std::count(keys.begin(), keys.end(), entry.key) || entry.plugin_draw || entry.custom_draw || entry.prepare) continue;
                        try {
                            auto& renderer = renderers_for(boxes[0].w, boxes[0].h);
                            if (entry.builtin_draw) (void)entry.builtin_draw(sub, renderer);
                            else if (entry.fn) (void)entry.fn(sub, renderer);
                        } catch (const std::exception& e) { LOGD("app", "Vorwärmen %s: %s", entry.key.c_str(), e.what()); }
                        break;   // one sub-page per entry is enough to warm its fonts and assets
                    }
                }
                LOGD("app", "Seiten vorgewärmt in %.1f ms (%dx%d)", (mono() - warm_start) * 1000, size.first, size.second);
            }
            out.frame = std::move(f); view.current = keys; out.taps = std::move(targets);
            out.navigation = {{"index", start}, {"total", total}, {"visible", cols}, {"current", keys}, {"can_step", total > cols}};
        }
    }
    apply_transition(out.switched || leaving_game);
    const bool hud_visible = b(cfg_["system"], "hardware_hud") &&
        std::count(view.current.begin(), view.current.end(), "system") > 0;
    view.animating = view.animating || hud_visible;
    if (view.animating) {
        const bool fast_output = phone || !lout || lout->is_monitor();
        if (fast_output || hud_visible || view.next_deadline == plugins::schedule::never)
            view.next_deadline = std::min(view.next_deadline, paced_deadline(view, now));
        // Serial plugin reveal/cut steps retain their measured transfer budget.
    }
    view.last_render = now;
    if (out.switched) view.switched = mono();
    view.render_ms = ewma(view.render_ms,(mono()-now)*1000);
    view.previous_frame=out.frame;
    LOGD("app", "Renderzeit %.1f ms (%s, %dx%d)", view.render_ms.value_or(0), phone ? "Companion" : "Primary", size.first, size.second);
    // Per-frame breakdown for smoothness work (debug log only): wait for the render lock,
    // page list, draw+compose, and the rest (state copies) of this frame.
    LOGD("app", "Bildzeit %.1f ms: Sperre %.1f, Seiten %.1f, Zeichnen %.1f, Rest %.1f (%s)", (mono() - now) * 1000,
         (t_locked - now) * 1000, (t_pages - t_locked) * 1000, (t_drawn - t_pages) * 1000, (mono() - std::max(t_drawn, t_locked)) * 1000,
         phone ? "Companion" : "Primary");
    return out;
}

void App::render_local(LocalOutput& lo, bool dirty) {
    auto& view = lo.view;
    const bool phone = companion_ && lo.out.get() == companion_;
    auto size = phone ? companion_->size() : lo.size;
    auto& settings = phone ? cfg_["companion"] : dp_;
    RenderOut r = render_core(view, size, settings.value("page_seconds", 15), phone, nullptr, dirty, lo.index == 0, {}, &lo);
    if (r.skipped) return;
    if (serial_local(lo)) {
        // Touch targets follow the frame the USB worker actually transferred;
        // a replaced (never sent) frame never publishes its targets.
        auto taps = std::make_shared<std::vector<touch::Tile>>(std::move(r.taps));
        output(lo, r.frame, r.switched, r.navigation, [this, &lo, taps, area = r.area] {
            std::lock_guard taps_lock(tap_mu_);
            touch::stabilize_plugins(*taps,lo.taps,mono()); lo.taps = std::move(*taps); lo.area = area;
        });
        return;
    }
    std::lock_guard lk(tap_mu_);
    output(lo, r.frame, r.switched, r.navigation); touch::stabilize_plugins(r.taps,lo.taps,mono()); lo.taps = std::move(r.taps); lo.area = r.area;
}

// Zweite Companion-Ausgabe neben den lokalen Ausgängen (companion_output_).
void App::render_secondary(bool dirty) {
    auto& view = companion_view_;
    auto size = companion_->size();
    RenderOut r = render_core(view, size, cfg_["companion"].value("page_seconds", 15), true, nullptr, dirty, false);
    if (r.skipped) return;
    std::lock_guard lk(tap_mu_);
    // Snapshot and its touch targets are published together.
    companion_output_->show(r.frame);
    touch::stabilize_plugins(r.taps,companion_taps_,mono());
    companion_taps_ = std::move(r.taps); companion_tap_area_ = r.area;
    std::lock_guard state(mu_);
    companion_frame_ = r.frame; companion_navigation_ = r.navigation;
}

// Alle lokalen Ausgänge nacheinander zeichnen. Jeder hat eigene Ansicht, Größe und Layout-ID; ein Fehler eines Ausgangs
// betrifft nur ihn. display.sync: die weiteren Ausgänge folgen der Seite des ersten (eigenes Layout je Ausgang).
void App::render_locals(bool dirty) {
    const bool indep = independent();
    const bool sync = sync_locals();
    for (auto& up : locals_) {
        LocalOutput& lo = *up;
        if (indep && !(lo.out && lo.out.get() != companion_)) continue;   // USB-Display/Bildschirm bleibt wie gehabt
        bool d = dirty;
        lo.view.follow = sync && lo.index > 0;
        if (lo.view.follow && !lo.view.game_active) {
            const auto& shared = primary_view();
            if (lo.view.page != shared.page) { d = true; lo.view.follow_switch = true; lo.view.follow_dir = shared.transition_dir; }
            lo.view.page = shared.page;
            lo.view.switched = shared.switched;
        }
        try {
            render_local(lo, d);
        } catch (const std::exception& e) {
            LOGE("app", "Ausgang %s: Zeichnen fehlgeschlagen: %s", lo.id.c_str(), e.what());
            if (lo.out) {
                lo.retry_at = mono() + 10;
                std::lock_guard lk(mu_);
                lo.ok = false;
                lo.error = std::string("Fehler: ") + e.what();
            }
        }
    }
}

// Unabhängiger Companion-Betrieb: jedes verbundene Gerät hat Ansicht, Größe und (optional) Seitenliste für sich.
void App::render_devices(bool dirty) {
    const auto ids = companion_->client_ids();
    const auto profiles=companion_->status();
    const double now = mono();
    const double seconds = cfg_["companion"].value("page_seconds", 15);
    bool first = true;
    for (const auto& id : ids) {
        DeviceState* d = nullptr;
        {
            std::lock_guard lk(dev_mu_);
            auto& slot = devices_[id];
            if (!slot) { slot = std::make_unique<DeviceState>(); slot->view.switched = now; }
            slot->last_seen = now;
            d = slot.get();   // bleibt gültig: nur dieser Thread löscht Einträge
        }
        auto own = independent()?companion_->device_pages(id):std::nullopt;
        std::pair<int, int> size;
        { std::lock_guard lk(dev_mu_); size = d->size.first > 0 ? d->size : companion_->size(); }
        bool tv=false;
        for(const auto& info:profiles["devices"]) if(info.value("id",std::string())==id) tv=info.value("tv",false);
        size=device::layout_size(size,tv);
        // Synchronisation betrifft die Companion-Seitenposition, nicht die USB-Ausgabe.
        const auto& shared=companion_output_?companion_view_:primary_view();
        const bool page_changed=!independent() && d->view.page!=shared.page;
        if(!independent() && !d->view.game_active) { d->view.page=shared.page;d->view.switched=shared.switched; }
        const double render_start = mono();
        RenderOut r = render_core(d->view, size, seconds, true, own ? &*own : nullptr, dirty || page_changed, false, id);
        if (r.skipped) { first = false; continue; }
        {
            std::lock_guard lk(dev_mu_);
            companion_->show_for(id, r.frame, r.navigation, d->view.animating ? animation_fps(cfg_) : 0,
                                 int64_t((mono() - render_start) * 1e6), r.transition);
            touch::stabilize_plugins(r.taps,d->taps,mono());
            d->area = r.area; d->taps = std::move(r.taps); d->navigation = r.navigation;
        }
        if (first) {   // Vorschau und Seitennavigation der Einstellungen folgen dem ersten Gerät
            std::lock_guard state(mu_);
            if (companion_output_) { companion_frame_ = r.frame; companion_navigation_ = r.navigation; }
            else { primary().frame = r.frame; primary().navigation = r.navigation; }
        }
        { std::lock_guard lk(dev_mu_); d->frame = std::move(r.frame); }   // last use: move instead of a 4-16 MB copy
        first = false;
    }
    std::vector<std::string> gone;
    {
        std::lock_guard lk(dev_mu_);
        for (auto& [id, d] : devices_) {
            if (std::find(ids.begin(),ids.end(),id)==ids.end()) {
                d->view.cycles.clear();d->view.fade_caches.clear();
                d->view.next_deadline=plugins::schedule::never;d->view.animating=false;
            }
            if (now - d->last_seen > 60) gone.push_back(id);
        }
        for (const auto& id : gone) devices_.erase(id);
    }
    for (const auto& id : gone) companion_->forget_device(id);
}

touch::PluginAccess App::plugin_access(const std::string& id) {
    auto installed=plugins_ ? plugins_->find(id) : std::nullopt;
    if(!installed) return {};
    return {installed->enabled,installed->links_allowed,installed->generation,installed->manifest.links};
}
void App::queue_custom_page(const std::string& page,bool phone,const std::string& device) {
    auto queue=[&](ViewState& view){std::lock_guard lk(view.next_mu);view.page_request=page;};
    if(phone && !device.empty() && device!="network") {
        std::lock_guard lk(dev_mu_);auto it=devices_.find(device);if(it==devices_.end())return;
        queue(independent()?it->second->view:(companion_output_?companion_view_:primary_view()));
    } else queue(phone?companion_view_:primary_view());
    mark_dirty();
}
void App::queue_plugin_next(ViewState& view,const touch::PluginDecision& decision) {
    std::lock_guard lk(view.next_mu);
    auto key=decision.plugin+"/"+decision.zone;
    if(view.next_requests.size()<8 && std::find(view.next_requests.begin(),view.next_requests.end(),key)==view.next_requests.end())
        view.next_requests.push_back(std::move(key));
}
void App::execute_plugin(const touch::PluginDecision& decision) {
    if(decision.kind==touch::PluginDecision::next) {mark_dirty();return;}
    if(decision.kind!=touch::PluginDecision::open_link) {LOGD("plugins","Plugin-Link verworfen (Prüfung)");return;}
    std::lock_guard lk(plugin_tap_mu_);
    bool opened=touch::plugin_dispatch(decision,mono(),plugin_last_open_,[this,&decision](const std::string& url) {
        auto grant=plugin_access(decision.plugin);
        plugins::Manifest manifest;manifest.links=grant.hosts;
        if(!grant.enabled || !grant.consent || grant.generation!=decision.generation || !plugins::tap_url_valid(url) || !plugins::link_allowed(manifest,url)) return false;
        return touch::open({{url,""}});
    });
    if(opened) LOGI("plugins","Plugin-Link geöffnet (Plugin, Block)");
    else LOGD("plugins","Plugin-Link verworfen (Rate oder Start)");
}
void App::device_tap(const std::string& id, int x, int y, int w, int h) {
    touch::PluginDecision plugin;
    touch::Targets targets;
    std::function<void()> action;
    bool have_target = false;
    {
        std::lock_guard lk(dev_mu_);
        auto it = devices_.find(id);
        if (it == devices_.end()) return;
        DeviceState& d = *it->second;
        if (d.frame.empty() || d.frame.w != w || d.frame.h != h) return;   // veraltete Koordinaten verwerfen
        auto tap = device::resolve_tap(d.area, x, y);
        if (tap.blocked) return;
        plugin=touch::plugin_decide(d.taps,x,y,mono(),1.0,[this](const auto& id){return plugin_access(id);});
        if(plugin.kind==touch::PluginDecision::next) queue_plugin_next(d.view,plugin);
        if(plugin.kind==touch::PluginDecision::none) {
            if (auto* a = touch::action_at(d.taps, x, y)) action = *a;
            else if (auto selected = touch::at(d.taps, x, y)) { targets = *selected; have_target = true; }
            else { if(independent()) d.view.step += tap.step;else (companion_output_?companion_view_:primary_view()).step+=tap.step; }   // wie sonst: links = zurück, sonst weiter
        }
    }
    if(plugin.kind!=touch::PluginDecision::none) {execute_plugin(plugin);return;}
    if (action) { deck::TapScope scope({false, id}); action(); return; }
    if (have_target) { if (!touch::open(targets)) LOGW("app", "Touch-Ziel nicht geöffnet: keine passende App oder Start fehlgeschlagen"); return; }
    mark_dirty();
}
// A detected game whose target displays are not connected would silently show nothing
// (e.g. the phone was re-paired and got a new ID): say so once per game. Satisfied as soon as one target is reachable.
void App::check_game_targets() {
    if (!game_ || !b(cfg_["game_mode"], "enabled")) return;
    const auto g = game_->snapshot();
    if (!g.game || g.generation == game_target_checked_) return;
    std::vector<runtime::LocalState> locals;
    {
        std::lock_guard lk(mu_);
        for (const auto& lo : locals_)
            if (lo->out && lo->out.get() != companion_) locals.push_back({layout_id_of(*lo), lo->ok});
    }
    const auto clients = companion_ ? companion_->client_ids() : std::vector<std::string>{};
    const auto missing = runtime::unreachable_targets(game_targets_, locals, clients);
    if (missing.empty()) return;   // re-checked every loop while the game runs; reported once per game when unreachable
    game_target_checked_ = g.generation;
    std::string list;
    for (const auto& t : missing) list += (list.empty() ? "" : ", ") + t;
    if (runtime::targets_satisfied(game_targets_, locals, clients))
        LOGI("game", "Game-Mode: %s erkannt; nicht verbundene Ziel-Displays: %s (die übrigen Ziele zeigen die Spielansicht)", g.game->name.c_str(), list.c_str());
    else
        LOGW("game", "Game-Mode: %s erkannt, aber Ziel-Display %s ist nicht verbunden (neu gekoppelt? In den Einstellungen unter Game-Mode das Ziel-Display neu wählen)",
             g.game->name.c_str(), list.c_str());
}

// Ein Durchlauf der Anzeigeschleife ohne Warten: Verbindungen, Zeichnen aller Ausgänge, Spielziel-Prüfung.
void App::display_step(bool dirty) {
    service_outputs();
    if (companion_output_ && !companion_output_->running() && mono() >= companion_try_) {
        try { companion_output_->connect(); }
        catch (const std::exception& e) { LOGW("app", "Companion: %s", e.what()); }
        companion_try_ = mono() + 30;
    }
    const bool indep = independent();
    if (companion_) companion_->set_independent(true);
    if (indep != was_independent_) {   // Betriebsart gewechselt: alles neu zeichnen
        was_independent_ = indep;
        dirty = true;
        for (auto& lo : locals_) lo->view.size = {0, 0};
        companion_view_.size = {0, 0};
        std::vector<std::string> ids;
        { std::lock_guard lk(dev_mu_); for (auto& [id, d] : devices_) ids.push_back(id); devices_.clear(); }
        for (const auto& id : ids) companion_->forget_device(id);
    }
    render_locals(dirty);
    if (!indep && companion_output_) render_secondary(dirty);
    if (companion_) render_devices(dirty);
    check_game_targets();
}

void App::tick_for_test(bool dirty) {
    display_thread_ = std::this_thread::get_id();
    display_step(dirty);
}

bool App::wait_outputs_idle_for_test(double seconds) {
    const double end = mono() + seconds;
    for (;;) {
        bool busy = false;
        for (auto& lo : locals_) busy = busy || (lo->pump && lo->pump->busy());
        if (!busy) return true;
        if (mono() >= end) return false;
        Sleep(2);
    }
}

void App::display_loop() {
    bool timer_boost = false;
    struct TimerRelease { bool& on; ~TimerRelease() { if (on) timeEndPeriod(1); } } timer_release{timer_boost};
    display_thread_ = std::this_thread::get_id();
    {   // Windows 11 may ignore timeBeginPeriod for processes without a visible window (tray app); opt out of that
        // timer-resolution throttling so the 1 ms request below is honoured. Fails harmlessly on older systems.
        struct PowerThrottling { ULONG Version; ULONG ControlMask; ULONG StateMask; } state{1, 0x4 /* IGNORE_TIMER_RESOLUTION */, 0};
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof state);
    }
    if (!locals_.empty()) service_outputs();   // erste Verbindungen noch vor dem ersten Bild anstoßen
    double wait_deadline = plugins::schedule::never;
    while (!stop_) {
        bool dirty;
        {
            std::unique_lock lk(mu_);
            if (wait_deadline == plugins::schedule::never)
                cv_.wait_for(lk, std::chrono::seconds(1), [&] { return dirty_ || stop_; });
            else cv_.wait_for(lk, std::chrono::duration<double>(std::max(0.0,std::min(1.0,wait_deadline-mono()))), [&] { return dirty_ || stop_; });
            dirty = dirty_;
            dirty_ = false;
        }
        if (stop_) break;
        display_step(dirty);
        const bool indep = independent();
        std::vector<double> deadlines;
        bool animating=false;
        for (const auto& lo : locals_)
            if (!indep || (lo->out && lo->out.get()!=companion_)) { deadlines.push_back(lo->view.next_deadline); animating=animating || lo->view.animating; }
        if (!indep && companion_output_) { deadlines.push_back(companion_view_.next_deadline); animating=animating || companion_view_.animating; }
        { std::lock_guard lk(dev_mu_); for (const auto& [id,d]:devices_) if (companion_) { deadlines.push_back(d->view.next_deadline); animating=animating || d->view.animating; } }
        bool metering=meter_ && meter_->active() && (meter_->available() || meter_->simulated());
        auto wake=plugins::schedule::wake_at(mono(),deadlines,animating,metering);
        // Windows waits (Sleep, condition variables) default to a ~15.6 ms tick: a 60 fps
        // deadline then slips to every second tick (about 32 fps). Raise the timer
        // resolution only while something animates (process-local on Windows 11).
        if (animating != timer_boost) {
            if (animating) timeBeginPeriod(1); else timeEndPeriod(1);
            timer_boost = animating;
        }
        if (animating) {
            // Animated views share the selected rate; static views retain
            // their own polling cadence even when another output wakes early.
            const double clock = mono();
            double rest = std::min(wake.min_gap, .5 / animation_fps(cfg_));
            for (const double deadline : deadlines)
                if (deadline != plugins::schedule::never) rest = std::min(rest, std::max(.001, deadline - clock));
            const double rest_until = clock + rest;
            while (!stop_) {
                const int remaining = int(std::ceil((rest_until - mono()) * 1000));
                if (remaining <= 0) break;
                Sleep(DWORD(std::min(50, remaining)));
            }
        } else {
            for (int i=0;i<int(std::lround(wake.min_gap/.05)) && !stop_;++i) Sleep(50);
        }
        wait_deadline=std::all_of(deadlines.begin(),deadlines.end(),[](double d){return d==plugins::schedule::never;})
            ? plugins::schedule::never : plugins::schedule::wake_at(mono(),deadlines,animating,metering).wait_until;
    }
}

void App::show_settings() { if (show_settings_callback_) show_settings_callback_(); }

bool App::open_item_at(int x, int y) { return open_item_at_local(primary(), x, y); }

bool App::open_item_at_local(LocalOutput& lo, int x, int y) {
    if (!touch_on(lo)) return false;
    return tap_at(x, y, false, 0, 0, &lo);
}

void App::companion_tap(int x, int y, int w, int h) {
    tap_at(x, y, companion_output_ != nullptr, w, h);
}

bool App::tap_at(int x, int y, bool secondary, int w, int h, LocalOutput* lo) {
    if (!lo) lo = &primary();
    touch::PluginDecision plugin;
    touch::Targets targets;
    std::function<void()> action;
    int step = 0;
    {
        std::lock_guard lk(tap_mu_);
        if (w > 0) {
            auto image = last_frame(secondary);
            if (!image || image->w != w || image->h != h) return true;
        }
        const auto tap = device::resolve_tap(secondary ? companion_tap_area_ : lo->area, x, y);
        if (tap.blocked) return true;
        const auto& tiles=secondary ? companion_taps_ : lo->taps;
        plugin=touch::plugin_decide(tiles,x,y,mono(),w>0 ? 1.0 : .3,[this](const auto& id){return plugin_access(id);});
        if(plugin.kind==touch::PluginDecision::next) queue_plugin_next(secondary ? companion_view_ : lo->view,plugin);
        if(plugin.kind==touch::PluginDecision::none)
            if (auto* a = touch::action_at(tiles,x,y)) action = *a;
        if (!action && plugin.kind==touch::PluginDecision::none) {
            auto selected = touch::at(tiles, x, y);
            if (!selected) step = tap.step;
            else targets = *selected;
        }
    }
    if(plugin.kind!=touch::PluginDecision::none) {execute_plugin(plugin);return true;}
    if (step) { if (secondary || lo->index == 0) step_page(step, secondary); else step_local(lo->index, step); return true; }
    if (action) {
        // w > 0: Tipp aus der Companion-App ohne Geräte-ID; sonst Touch am PC.
        deck::TapScope scope({w == 0, {}});
        action();
        return true;   // Schalter angetippt: nicht zusätzlich die Seite wechseln
    }
    bool opened = touch::open(targets);
    if (opened) LOGI("app", "Touch-Ziel an Browser/Chat-App übergeben");
    else LOGW("app", "Touch-Ziel nicht geöffnet: keine passende App oder Start fehlgeschlagen");
    return true;  // Tipp verbraucht, auch bei Startfehler nicht unvermittelt die Seite wechseln
}

bool App::setup_touch() {
    for (auto& lo : locals_)
        if (auto* mon = dynamic_cast<MonitorDisplay*>(lo->out.get())) return mon->setup_touch();
    return open_touch_setup();
}

void App::run() {
    for (auto& up : locals_) {
        LocalOutput* lo = up.get();
        if (auto* mon = dynamic_cast<MonitorDisplay*>(lo->out.get())) {
            mon->on_step = [this, lo](int d) { step_local(lo->index, d); };
            mon->on_tap = [this, lo](int x, int y) { return open_item_at_local(*lo, x, y); };
        }
    }
    {
        auto platform = deck::windows_platform();
        platform.home_assistant = [this](const std::string& entity) { if (ha_) ha_->request_toggle(entity); };
        deck_runner_ = std::make_unique<deck::Runner>(std::move(platform));
    }
    if (companion_) {
        companion_->on_tap = [this](int x, int y, int w, int h) { companion_tap(x, y, w, h); };
        companion_->on_swipe = [this](int d) { step_page(d, true); };
        companion_->on_resize = [this] { mark_dirty(); };
        companion_->on_device_tap = [this](const std::string& id, int x, int y, int w, int h) { device_tap(id, x, y, w, h); };
        companion_->on_device_swipe = [this](const std::string& id, int d) {
            if(!independent()) {step_page(d,true);return;}
            { std::lock_guard lk(dev_mu_); if (auto it = devices_.find(id); it != devices_.end()) it->second->view.step += d; }
            mark_dirty();
        };
        companion_->on_device_resize = [this](const std::string& id, int w, int h) {
            { std::lock_guard lk(dev_mu_); auto& slot = devices_[id]; if (!slot) { slot = std::make_unique<DeviceState>(); slot->view.switched = mono(); } slot->size = {w, h}; slot->last_seen = mono(); }
            mark_dirty();
        };
        companion_->on_device_pages = [this](const std::string&) { mark_dirty(); };
    }
    if (sys_) sys_->start();
    if (game_) game_->start();
    auto dirty = [this] { mark_dirty(); };
    if (bf6_) bf6_->start(dirty);
    if (rss_) rss_->start(dirty);
    if (streaming_) streaming_->start(dirty);
    if (football_) football_->start(dirty);
    if (ha_) ha_->start();
    if (spotify_) spotify_->start();
    if (meter_) meter_->start();
    if (discord_) discord_->start();
    if (friends_) friends_->start();
    // The network transport runs on one owned worker, never in rendering or
    // settings callbacks. Store generations reject a response after revoke,
    // disable, removal or manifest replacement.
    std::jthread plugin_worker;
    if (plugins_) plugin_worker = std::jthread([this](std::stop_token stop) {
        plugins::Transport transport;
        uint64_t settings_revision = plugin_settings_revision_.load();
        while (!stop.stop_requested()) {
            if (auto revision = plugin_settings_revision_.load(); revision != settings_revision) {
                settings_revision = revision;
                transport.clear();
            }
            for (const auto& entry : plugins_->entries()) {
                if (stop.stop_requested()) break;
                if (!entry.enabled || entry.manifest.sources.empty()) continue;
                plugins::SourceData data;
                auto settings = plugin_settings_ ? plugin_settings_->runtime_values(entry.manifest)
                    : plugins::SettingsValuesResult{};
                if (settings) data = transport.collect(*plugins_, entry.manifest.id, *settings.values,
                    [this, settings_revision, stop] {
                        return !stop.stop_requested() && plugin_settings_revision_.load() == settings_revision;
                    });
                if (stop.stop_requested() || plugin_settings_revision_.load() != settings_revision) continue;
                auto current = plugins_->find(entry.manifest.id);
                if (!current || !current->enabled || current->generation != entry.generation) continue;
                bool changed = false;
                {
                    std::lock_guard lk(plugin_data_mu_);
                    auto& snapshot = plugin_data_[entry.manifest.id];
                    changed = snapshot.generation != entry.generation ||
                              snapshot.settings_revision != settings_revision || snapshot.data != data;
                    snapshot.generation = entry.generation;
                    snapshot.settings_revision = settings_revision;
                    snapshot.data = std::move(data);
                }
                if (changed) mark_dirty();
            }
            for (int i = 0; i < 10 && !stop.stop_requested(); ++i) Sleep(100);
        }
    });
    std::unique_ptr<NativeSettings> native_settings;
    std::unique_ptr<SettingsServer> server;
    std::jthread store_worker;
    if (b(cfg_["ui"], "enabled", true)) {
        NativePluginActions actions;
        actions.list = [this] {
            std::vector<NativePluginEntry> result;
            if (!plugins_) return result;
            for (const auto& installed : plugins_->entries()) {
                NativePluginEntry item;
                item.id = installed.manifest.id;
                item.name = installed.manifest.name;
                item.version = installed.manifest.version;
                item.enabled = installed.enabled;
                item.links = installed.manifest.links; item.links_allowed = installed.links_allowed;
                std::set<std::string> hosts, setting_keys;
                for (const auto& source : installed.manifest.sources) {
                    hosts.insert(source.host);
                    setting_keys.insert(source.setting_keys.begin(), source.setting_keys.end());
                }
                item.hosts.assign(hosts.begin(), hosts.end());
                item.consented_hosts.assign(installed.consented_hosts.begin(), installed.consented_hosts.end());
                item.setting_keys.assign(setting_keys.begin(), setting_keys.end());
                const auto public_settings = plugin_settings_view(installed.manifest.id);
                const auto values = public_settings.value("values", ojson::object());
                const auto secrets = public_settings.value("secrets", ojson::object());
                for (const auto& setting : installed.manifest.settings) {
                    NativePluginSetting field;
                    field.key = setting.key;
                    field.label = setting.label;
                    field.type = setting.type;
                    field.required = setting.required;
                    if (setting.type == "secret") field.secret_set = secrets.value(setting.key, false);
                    else if (values.contains(setting.key)) {
                        const auto& value = values.at(setting.key);
                        field.value = value.is_string() ? value.get<std::string>() : value.dump();
                    }
                    item.settings.push_back(std::move(field));
                }
                result.push_back(std::move(item));
            }
            return result;
        };
        actions.import_manifest = [this](const std::filesystem::path& path) {
            std::error_code ec;
            auto length = std::filesystem::file_size(path, ec);
            if (ec || length > plugins::manifest_limit) throw std::runtime_error("Manifest ist nicht lesbar oder zu groß.");
            std::ifstream file(path, std::ios::binary);
            if (!file) throw std::runtime_error("Manifest konnte nicht geöffnet werden.");
            std::string content(static_cast<size_t>(length), '\0');
            if (!file.read(content.data(), static_cast<std::streamsize>(content.size())))
                throw std::runtime_error("Manifest konnte nicht gelesen werden.");
            std::string error;
            if (!plugin_import(content, error)) throw std::runtime_error(error);
        };
        actions.set_enabled = [this](const std::string& id, bool enabled) {
            std::string error;
            if (!plugin_set_enabled(id, enabled, error)) throw std::runtime_error(error);
        };
        actions.set_host_consent = [this](const std::string& id, const std::string& host, bool allowed) {
            std::string error;
            if (!plugin_set_host_consent(id, host, allowed, error)) throw std::runtime_error(error);
        };
        actions.set_link_consent = [this](const std::string& id,bool allowed) {
            std::string error; if(!plugin_set_link_consent(id,allowed,error)) throw std::runtime_error(error);
        };
        actions.editor_intro_seen=[this]{std::error_code ec;return std::filesystem::exists(cfg_path_.parent_path()/L"layouts"/L"editor-intro.done",ec);};
        actions.editor_intro_done=[this]{
            std::error_code ec;std::filesystem::create_directories(cfg_path_.parent_path()/L"layouts",ec);
            std::ofstream(cfg_path_.parent_path()/L"layouts"/L"editor-intro.done")<<"1\n";
        };
        actions.layout_displays=[this]{return layout_displays();};
        actions.layout_device_tv=[this](const std::string& id,bool tv) {
            if(!companion_ || !companion_->set_device_tv(id,tv)) throw std::runtime_error("Device is not available.");
            mark_dirty();
        };
        actions.device_layout_get=[this](bool built,const std::string& key,const std::string& device) {
            return built?builtin_layout_get(key,device):plugins_?plugins_->arrangement_get(key,device):plugins::Json();
        };
        actions.device_layout_apply=[this](bool built,const std::string& key,const std::string& device,const nlohmann::json& overlay) {
            if(built) builtin_layout_apply(key,overlay,device);
            else {if(!plugins_) throw std::runtime_error("Plugin unavailable.");auto result=plugins_->set_arrangement(key,overlay.dump(),device);if(!result) throw std::runtime_error(result.error);mark_dirty();}
        };
        actions.device_layout_reset=[this](bool built,const std::string& key,const std::string& device) {
            if(built) builtin_layout_reset(key,device);
            else {if(!plugins_) throw std::runtime_error("Plugin unavailable.");auto result=plugins_->clear_arrangement(key,device);if(!result) throw std::runtime_error(result.error);mark_dirty();}
        };
        actions.builtin_layout_get=[this](const std::string& key){return builtin_layout_get(key);};
        actions.builtin_layout_apply=[this](const std::string& key,const nlohmann::json& overlay){builtin_layout_apply(key,overlay);};
        actions.builtin_layout_reset=[this](const std::string& key){builtin_layout_reset(key);};
        actions.arrangement_get = [this](const std::string& id) {
            auto result = plugins_ ? plugins_->arrangement_get(id) : plugins::Json();
            if (result.is_null()) throw std::runtime_error("layout:Plugin is not available.");
            return result;
        };
        actions.arrangement_apply = [this](const std::string& id, const nlohmann::json& overlay) {
            if (!plugins_) throw std::runtime_error("layout:Plugin library is not available.");
            auto result = plugins_->set_arrangement(id, overlay.dump());
            if (!result) throw std::runtime_error("layout:"+result.error);
            mark_dirty();
        };
        actions.arrangement_reset = [this](const std::string& id) {
            if (!plugins_) throw std::runtime_error("layout:Plugin library is not available.");
            auto result = plugins_->clear_arrangement(id);
            if (!result) throw std::runtime_error("layout:"+result.error);
            mark_dirty();
        };
        actions.save_settings = [this](const std::string& id, const nlohmann::json& patch) {
            std::string error;
            if (!plugin_save_settings(id, ojson::parse(patch.dump()), error)) throw std::runtime_error(error);
        };
        actions.remove = [this](const std::string& id) {
            std::string error;
            if (!plugin_remove(id, error)) throw std::runtime_error(error);
        };
        // Plugin store client. Stays idle without the pinned production key, with the switch off, or offline.
        struct StoreClient {
            std::mutex mu;
            std::optional<plugins::catalog::Catalog> catalog;
            bool created = false;
            long long last_refresh = 0;
            std::string state = "offline", message;
            bool from_cache = false;
        };
        auto store_client = std::make_shared<StoreClient>();
        const auto store_dir = cfg_path_.parent_path() / L"plugin-store";
        auto store_enabled = [this] { return b(cfg()["ui"], "plugin_store", true); };
        auto store_ensure = [store_dir](StoreClient& c) { // caller holds c.mu
            if (c.created) return;
            c.created = true;
            c.catalog = plugins::catalog::Catalog::from_pinned_key(store_dir, plugins::catalog::public_https_fetcher(), VERSION);
            if (c.catalog && c.catalog->index()) { c.state = "available"; c.from_cache = true; }
        };
        auto store_snapshot = [this, store_client, store_enabled, store_ensure](const std::string& search, const std::string& category) {
            NativeStoreState out;
            if (!store_enabled()) { out.state = "disabled"; return out; }
            std::lock_guard lk(store_client->mu);
            store_ensure(*store_client);
            if (!store_client->catalog) { out.state = "unavailable"; return out; }
            out.state = store_client->state;
            out.from_cache = store_client->from_cache;
            out.message = store_client->message;
            const auto installed = plugins_ ? plugins_->entries() : std::vector<plugins::Installed>{};
            for (const auto& card : store_client->catalog->list({search, category, false}, installed)) {
                NativeStoreCard c;
                const auto& e = card.entry;
                c.id = e.id; c.name = e.name; c.description = e.description; c.version = e.version; c.author = e.author;
                c.license = e.license; c.category = e.category; c.min_app_version = e.min_app_version; c.hosts = e.hosts;
                c.installed_version = card.installed_version; c.new_hosts = card.new_hosts;
                c.has_preview = store_client->catalog->has_preview(e.id);
                switch (card.status) {
                    case plugins::catalog::Status::installed: c.status = "installed"; break;
                    case plugins::catalog::Status::update_available: c.status = "update_available"; break;
                    case plugins::catalog::Status::unsupported: c.status = "unsupported"; break;
                    case plugins::catalog::Status::revoked: c.status = "revoked"; break;
                    default: c.status = "not_installed"; break;
                }
                out.cards.push_back(std::move(c));
            }
            // Themes (signed themes.json): "installed" = a local theme with the same name exists
            {
                std::set<std::string> local_names;
                for (const auto& t : theme::Store().list()) local_names.insert(t.name);
                for (const auto& tc : store_client->catalog->list_themes(search, {})) {
                    NativeThemeCard t;
                    t.id = tc.entry.id; t.name = tc.entry.name; t.description = tc.entry.description; t.version = tc.entry.version;
                    t.author = tc.entry.author; t.license = tc.entry.license;
                    t.status = local_names.count(t.name) ? "installed" : "not_installed";
                    out.themes.push_back(std::move(t));
                }
            }
            return out;
        };
        actions.store_list = store_snapshot;
        actions.store_refresh = [this, store_client, store_enabled, store_ensure, store_snapshot](bool force) {
            if (store_enabled()) {
                std::lock_guard lk(store_client->mu);
                store_ensure(*store_client);
                const long long now = static_cast<long long>(std::time(nullptr));
                const bool due = now - store_client->last_refresh >= (force ? 60 : 24 * 3600);
                if (store_client->catalog && due) {
                    const auto result = store_client->catalog->refresh();
                    store_client->last_refresh = now;
                    store_client->from_cache = result.from_cache;
                    store_client->message = result.error;
                    const bool have_index = store_client->catalog->index().has_value();
                    store_client->state = result.state == plugins::catalog::Availability::invalid ? "invalid"
                        : (result.state == plugins::catalog::Availability::available || have_index) ? "available" : "offline";
                    // Revoked plugins are switched off after every attempt, including offline ones (cached list).
                    if (plugins_ && !store_client->catalog->enforce_revocations(*plugins_).empty()) mark_dirty();
                }
            }
            return store_snapshot("", "");
        };
        actions.store_preview = [store_client, store_enabled](const std::string& id) -> std::string {
            if (!store_enabled()) return {};
            std::lock_guard lk(store_client->mu);
            if (!store_client->catalog) return {};
            return store_client->catalog->preview(id).value_or(std::string());
        };
        actions.store_theme_install = [store_client, store_enabled](const std::string& id) {
            if (!store_enabled()) throw std::runtime_error("Der Plugin-Store ist ausgeschaltet.");
            std::lock_guard lk(store_client->mu);
            if (!store_client->catalog) throw std::runtime_error("Der Plugin-Store ist nicht verfügbar.");
            std::string error;
            const auto result = store_client->catalog->install_theme(id, [&error](std::string_view bytes) {
                plugins::StoreResult out;
                out.ok = theme::Store().import_text(std::string(bytes), error).has_value();   // prüft nochmals streng und speichert atomar
                out.error = error;
                return out;
            });
            if (!result) throw std::runtime_error(result.error.empty() ? "Theme-Installation fehlgeschlagen." : result.error);
        };
        actions.store_install = [this, store_client](const std::string& id) {
            std::lock_guard lk(store_client->mu);
            if (!store_client->catalog || !plugins_) throw std::runtime_error("Der Plugin-Store ist nicht verfügbar.");
            std::string error;
            const auto result = store_client->catalog->install(*plugins_, id, [this, &error](std::string_view bytes, bool force_disabled) {
                plugins::StoreResult out;
                out.ok = plugin_import(bytes, error, force_disabled);
                out.error = error;
                return out;
            });
            if (!result) throw std::runtime_error(result.error.empty() ? "Installation fehlgeschlagen." : result.error);
        };
        // Background sync: first after 30 s, then hourly; the callback itself limits real fetches to once a day.
        if (actions.store_refresh) {
            store_worker = std::jthread([refresh = actions.store_refresh](std::stop_token stop) {
                for (int i = 0; i < 300 && !stop.stop_requested(); ++i) Sleep(100);
                while (!stop.stop_requested()) {
                    try { refresh(false); } catch (...) {}
                    for (int i = 0; i < 36000 && !stop.stop_requested(); ++i) Sleep(100);
                }
            });
        }
        try { native_settings = std::make_unique<NativeSettings>(*this, std::move(actions)); }
        catch (const std::exception& error) { LOGE("settings", "Native UI konnte nicht gestartet werden: %s", error.what()); }
        catch (...) { LOGE("settings", "Native UI konnte nicht gestartet werden: unbekannter Fehler"); }
        show_settings_callback_ = [&native_settings] {
            if (native_settings) native_settings->show();
            else MessageBoxW(nullptr,
                i18n::lang() == "en" ? L"Native settings could not be opened. See the ScreenBuddy log for details."
                                     : L"Die nativen Einstellungen konnten nicht geöffnet werden. Einzelheiten stehen im ScreenBuddy-Protokoll.",
                L"ScreenBuddy", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
        };
        // The loopback API and embedded guide are independent of the native settings window.
        server = std::make_unique<SettingsServer>(*this, [this] { show_settings(); });
        if (!server->start()) server.reset();
        if (show_settings_on_start_) show_settings();
    }
    Tray tray(
        "ScreenBuddy",
        [this] { show_settings(); },
        [this] { request_restart(); }, [this] { request_stop(); });
    // Bebilderte Anleitung im Standardbrowser, unabhängig vom Einstellungsfenster
    int guide_port = cfg_["ui"].value("port", 8765);
    tray.on_guide = [guide_port] {
        std::wstring url = L"http://127.0.0.1:" + std::to_wstring(guide_port) + L"/anleitung?lang=" + widen(i18n::lang());
        ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    tray.on_balloon = [this] { show_settings(); };
    tray.on_system_theme = [this] { system_theme_changed(); };
    tray.start();
    {
        std::lock_guard lk(notify_mu_);
        tray_ = &tray;
    }
    if (update_) update_->start();
    display_loop();
    // Finish an in-flight USB transfer before services (meter) stop and before screen off/close.
    stop_pumps();
    plugin_worker.request_stop();
    if (plugin_worker.joinable()) plugin_worker.join();
    store_worker.request_stop();
    if (store_worker.joinable()) store_worker.join();
    if (update_) update_->stop();
    {
        std::lock_guard lk(notify_mu_);
        tray_ = nullptr;
    }
    tray.stop();
    // War das Einstellungsfenster beim Neustart offen (z. B. nach dem Speichern), öffnet es die neue Instanz wieder
    settings_open_at_exit_ = native_settings && native_settings->visible();
    if (server) server->stop();
    if (companion_output_) {
        if (b(dp_, "screen_off_on_exit", true) && !restart_) companion_output_->screen_off();
        companion_output_->close();
    }
    show_settings_callback_ = {};
    native_settings.reset();
    if (friends_) friends_->stop();
    if (ha_) ha_->stop();
    if (meter_) meter_->stop();
    if (spotify_) spotify_->stop();
    if (discord_) discord_->stop();
    if (bf6_) bf6_->stop();
    if (rss_) rss_->stop();
    if (streaming_) streaming_->stop();
    if (football_) football_->stop();
    if (game_) game_->stop();
    if (sys_) sys_->stop();
    for (auto& lo : locals_) {
        if (!lo->out) continue;
        if (b(dp_, "screen_off_on_exit", true) && !restart_) {
            try {
                lo->out->screen_off();
            } catch (...) {
            }
        }
        lo->out->close();
    }
}

}  // namespace fl
