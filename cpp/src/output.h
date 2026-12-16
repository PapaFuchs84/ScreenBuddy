// © 2026 FuchsLabs
// Ausgabe der fertigen Bilder: 3,5"-USB-Display (seriell) oder ein normaler Bildschirm als Vollbildfenster.
#pragma once

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "config.h"
#include "gfx.h"
#include "companion_transition.h"

namespace fl {
namespace device { struct Insets; }

struct TransferStats { std::optional<double> bytes_per_second; double last_seconds = 0; };
inline double ewma(std::optional<double> old, double sample, double alpha = 0.3) { return old ? *old + alpha * (sample - *old) : sample; }
inline void record_transfer(TransferStats& stats, int rows, int width, double seconds, bool partial) {
    if (rows <= 0 || width <= 0 || seconds <= 0) return;
    stats.last_seconds = seconds;
    if (partial && rows >= 8) stats.bytes_per_second = ewma(stats.bytes_per_second,double(rows)*width*2/seconds);
}
std::vector<std::pair<int,int>> changed_bands(const Image& old, const Image& next, int band = 8);

class Output {
public:
    virtual ~Output() = default;
    virtual std::pair<int, int> size() const = 0;
    virtual void connect() = 0;               // wirft std::runtime_error mit verständlicher Meldung
    virtual int show(const Image& frame) = 0;  // Rückgabe: übertragene Zeilen
    virtual void invalidate() = 0;            // nächstes Bild komplett senden
    virtual void screen_off() = 0;
    virtual void close() = 0;
    // Bricht ein laufendes oder späteres connect() ab (Beenden); ohne Warten, aus jedem Thread. Standard: nichts zu tun.
    virtual void request_stop() {}
    virtual TransferStats transfer() const { return {}; }
    virtual bool is_monitor() const { return false; }
    virtual std::string layout_id() const { return {}; }
    virtual std::string layout_name() const { return {}; }
};

enum class Orientation { Portrait = 0, ReversePortrait = 1, Landscape = 2, ReverseLandscape = 3 };

// 3,5"-USB-Display (480 × 320, Hardware-Revision A): USB-CDC-Serial, 115200 Baud, RGB565 little-endian
class SerialDisplay : public Output {
public:
    // exclude: Anschlüsse, die andere Einträge fest konfiguriert haben; AUTO überspringt sie und alle bereits belegten.
    SerialDisplay(std::string port, Orientation o, int brightness, bool reset_on_start, std::vector<std::string> exclude = {});
    ~SerialDisplay() override;
    std::pair<int, int> size() const override;
    void connect() override;
    int show(const Image& frame) override;
    void invalidate() override;
    void screen_off() override;
    void close() override;
    // Lässt open()/connect() in <= 100 ms mit std::runtime_error enden (Wartezeiten in kleinen Schritten); bleibt gesetzt.
    void request_stop() override { stop_.store(true); }

    // Readable while a transfer holds mu_ (the display loop must not wait for USB).
    TransferStats transfer() const override { std::lock_guard lk(info_mu_); return stats_; }
    std::string layout_id() const override { std::lock_guard lk(info_mu_); return port_id_; }
    std::string layout_name() const override { std::lock_guard lk(info_mu_);return "USB-Display · "+resolved_port_; }
    static std::optional<std::string> find_port();            // erster Treffer
    static std::vector<std::string> find_ports();             // alle angeschlossenen Displays (COM-Namen)
    static std::string rgb565le(const Image& img, int y0, int y1);

private:
    void open(int attempts = 15);
    void close_port();
    bool wait_ms(int ms);   // schlafen in 100-ms-Schritten; false, wenn request_stop() gesetzt wurde
    void write(const std::string& data);
    void hello();
    void set_brightness(int level);
    void set_orientation();
    void blit(const Image& img, int y0, int y1);
    int show_locked(const Image& frame);

    std::string port_cfg_, port_id_, resolved_port_;
    std::vector<std::string> exclude_;
    std::string claimed_;          // vom Prozess belegter Anschluss (nur mu_)
    Orientation orientation_;
    int brightness_;
    bool reset_on_start_;
    std::atomic<bool> stop_{false};
    int band_height_ = 8;
    void* handle_ = nullptr;
    std::optional<Image> last_frame_;
    mutable std::mutex mu_;        // port handle, last_frame_, whole transfers
    mutable std::mutex info_mu_;   // stats_, port_id_, resolved_port_ (never held during I/O)
    TransferStats stats_;
};

struct MonitorInfo {
    std::string device, name;
    int x = 0, y = 0, w = 0, h = 0;
    bool primary = false;
};
std::vector<MonitorInfo> list_monitors();
ojson monitors_json();
ojson touch_info();
bool open_touch_setup();  // Windows-Assistent; keine automatische Änderung der Gerätezuordnung
void dpi_aware();

// HDMI/USB-C-Bildschirm (z. B. Leisten mit 1920 × 720): randloses Vollbildfenster, Touch per Wischen/Tippen
class MonitorDisplay : public Output {
public:
    // exclude: Bildschirme, die andere Einträge fest gewählt haben (nur für device == "" = Standard relevant)
    MonitorDisplay(std::string device, bool touch, std::vector<std::string> exclude = {});
    ~MonitorDisplay() override;
    std::pair<int, int> size() const override;
    void connect() override;
    int show(const Image& frame) override;
    void invalidate() override {}
    void screen_off() override;
    void close() override;
    bool is_monitor() const override { return true; }
    std::string layout_id() const override;
    std::string layout_name() const override;
    bool setup_touch();

    std::function<void(int)> on_step;  // +1 nächste Seite, -1 vorige (aus dem Fenster-Thread)
    // Tippen an Bildschirmposition (x, y): true = von der App behandelt (z. B. Blogbeitrag geöffnet), dann kein Seitenwechsel
    std::function<bool(int, int)> on_tap;

    // Geste: Wischen nach links = nächste Seite, nach rechts = vorige; Tippen links (Drittel) = vorige, sonst nächste
    struct Gesture {
        int w, h;
        std::optional<std::tuple<int, int, double>> start;
        bool tapped = false;  // letzte Geste war ein Tippen (kein Wischen)
        void down(int x, int y);
        int end(int x, int y);
    };

    // Fensterprozedur (intern)
    bool handle(void* hwnd, unsigned msg, unsigned long long wp, long long lp, long long& result);

private:
    void run();
    void fullscreen(bool show);
    void hide_taskbars(bool hide);
    std::optional<MonitorInfo> find_monitor() const;

    std::string device_;
    std::vector<std::string> exclude_;
    bool touch_;
    // mon_ wird nur in connect() geschrieben (ohne Fenster-Thread); mon_mu_ schützt Leser aus anderen Threads.
    std::optional<MonitorInfo> mon_;
    mutable std::mutex mon_mu_;
    std::atomic<bool> stale_{false};     // Bildschirm hat sich geändert: Fenster neu aufbauen
    std::atomic<void*> hwnd_{nullptr};
    void* taskbar_ = nullptr;       // nur im Fenster-Thread
    void* setup_process_ = nullptr;
    bool visible_ = true;
    unsigned pointer_id_ = 0;
    bool touch_off_logged_ = false;
    std::vector<void*> hidden_taskbars_;  // nur im Fenster-Thread
    std::thread thread_;
    std::mutex mu_;
    std::vector<uint32_t> bits_;
    std::atomic<bool> ready_{false};
    Gesture gesture_{0, 0, {}};
    Gesture mouse_gesture_{0, 0, {}};
};

namespace companion { class Server; class Store; }

// Companion-App (Android) im Heimnetz: WebSocket über TLS, Kopplung per QR-Code/PIN (docs/COMPANION-PROTOKOLL.md).
// Als eigener Ausgang (display.output = "network") oder zusätzlich zum USB-Display/Bildschirm (companion.enabled).
class NetworkDisplay : public Output {
public:
    // port: companion.port (nie der Port der Einstellungsseite); store: companion.json neben der config.toml
    NetworkDisplay(int port, int settings_port, std::filesystem::path store, int w, int h);
    ~NetworkDisplay() override;
    std::pair<int, int> size() const override;
    void connect() override;               // startet Server und mDNS; wirft bei fehlendem Heimnetz/belegtem Port
    int show(const Image& frame) override; // nur bei Änderung weitergeben (Clients holen höchstens 5 Bilder/s)
    void invalidate() override;
    void screen_off() override;            // schwarzes Bild an die Clients
    void close() override;

    // Tipp in Renderkoordinaten (läuft in einem eigenen Thread mit COM, nicht im Netzwerk-Thread)
    std::function<void(int, int, int, int)> on_tap;
    std::function<void(int)> on_swipe;
    std::function<void()> on_resize;

    // Unabhängiger Betrieb: jedes Gerät bekommt eigenes Bild, eigene Größe, Gesten und Touch-Ziele (companion.sync = aus).
    // Die Rückrufe laufen wie on_tap/on_swipe in eigenen Threads; device ist die Geräte-ID der Kopplung.
    std::function<void(const std::string&, int, int, int, int)> on_device_tap;
    std::function<void(const std::string&, int)> on_device_swipe;
    std::function<void(const std::string&, int, int)> on_device_resize;
    std::function<void(const std::string&)> on_device_pages;      // eigene Seitenliste eines Geräts geändert
    void set_independent(bool on);
    bool independent() const { return independent_; }
    // Bild nur für dieses Gerät (render_us: nur Telemetrie). transition: Übergang zu genau diesem Bild für Geräte mit xfade1
    // (der Server sendet ihn vor dem Zielbild; er bleibt kurz gültig, falls ein neueres Bild das Zielbild überholt).
    void show_for(const std::string& device, const Image& frame, const ojson& navigation = ojson(), int animation_fps = 0, int64_t render_us = 0,
                  const std::optional<companion::Transition>& transition = std::nullopt);
    bool device_has_cap(const std::string& device, const std::string& cap);   // Fähigkeit aus dem hello des verbundenen Geräts
    std::optional<Image> frame_for(const std::string& device);      // aktuelles Bild dieses Geräts (nur im unabhängigen Betrieb), für die Vorschau
    void forget_device(const std::string& device);                  // Bild verwerfen (Gerät getrennt)
    std::vector<std::string> client_ids();                          // IDs der gerade verbundenen Geräte
    std::optional<std::vector<std::string>> device_pages(const std::string& id);
    std::optional<device::Insets> device_keepout(const std::string& id);
    bool set_device_keepout(const std::string& id, const std::optional<device::Insets>& insets);
    bool set_device_pages(const std::string& id, const std::optional<std::vector<std::string>>& pages);

    bool set_device_tv(const std::string& id, bool tv);
    bool running();
    std::string error();

    // ---------- für die Einstellungsseite ----------
    ojson status();
    ojson start_pairing();                 // {ok, pin, uri, qr, expires_in, …} oder {ok:false, error}
    void cancel_pairing();
    bool remove_device(const std::string& id);

private:
    void tap_loop();
    void mdns_register();
    void mdns_unregister();
    void request_size(int w, int h);

    int port_, settings_port_, w_, h_;
    std::filesystem::path store_path_;
    std::unique_ptr<companion::Store> store_;
    std::shared_ptr<companion::Server> server();
    std::shared_ptr<companion::Server> server_;
    std::vector<std::string> addresses_;
    std::string error_;
    mutable std::mutex mu_;                // server_, addresses_, frame_, error_
    ImagePtr frame_;                       // unveränderlich; Encoder und show() tauschen nur den Zeiger (keine Bildkopie je Versand)
    mutable std::mutex mdns_mu_;           // schützt den Statuszugriff vor paralleler Abmeldung
    std::atomic<void*> mdns_{nullptr};     // Registrierung (intern, siehe Mdns in network_display.cpp)
    struct DeviceFrame;
    std::atomic<bool> independent_{false};
    std::map<std::string, std::shared_ptr<DeviceFrame>> device_frames_;  // geschützt durch mu_
    uint64_t frame_version_ = 0;                                          // geschützt durch mu_
    uint64_t transition_id_ = 0;                                          // geschützt durch mu_
    struct Tap { std::string device; bool per_device = false; int x = 0, y = 0, w = 0, h = 0; };
    std::mutex tap_mu_;
    std::condition_variable tap_cv_;
    std::vector<Tap> taps_;
    bool tap_stop_ = false;
    std::thread tap_thread_;
};

}  // namespace fl
