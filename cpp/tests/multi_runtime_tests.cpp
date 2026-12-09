// © 2026 FuchsLabs – Mehr-Ausgabe-Betrieb, Laufzeit: Fehlerisolation je Ausgang, Layout je Ausgang, Game-Mode-Ziele, COM-Port-Wahl.
// Nur Fake-Ausgänge: öffnet keine COM-Ports, Fenster oder Netzwerkverbindungen und startet keine App-Schleife (tick_for_test).
#include <winsock2.h>
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app.h"
#include "custom_view.h"
#include "frame_pump.h"
#include "output_config.h"
#include "output_runtime.h"

using namespace fl;
namespace fs = std::filesystem;

static int passed = 0, failed = 0;
#define CHECK(x) do { if (x) ++passed; else { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static double now_s() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Ausgang ohne Gerät: zählt Verbindungen und Bilder, kann beim Verbinden/Senden werfen oder beim Verbinden hängen.
class Fake : public Output {
public:
    Fake(std::string id, bool monitor, int w = 480, int h = 320) : id_(std::move(id)), monitor_(monitor), w_(w), h_(h) {}
    std::pair<int, int> size() const override { return {w_, h_}; }
    void connect() override {
        ++connects;
        const double end = now_s() + 15;
        while (hang_connect && now_s() < end) Sleep(2);
        if (fail_connect) throw std::runtime_error("kein Gerät");
    }
    int show(const Image& frame) override {
        if (fail_show) throw std::runtime_error("Schreiben fehlgeschlagen");
        std::lock_guard lk(mu);
        last = frame;
        ++shows;
        return frame.h;
    }
    void invalidate() override {}
    void screen_off() override {}
    void close() override {}
    bool is_monitor() const override { return monitor_; }
    std::string layout_id() const override { return id_; }
    std::string layout_name() const override { return "Fake " + id_; }
    Image frame() { std::lock_guard lk(mu); return last; }

    std::atomic<int> connects{0}, shows{0};
    std::atomic<bool> fail_connect{false}, fail_show{false}, hang_connect{false};

private:
    std::string id_;
    bool monitor_;
    int w_, h_;
    std::mutex mu;
    Image last;
};

static fs::path root;

static ojson base_config(const ojson& outputs, bool sync = true) {
    auto cfg = config::defaults();
    for (auto s : {"system", "discord", "friends", "bf6", "rss", "streaming", "homeassistant", "spotify", "companion"}) cfg[s]["enabled"] = false;
    cfg["ai"]["enabled"] = true;   // Ansichten mit KI-Kacheln erscheinen nur bei eingeschaltetem Dienst (der Empfänger startet in der Vorschau nicht)
    cfg["ui"]["port"] = 18866;
    cfg["ui"]["update_check"] = false;
    return config::merge(cfg, {{"display", {{"outputs", outputs}, {"sync", sync}}}});
}

static std::vector<std::unique_ptr<Output>> pack(std::initializer_list<Fake*> fakes) {
    std::vector<std::unique_ptr<Output>> v;
    for (auto* f : fakes) v.emplace_back(f);
    return v;
}

// Wiederholt Durchläufe der Anzeigeschleife, bis die Bedingung gilt (höchstens seconds).
static bool run_until(App& app, const std::function<bool()>& done, double seconds = 8, double* longest_tick = nullptr) {
    const double end = now_s() + seconds;
    while (now_s() < end) {
        const double t = now_s();
        app.tick_for_test(true);
        if (longest_tick) *longest_tick = std::max(*longest_tick, now_s() - t);
        if (done()) return true;
        Sleep(5);
    }
    return done();
}

static void pure_logic() {
    using runtime::game_target_matches;
    // all / primary / network / IDs
    CHECK(game_target_matches({"all"}, "", false));
    CHECK(game_target_matches({"all"}, "dev-1", true));
    CHECK(game_target_matches({"primary"}, "serial:A", false, true));
    CHECK(!game_target_matches({"primary"}, "serial:B", false, false));
    CHECK(!game_target_matches({"primary"}, "dev-1", true, false));
    CHECK(game_target_matches({"primary"}, "dev-1", true, true));      // nur Netzwerkausgabe: sie ist der Primärausgang
    CHECK(game_target_matches({"network"}, "dev-1", true));
    CHECK(game_target_matches({"network"}, "", true));                 // gemeinsame Companion-Ansicht
    CHECK(!game_target_matches({"network"}, "serial:A", false, true));
    CHECK(game_target_matches({"monitor:B"}, "monitor:B", false));
    CHECK(!game_target_matches({"monitor:B"}, "monitor:A", false));
    CHECK(game_target_matches({"dev-1"}, "dev-1", true));
    CHECK(!game_target_matches({"dev-1"}, "dev-2", true));
    CHECK(!game_target_matches({"dev-1"}, "", true));
    CHECK(game_target_matches({"monitor:B", "dev-1", "network"}, "monitor:B", false));
    CHECK(game_target_matches({"monitor:B", "dev-1"}, "dev-1", true));
    CHECK(!game_target_matches({}, "monitor:B", false, true));

    // Erreichbarkeit: erfüllt, wenn mindestens ein Ziel erreichbar ist
    using runtime::LocalState;
    const std::vector<LocalState> locals = {{"serial:A", true}, {"monitor:B", false}};
    const std::vector<std::string> none, one = {"dev-1"};
    CHECK(runtime::target_reachable("primary", locals, none));
    CHECK(!runtime::target_reachable("monitor:B", locals, none));
    CHECK(runtime::target_reachable("serial:A", locals, none));
    CHECK(runtime::target_reachable("all", locals, none));
    CHECK(!runtime::target_reachable("network", locals, none));
    CHECK(runtime::target_reachable("network", locals, one));
    CHECK(runtime::target_reachable("dev-1", locals, one));
    CHECK(!runtime::target_reachable("dev-2", locals, one));
    CHECK(!runtime::target_reachable("primary", {{"serial:A", false}}, one));   // lokaler Primärausgang hat Vorrang vor dem Netzwerk
    CHECK(runtime::target_reachable("primary", {}, one));                       // ohne lokalen Ausgang zählt die Netzwerkausgabe
    CHECK(!runtime::target_reachable("all", {{"serial:A", false}}, none));
    CHECK((runtime::unreachable_targets({"serial:A", "monitor:B", "network"}, locals, none) == std::vector<std::string>{"monitor:B", "network"}));
    CHECK(runtime::targets_satisfied({"serial:A", "monitor:B"}, locals, none));
    CHECK(!runtime::targets_satisfied({"monitor:B", "network"}, locals, none));
    CHECK(runtime::targets_satisfied({"monitor:B", "network"}, locals, one));
    CHECK(runtime::targets_satisfied({}, locals, none));
    CHECK(!runtime::targets_satisfied({}, {{"serial:A", false}}, none));

    // COM-Port-Wahl: der erste Anschluss, den kein anderer Eintrag fest gewählt hat
    const std::vector<std::string> ports = {"COM3", "COM4", "COM5"};
    CHECK(runtime::pick_port(ports, {}) == std::optional<std::string>("COM3"));
    CHECK(runtime::pick_port(ports, {"com3"}) == std::optional<std::string>("COM4"));
    CHECK(runtime::pick_port(ports, {"COM3", "COM4"}) == std::optional<std::string>("COM5"));
    CHECK(!runtime::pick_port(ports, {"COM3", "com4", "COM5"}));
    CHECK(!runtime::pick_port({}, {}));
    // zwei AUTO-Einträge nacheinander: der zweite bekommt den nächsten freien Anschluss
    std::vector<std::string> taken;
    auto first = runtime::pick_port(ports, taken);
    taken.push_back(*first);
    auto second = runtime::pick_port(ports, taken);
    CHECK(first && second && *first != *second);
    CHECK(runtime::same_port("com12", "COM12") && !runtime::same_port("COM1", "COM12"));
}

static void frame_pump_tasks() {
    std::mutex mu;
    std::vector<std::string> order;
    FramePump pump([&](const FramePump::Job&) { std::lock_guard lk(mu); order.push_back("frame"); });
    pump.post([&] { Sleep(30); std::lock_guard lk(mu); order.push_back("connect"); });
    pump.submit({Image(8, 8, Color{}), false, false, {}});
    for (int i = 0; i < 200 && pump.busy(); ++i) Sleep(5);
    std::lock_guard lk(mu);
    CHECK((order == std::vector<std::string>{"connect", "frame"}));
    CHECK(!pump.busy());
}

static void isolation() {
    const auto dir = root / "isolation";
    fs::create_directories(dir);
    const ojson outs = ojson::parse(R"([{"id":"o1","type":"serial","port":"COM91"},{"id":"o2","type":"serial","port":"COM92"}])");
    // 1) Verbinden schlägt fehl: der zweite Ausgang bekommt weiter Bilder
    {
        auto* a = new Fake("serial:A", false);
        auto* b = new Fake("serial:B", false);
        a->fail_connect = true;
        App app(base_config(outs), dir / "config.toml", pack({a, b}), dir / "preview");
        CHECK(app.local_output_count() == 2);
        CHECK(run_until(app, [&] { return b->shows >= 2 && a->connects >= 1; }));
        CHECK(a->shows == 0);
        auto st = app.output_status();
        CHECK(st.size() == 2 && st[0]["ok"] == false && st[1]["ok"] == true);
        CHECK(!st[0]["error"].get<std::string>().empty() && st[1]["error"].get<std::string>().empty());
        CHECK(st[0]["id"] == "o1" && st[1]["layout_id"] == "serial:B");
        CHECK(!app.display_ok() && app.display_error() == st[0]["error"].get<std::string>());   // erster Ausgang = Primärausgang
        const int before = b->shows;
        CHECK(run_until(app, [&] { return b->shows >= before + 2; }));   // läuft weiter, obwohl a dauerhaft fehlt
        CHECK(a->shows == 0);
        CHECK(app.local_frame(1) && app.local_frame(1)->w == 480);
    }
    // 2) Senden schlägt fehl: nur dieser Ausgang wird getrennt und baut sich neu auf
    {
        auto* c = new Fake("serial:C", false);
        auto* d = new Fake("serial:D", false);
        App app(base_config(outs), dir / "config.toml", pack({c, d}), dir / "preview");
        CHECK(run_until(app, [&] { return c->shows >= 1 && d->shows >= 1; }));
        c->fail_show = true;
        const int d_before = d->shows;
        CHECK(run_until(app, [&] { return !app.output_status()[0]["ok"].get<bool>(); }));
        CHECK(run_until(app, [&] { return d->shows >= d_before + 3; }));
        CHECK(app.output_status()[1]["ok"] == true);
        const int connects = c->connects;
        c->fail_show = false;
        const int c_before = c->shows;
        CHECK(run_until(app, [&] { return c->connects > connects && c->shows > c_before; }));   // verbindet neu und zeigt wieder Bilder
        CHECK(app.output_status()[0]["ok"] == true);
    }
    // 3) Verbinden hängt: die Anzeigeschleife wartet nicht, der andere Ausgang zeigt Bilder
    {
        auto* e = new Fake("serial:E", false);
        auto* f = new Fake("serial:F", false);
        e->hang_connect = true;
        {
            App app(base_config(outs), dir / "config.toml", pack({e, f}), dir / "preview");
            double longest = 0;
            CHECK(run_until(app, [&] { return f->shows >= 3; }, 8, &longest));
            CHECK(longest < 3.0);   // kein Durchlauf wartet auf das hängende Verbinden
            CHECK(e->shows == 0 && e->connects == 1);
            CHECK(app.output_status()[0]["ok"] == false);
            e->hang_connect = false;
            CHECK(run_until(app, [&] { return e->shows >= 1; }));   // nach dem Verbinden kommt sofort ein Bild
            CHECK(app.output_status()[0]["ok"] == true);
        }
    }
    // 4) Zweimal Verbinden mit Ausnahme in der Konfigurationsreihenfolge: Index 0 bleibt der Primärausgang
    {
        auto* g = new Fake("serial:G", false);
        auto* h = new Fake("serial:H", false);
        g->fail_connect = true;
        App app(base_config(outs), dir / "config.toml", pack({g, h}), dir / "preview");
        CHECK(run_until(app, [&] { return h->shows >= 1; }));
        CHECK(app.size() == std::make_pair(480, 320));   // Größe des Primärausgangs (Vorschau) auch ohne Bild des ersten
    }
}

static custom::View make_view(const std::string& id, const std::string& name, const std::string& block) {
    custom::View v;
    v.id = id;
    v.name = name;
    v.standard.tiles = {custom::Tile{"ai", block, {"t", 0, 0, 1, 1}}};
    return v;
}

static std::string current_of(App& app, size_t index) {
    auto status = app.output_status();
    const auto& cur = status[index]["navigation"]["current"];
    return cur.empty() ? std::string() : cur[0].get<std::string>();
}

static void layouts_and_sync() {
    const auto dir = root / "layouts";
    fs::create_directories(dir);
    custom::Store views(dir / "views");
    // Eine Ansicht, deren Layout für den zweiten Bildschirm abweicht
    auto dual = make_view("dual", "Dual", "ai.claude");
    dual.devices["monitor:B"] = dual.standard;
    dual.devices["monitor:B"].tiles[0].block = "ai.codex";
    CHECK(views.save(dual).empty());
    CHECK(views.save(make_view("page-a", "Seite A", "ai.claude")).empty());
    CHECK(views.save(make_view("page-b", "Seite B", "ai.claude")).empty());
    const ojson outs = ojson::parse(R"([{"id":"o1","type":"monitor","monitor":"\\\\.\\DISPLAY2"},{"id":"o2","type":"monitor","monitor":"\\\\.\\DISPLAY3"}])");
    auto cfg_with_pages = [&](bool sync, std::initializer_list<const char*> pages) {
        auto cfg = base_config(outs, sync);
        cfg["display"]["pages"] = ojson::array();
        for (auto* p : pages) cfg["display"]["pages"].push_back(p);
        cfg["display"]["visible_pages"] = cfg["display"]["pages"];
        return cfg;
    };
    const char* claude_event = R"({"provider":"claude","session_id":"synthetic","hook_event_name":"PreToolUse","tool_name":"Read","model":"example"})";
    auto same_pixels = [](Fake* x, Fake* y) { return x->frame().px == y->frame().px; };
    // Eigenes Layout je Layout-ID, gleiche Seite
    {
        auto* m1 = new Fake("monitor:A", true);
        auto* m2 = new Fake("monitor:B", true);
        App app(cfg_with_pages(true, {"custom:dual"}), dir / "config.toml", pack({m1, m2}), dir / "preview");
        CHECK(app.ai_status().model().ingest(claude_event, std::time(nullptr)));   // die Claude-Kachel hat Inhalt, die Codex-Kachel nicht
        CHECK(run_until(app, [&] { return m1->shows >= 1 && m2->shows >= 1; }));
        auto f1 = m1->frame(), f2 = m2->frame();
        CHECK(!f1.empty() && !f2.empty() && f1.w == f2.w && f1.h == f2.h);
        CHECK(f1.px != f2.px);   // monitor:B hat ein abweichendes Layout
        CHECK(current_of(app, 0) == "custom:dual" && current_of(app, 1) == "custom:dual");
        CHECK(app.output_status()[0]["layout_id"] == "monitor:A" && app.output_status()[1]["layout_id"] == "monitor:B");
    }
    // Kontrolle: ohne abweichendes Layout zeigen beide dasselbe Bild
    {
        auto* m1 = new Fake("monitor:A", true);
        auto* m2 = new Fake("monitor:B", true);
        App app(cfg_with_pages(true, {"custom:page-a"}), dir / "config.toml", pack({m1, m2}), dir / "preview");
        CHECK(app.ai_status().model().ingest(claude_event, std::time(nullptr)));
        CHECK(run_until(app, [&] { return m1->shows >= 1 && m2->shows >= 1 && same_pixels(m1, m2); }));
    }
    // Verschiedene Größen: jeder Ausgang bekommt Bilder seiner eigenen Größe
    {
        auto* m1 = new Fake("monitor:A", true, 480, 320);
        auto* m2 = new Fake("monitor:B", true, 800, 480);
        App app(cfg_with_pages(true, {"custom:page-a"}), dir / "config.toml", pack({m1, m2}), dir / "preview");
        CHECK(run_until(app, [&] { return m1->shows >= 1 && m2->shows >= 1; }));
        CHECK(m1->frame().w == 480 && m1->frame().h == 320 && m2->frame().w == 800 && m2->frame().h == 480);
        auto st = app.output_status();
        CHECK(st[1]["width"] == 800 && st[1]["height"] == 480);
    }
    // display.sync = an: Blättern an einem Ausgang bewegt alle; aus: jeder blättert für sich
    for (bool sync : {true, false}) {
        auto* m1 = new Fake("monitor:A", true);
        auto* m2 = new Fake("monitor:B", true);
        App app(cfg_with_pages(sync, {"custom:page-a", "custom:page-b"}), dir / "config.toml", pack({m1, m2}), dir / "preview");
        CHECK(run_until(app, [&] { return m1->shows >= 1 && m2->shows >= 1; }));
        CHECK(current_of(app, 0) == "custom:page-a" && current_of(app, 1) == "custom:page-a");
        app.step_local(1, 1);   // am zweiten Ausgang weiterblättern
        CHECK(run_until(app, [&] { return current_of(app, 1) == "custom:page-b"; }));
        if (sync) {
            CHECK(run_until(app, [&] { return current_of(app, 0) == "custom:page-b"; }));    // der erste Ausgang blättert mit
            CHECK(run_until(app, [&] { return same_pixels(m1, m2); }));                    // nach dem Übergang dasselbe Bild
        } else {
            CHECK(current_of(app, 0) == "custom:page-a");                                  // der erste bleibt stehen
            app.step_local(0, 1);
            CHECK(run_until(app, [&] { return current_of(app, 0) == "custom:page-b"; }));
            CHECK(run_until(app, [&] { return same_pixels(m1, m2); }));
        }
    }
}

static void config_defaults() {
    CHECK(config::defaults()["display"]["sync"] == true);
    // Einzelausgang alter Konfigurationen: ein Ausgang, auch über den alten Konstruktor
    auto cfg = base_config(ojson::array());
    auto* only = new Fake("serial:SOLO", false);
    App app(cfg, root / "single.toml", std::unique_ptr<Output>(only), root / "single-preview");
    CHECK(app.local_output_count() == 1);
    CHECK(run_until(app, [&] { return only->shows >= 1; }));
    App empty(cfg, root / "empty.toml", nullptr, root / "empty-preview");
    CHECK(empty.local_output_count() == 1 && empty.display_ok());   // nur zeichnen: wie bisher "in Ordnung"
}

// Beenden bei abgestecktem Display: open()/connect() warten nicht die vollen ~15 s (+5 s Reset). Kein echter COM-Port:
// der Name "NOPORT-STOPTEST" existiert nicht, CreateFile scheitert sofort, nur die Wartezeiten laufen.
static void serial_stop() {
    SerialDisplay d("NOPORT-STOPTEST", Orientation::Landscape, 50, true);
    std::atomic<bool> done{false};
    std::string msg;
    const double t0 = now_s();
    std::thread th([&] {
        try { d.connect(); } catch (const std::exception& e) { msg = e.what(); }
        done = true;
    });
    Sleep(350);
    CHECK(!done);   // wartet wirklich auf das Display (Wiederholungen)
    d.request_stop();
    const double end = now_s() + 3;
    while (!done && now_s() < end) Sleep(5);
    CHECK(done);
    CHECK(now_s() - t0 < 1.5);   // ohne Abbruch wären es ~15 s
    th.join();
    CHECK(msg.find("abgebrochen") != std::string::npos);
    const double t1 = now_s();   // bleibt gesetzt: weitere Versuche enden sofort
    try { d.connect(); CHECK(false); } catch (const std::exception&) { CHECK(true); }
    CHECK(now_s() - t1 < 0.5);
    // request_stop() über die Basisklasse; Fake-Ausgänge ignorieren es
    Fake f("x", false);
    static_cast<Output&>(f).request_stop();
    CHECK(true);
}

int main() {
    root =fs::temp_directory_path() / ("fl-multi-runtime-tests-" + std::to_string(GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    try {
        pure_logic();
        frame_pump_tasks();
        config_defaults();
        isolation();
        serial_stop();
        layouts_and_sync();
    } catch (const std::exception& e) {
        ++failed;
        std::printf("FAIL: unexpected exception: %s\n", e.what());
    }
    fs::remove_all(root, ec);
    std::printf("multi-runtime tests: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
