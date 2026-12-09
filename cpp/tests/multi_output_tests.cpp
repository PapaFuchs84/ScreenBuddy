// © 2026 FuchsLabs – Konfigurationsschicht für Mehr-Ausgabe-Betrieb (display.outputs, meta, game_mode.target_displays).
// Reine Dateilogik in einem eigenen Temp-Ordner; öffnet keine Ports, Fenster oder Netzwerkverbindungen.
#include <windows.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "config.h"
#include "output_config.h"
#include "util.h"

using namespace fl;
using fl::config::outputs;
namespace fs = std::filesystem;

static int passed = 0, failed = 0;
#define CHECK(x) do { if (x) ++passed; else { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static fs::path dir;

static fs::path write_config(const char* name, const std::string& text) {
    fs::path p = dir / name;
    std::ofstream(p, std::ios::binary | std::ios::trunc) << text;
    return p;
}
static std::string read_text(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}
static bool rejects(const ojson& incoming, const ojson& base = config::defaults()) {
    try {
        (void)config::merge(base, incoming);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}
static ojson out_patch(const char* json) { return ojson{{"display", {{"outputs", ojson::parse(json)}}}}; }

static void migration() {
    // Altfall 1: seriell, ohne meta
    auto cfg = config::load(write_config("serial.toml",
        "[display]\noutput = \"serial\"\nport = \"COM7\"\norientation = \"portrait\"\nbrightness = 70\nreset_on_start = false\n"));
    auto list = outputs(cfg);
    CHECK(list.size() == 1);
    CHECK(cfg["display"]["outputs"].size() == 1);
    CHECK(list[0]["type"] == "serial" && list[0]["id"] == "o1");
    CHECK(list[0]["port"] == "COM7" && list[0]["orientation"] == "portrait");
    CHECK(list[0]["brightness"] == 70 && list[0]["reset_on_start"] == false);
    CHECK(cfg["meta"]["config_version"] == 2);
    CHECK(config::has_local_output(cfg) && !config::has_network_output(cfg));

    // Altfall 2: Monitor mit Backslashes und Touch aus
    cfg = config::load(write_config("monitor.toml",
        "[display]\noutput = \"monitor\"\nmonitor = \"\\\\\\\\.\\\\DISPLAY2\"\ntouch = false\n[ui]\nport = 8765\n"));
    list = outputs(cfg);
    CHECK(list.size() == 1 && list[0]["type"] == "monitor");
    CHECK(list[0]["monitor"] == "\\\\.\\DISPLAY2");
    CHECK(list[0]["touch"] == false);
    CHECK(!list[0].contains("port"));

    // Altfall 3: network
    cfg = config::load(write_config("network.toml", "[display]\noutput = \"network\"\n"));
    list = outputs(cfg);
    CHECK(list.size() == 1 && list[0]["type"] == "network" && list[0]["id"] == "net");
    CHECK(config::has_network_output(cfg) && !config::has_local_output(cfg));

    // companion.enabled + lokaler Ausgang => zusätzlich network; bei network allein kein zweiter Eintrag
    cfg = config::load(write_config("companion.toml", "[display]\noutput = \"serial\"\nport = \"COM3\"\n[companion]\nenabled = true\n"));
    list = outputs(cfg);
    CHECK(list.size() == 2 && list[0]["type"] == "serial" && list[1]["type"] == "network");
    CHECK(cfg["display"]["outputs"].size() == 2);
    cfg = config::load(write_config("companion-net.toml", "[display]\noutput = \"network\"\n[companion]\nenabled = true\n"));
    CHECK(outputs(cfg).size() == 1);
    cfg = config::load(write_config("companion-off.toml", "[display]\noutput = \"monitor\"\n[companion]\nenabled = false\n"));
    CHECK(outputs(cfg).size() == 1);

    // Keine Datei: ein serieller AUTO-Eintrag
    cfg = config::load(dir / "gibt-es-nicht.toml");
    list = outputs(cfg);
    CHECK(list.size() == 1 && list[0]["type"] == "serial" && list[0]["port"] == "AUTO");

    // Version vorhanden, outputs leer => trotzdem migrieren (Nutzerdokument, nicht die Standardwerte)
    cfg = config::load(write_config("empty.toml", "[meta]\nconfig_version = 2\n[display]\noutput = \"monitor\"\noutputs = []\n"));
    CHECK(outputs(cfg).size() == 1 && outputs(cfg)[0]["type"] == "monitor");
    CHECK(cfg["display"]["outputs"].size() == 1);

    // Vorhandene gültige Liste bleibt unangetastet (auch gegen widersprechende Altfelder)
    cfg = config::load(write_config("listed.toml",
        "[meta]\nconfig_version = 2\n[display]\noutput = \"serial\"\nport = \"COM1\"\n"
        "outputs = [{ id = \"o1\", type = \"serial\", port = \"COM5\" }, { id = \"net\", type = \"network\" }]\n"));
    CHECK(cfg["display"]["outputs"].size() == 2 && cfg["display"]["outputs"][0]["port"] == "COM5");
    CHECK(cfg["display"]["port"] == "COM5");  // Spiegelung

    // Ungültige Liste in der Datei (doppelter Port) => Rückfall auf Altfelder statt Absturz
    cfg = config::load(write_config("broken.toml",
        "[meta]\nconfig_version = 2\n[display]\nport = \"COM9\"\n"
        "outputs = [{ type = \"serial\", port = \"COM5\" }, { type = \"serial\", port = \"COM5\" }]\n"));
    CHECK(outputs(cfg).size() == 1 && outputs(cfg)[0]["port"] == "COM9");
}

static void roundtrip() {
    auto cfg = config::defaults();
    cfg["display"]["outputs"] = ojson::parse(R"([
        {"id":"o1","type":"serial","port":"COM5","orientation":"landscape","brightness":50},
        {"id":"o2","type":"monitor","monitor":"\\\\.\\DISPLAY2","touch":true},
        {"id":"net","type":"network"}])");
    cfg["game_mode"]["target_displays"] = ojson::array({"network", "dev-a"});
    fs::path p = dir / "roundtrip.toml";
    config::save(p, cfg);
    std::string text = read_text(p);
    CHECK(text.find("[meta]") != std::string::npos && text.find("config_version = 2") != std::string::npos);
    CHECK(text.find("outputs = [") != std::string::npos);
    auto back = config::load(p);
    CHECK(back["meta"]["config_version"] == 2);
    auto a = outputs(cfg), b = outputs(back);
    CHECK(a.size() == 3 && b.size() == 3);
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) CHECK(a[i] == b[i]);
    CHECK(b[1]["monitor"] == "\\\\.\\DISPLAY2" && b[1]["touch"] == true);
    CHECK(back["display"]["outputs"] == config::normalize_outputs(cfg["display"]["outputs"]));
    CHECK(back["game_mode"]["target_displays"] == ojson::parse(R"(["network","dev-a"])"));

    // Zweites Speichern ändert die Liste nicht (stabil, keine erneute Migration); Geheimnisse (DPAPI) sind nie byte-gleich
    config::save(p, back);
    const std::string once = read_text(p);
    config::save(p, config::load(p));
    auto line = [](const std::string& s, const char* key) {
        auto at = s.find(std::string("\n") + key);
        return at == std::string::npos ? std::string() : s.substr(at, s.find('\n', at + 1) - at);
    };
    CHECK(!line(once, "outputs = ").empty() && line(read_text(p), "outputs = ") == line(once, "outputs = "));
    CHECK(line(read_text(p), "config_version = ") == "\nconfig_version = 2");

    // Spiegelung: save() schreibt outputs[0] nach display.output/port/monitor
    CHECK(text.find("\noutput = \"serial\"") != std::string::npos && text.find("\nport = \"COM5\"") != std::string::npos);
    cfg["display"]["outputs"] = ojson::parse(R"([{"id":"m","type":"monitor","monitor":"\\\\.\\DISPLAY3"},{"id":"s","type":"serial","port":"COM8"}])");
    cfg["game_mode"]["target_displays"] = ojson::array({"dev-b", "primary"});
    config::save(p, cfg);
    text = read_text(p);
    CHECK(text.find("\noutput = \"monitor\"") != std::string::npos);
    CHECK(text.find("\nmonitor = \"\\\\\\\\.\\\\DISPLAY3\"") != std::string::npos);
    CHECK(text.find("\ntarget_display = \"dev-b\"") != std::string::npos);
    cfg["display"]["outputs"] = ojson::parse(R"([{"id":"net","type":"network"}])");
    config::save(p, cfg);
    CHECK(read_text(p).find("\noutput = \"network\"") != std::string::npos);
    CHECK(config::has_network_output(config::load(p)));

    // Ausgabeliste leer beim Speichern: Altfelder gelten, load() migriert wieder
    auto plain = config::defaults();
    plain["display"]["output"] = "monitor";
    config::save(p, plain);
    CHECK(outputs(config::load(p))[0]["type"] == "monitor");
}

static void validation() {
    // gültige Liste: IDs vergeben, Werte begrenzt/normalisiert
    auto ok = config::merge(config::defaults(), out_patch(R"([
        {"type":"serial","port":"com5","brightness":150,"orientation":"portrait"},
        {"type":"serial","port":"AUTO"},
        {"type":"monitor","monitor":"\\\\.\\DISPLAY2","keepout":{"top":10}},
        {"type":"network"}])"));
    auto list = outputs(ok);
    CHECK(list.size() == 4);
    CHECK(list[0]["id"] == "o1" && list[1]["id"] == "o2" && list[2]["id"] == "o3" && list[3]["id"] == "net");
    CHECK(list[0]["port"] == "COM5" && list[0]["brightness"] == 100 && list[0]["orientation"] == "portrait");
    CHECK(list[1]["port"] == "AUTO");
    CHECK(list[2]["keepout"]["top"] == 10 && list[2]["keepout"]["left"] == 0);
    CHECK(ok["display"]["output"] == "serial" && ok["display"]["port"] == "COM5");
    CHECK(config::has_network_output(ok) && config::has_local_output(ok));
    // vergebene IDs weichen ausdrücklichen IDs aus
    CHECK(outputs(config::merge(config::defaults(), out_patch(R"([{"type":"serial","port":"COM1"},{"id":"o1","type":"serial","port":"COM2"}])")))[0]["id"] == "o2");

    // Ablehnung
    CHECK(rejects(out_patch(R"([{"type":"serial","port":"COM5"},{"type":"serial","port":"com5"}])")));
    CHECK(rejects(out_patch(R"([{"type":"monitor","monitor":"\\\\.\\DISPLAY2"},{"type":"monitor","monitor":"\\\\.\\display2"}])")));
    CHECK(rejects(out_patch(R"([{"type":"monitor"},{"type":"monitor","monitor":""}])")));
    CHECK(rejects(out_patch(R"([{"type":"network"},{"type":"network"}])")));
    CHECK(rejects(out_patch(R"([{"type":"serial"},{"type":"serial","port":"AUTO"}])")));
    CHECK(rejects(out_patch(R"([{"type":"serial","port":"auto"},{"type":"serial","port":""}])")));
    CHECK(rejects(out_patch(R"([{"id":"a","type":"serial","port":"COM1"},{"id":"a","type":"serial","port":"COM2"}])")));
    CHECK(rejects(out_patch(R"([{"id":"A b","type":"serial"}])")));
    CHECK(rejects(out_patch(R"([{"id":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","type":"serial"}])")));
    CHECK(rejects(out_patch(R"([{"type":"usb"}])")));
    CHECK(rejects(out_patch(R"([{"port":"COM1"}])")));
    CHECK(rejects(out_patch(R"(["serial"])")));
    CHECK(rejects(out_patch(R"([{"type":"serial","orientation":"diagonal"}])")));
    CHECK(rejects(out_patch(R"([{"type":"serial","keepout":{"top":5000}}])")));
    CHECK(rejects(out_patch(R"([{"type":"serial","keepout":{"middle":5}}])")));
    CHECK(rejects(ojson{{"display", {{"outputs", "serial"}}}}));
    std::string nine = "[";
    for (int i = 0; i < 9; ++i) nine += std::string(i ? "," : "") + "{\"type\":\"serial\",\"port\":\"COM" + std::to_string(i + 1) + "\"}";
    CHECK(rejects(out_patch((nine + "]").c_str())));
    nine = "[";
    for (int i = 0; i < 8; ++i) nine += std::string(i ? "," : "") + "{\"type\":\"serial\",\"port\":\"COM" + std::to_string(i + 1) + "\"}";
    CHECK(outputs(config::merge(config::defaults(), out_patch((nine + "]").c_str()))).size() == 8);
    // Ablehnung lässt die Eingangskonfiguration unverändert
    auto base = config::defaults();
    auto before = base;
    CHECK(rejects(out_patch(R"([{"type":"network"},{"type":"network"}])"), base) && base == before);

    // meta ist nicht über merge() änderbar
    auto m = config::merge(config::defaults(), ojson{{"meta", {{"config_version", 99}}}});
    CHECK(m["meta"]["config_version"] == 2);

    // Port-Prüfung über has_network_output: Companion-Port 8765 + network-Ausgang abgelehnt
    CHECK(rejects(ojson{{"display", {{"outputs", ojson::parse(R"([{"type":"network"}])")}}}, {"companion", {{"port", 8765}}}}));
    CHECK(rejects(ojson{{"display", {{"output", "network"}}}, {"companion", {{"port", 8765}}}}));
    CHECK(!rejects(ojson{{"companion", {{"port", 8765}}}}));
    CHECK(!rejects(ojson{{"display", {{"outputs", ojson::parse(R"([{"type":"network"}])")}}}, {"companion", {{"port", 8777}}}}));
    // Altclient: display.output/port/monitor wandern in outputs[0]
    auto multi = config::merge(config::defaults(), out_patch(R"([{"id":"o1","type":"serial","port":"COM5"},{"id":"net","type":"network"}])"));
    auto legacy = config::merge(multi, ojson{{"display", {{"output", "monitor"}, {"monitor", "X"}}}});
    list = outputs(legacy);
    CHECK(list.size() == 2 && list[0]["type"] == "monitor" && list[0]["id"] == "o1" && list[0]["monitor"] == "X" && list[1]["type"] == "network");
    legacy = config::merge(multi, ojson{{"display", {{"port", "COM6"}}}});
    CHECK(outputs(legacy)[0]["port"] == "COM6" && legacy["display"]["port"] == "COM6");
    CHECK(rejects(ojson{{"display", {{"output", "network"}}}}, multi));  // zweites network
    // Standardwerte: eine leere Liste ist gültig
    CHECK(config::normalize_outputs(ojson::array()).empty());
}

static void targets() {
    // Alias: altes target_display => target_displays = [alter Wert]
    auto cfg = config::load(write_config("target-old.toml", "[game_mode]\ntarget_display = \"dev-7\"\n"));
    CHECK(cfg["game_mode"]["target_displays"] == ojson::parse(R"(["dev-7"])"));
    CHECK((config::target_displays(cfg) == std::vector<std::string>{"dev-7"}));
    cfg = config::load(write_config("target-none.toml", "[game_mode]\nenabled = true\n"));
    CHECK(cfg["game_mode"]["target_displays"] == ojson::parse(R"(["primary"])"));
    // Neues Feld hat Vorrang
    cfg = config::load(write_config("target-new.toml", "[game_mode]\ntarget_display = \"dev-7\"\ntarget_displays = [\"all\", \"network\", \"all\"]\n"));
    CHECK(cfg["game_mode"]["target_displays"] == ojson::parse(R"(["all","network"])"));
    CHECK(cfg["game_mode"]["target_display"] == "primary");  // Spiegelung: all/network -> primary
    // merge: Altclient setzt nur target_display
    auto m = config::merge(config::defaults(), ojson{{"game_mode", {{"target_display", "dev-9"}}}});
    CHECK(m["game_mode"]["target_displays"] == ojson::parse(R"(["dev-9"])") && m["game_mode"]["target_display"] == "dev-9");
    m = config::merge(m, ojson{{"game_mode", {{"target_displays", ojson::parse(R"(["network", "dev-1", "dev-1", " "])")}}}});
    CHECK(m["game_mode"]["target_displays"] == ojson::parse(R"(["network","dev-1"])"));
    CHECK(m["game_mode"]["target_display"] == "primary");
    m = config::merge(m, ojson{{"game_mode", {{"target_displays", ojson::array()}}}});
    CHECK(m["game_mode"]["target_displays"] == ojson::parse(R"(["primary"])"));
    // ungültig
    CHECK(rejects(ojson{{"game_mode", {{"target_displays", ojson::parse("[1]")}}}}));
    CHECK(rejects(ojson{{"game_mode", {{"target_displays", "all"}}}}));
    CHECK(rejects(ojson{{"game_mode", {{"target_displays", ojson::parse("[\"a\\u0001b\"]")}}}}));
    // altes Feld bleibt gültig
    CHECK(!rejects(ojson{{"game_mode", {{"target_display", "primary"}}}}));
    CHECK(rejects(ojson{{"game_mode", {{"target_display", "a\u0001"}}}}));
    // Roundtrip
    fs::path p = dir / "target-rt.toml";
    m["game_mode"]["target_displays"] = ojson::parse(R"(["network","dev-1"])");
    config::save(p, m);
    CHECK((config::target_displays(config::load(p)) == std::vector<std::string>{"network", "dev-1"}));
    CHECK((config::target_displays(config::defaults()) == std::vector<std::string>{"primary"}));
}

// display.sync: Standard an (lokale Ausgänge folgen der Seite des ersten); Roundtrip und Typprüfung
static void sync_option() {
    auto d = config::defaults();
    CHECK(d["display"]["sync"] == true);
    auto off = config::merge(d, ojson{{"display", {{"sync", false}}}});
    CHECK(off["display"]["sync"] == false);
    fs::path p = dir / "sync-rt.toml";
    config::save(p, off);
    CHECK(config::load(p)["display"]["sync"] == false);
    CHECK(config::load(write_config("sync-default.toml", "[display]\nport = \"AUTO\"\n"))["display"]["sync"] == true);
    CHECK(rejects(ojson{{"display", {{"sync", "ja"}}}}));
}

// Altclient-Nachläufer: keepout, ID bei Typwechsel, Spiegelung weiterer Felder (Downgrade), Warnung bei ungültiger Liste
static void legacy_followups() {
    const char* two = R"([{"id":"o1","type":"serial","port":"COM5","keepout":{"top":5}},{"id":"net","type":"network"}])";
    auto multi = config::merge(config::defaults(), out_patch(two));
    // keepout allein vom Altclient: ändert den Eintrag, auch beim Zurücksetzen auf 0
    auto k = config::merge(multi, ojson{{"display", {{"keepout", {{"top", 20}, {"left", 3}}}}}});
    CHECK(outputs(k)[0]["keepout"]["top"] == 20 && outputs(k)[0]["keepout"]["left"] == 3 && outputs(k)[0]["port"] == "COM5");
    CHECK(outputs(k).size() == 2 && outputs(k)[1]["type"] == "network" && outputs(k)[1].contains("keepout") == false);
    k = config::merge(k, ojson{{"display", {{"keepout", {{"top", 0}, {"left", 0}}}}}});
    CHECK(outputs(k)[0]["keepout"]["top"] == 0 && outputs(k)[0]["keepout"]["left"] == 0);
    // Typwechsel: ID passend zum neuen Typ, eigene ID bleibt
    auto serial_only = config::merge(config::defaults(), out_patch(R"([{"id":"o1","type":"serial","port":"COM5"}])"));
    auto to_net = config::merge(serial_only, ojson{{"display", {{"output", "network"}}}});
    CHECK(outputs(to_net).size() == 1 && outputs(to_net)[0]["type"] == "network" && outputs(to_net)[0]["id"] == "net");
    auto back = config::merge(to_net, ojson{{"display", {{"output", "serial"}, {"port", "COM6"}}}});
    CHECK(outputs(back)[0]["type"] == "serial" && outputs(back)[0]["id"] == "o1" && outputs(back)[0]["port"] == "COM6");
    auto mon = config::merge(serial_only, ojson{{"display", {{"output", "monitor"}}}});
    CHECK(outputs(mon)[0]["type"] == "monitor" && outputs(mon)[0]["id"] == "o1");
    auto custom = config::merge(config::defaults(), out_patch(R"([{"id":"front","type":"serial","port":"COM5"}])"));
    CHECK(outputs(config::merge(custom, ojson{{"display", {{"output", "monitor"}}}}))[0]["id"] == "front");
    CHECK(outputs(config::merge(custom, ojson{{"display", {{"output", "network"}}}}))[0]["id"] == "net");
    // Serieller Eintrag + Netzwerk dahinter: Wechsel von outputs[0] auf monitor vergibt keine "net"-ID
    auto two_m = config::merge(multi, ojson{{"display", {{"output", "monitor"}}}});
    CHECK(outputs(two_m)[0]["id"] == "o1" && outputs(two_m)[1]["id"] == "net");

    // Spiegelung nach display.* (Downgrade): nur Felder, die der Eintrag hat
    auto cfg = config::defaults();
    cfg["display"]["outputs"] = ojson::parse(R"([{"id":"o1","type":"serial","port":"COM5","orientation":"portrait","brightness":70,"reset_on_start":false,"keepout":{"top":9}}])");
    fs::path p = dir / "mirror-fields.toml";
    config::save(p, cfg);
    std::string text = read_text(p);
    CHECK(text.find("\norientation = \"portrait\"") != std::string::npos);
    CHECK(text.find("\nbrightness = 70") != std::string::npos);
    CHECK(text.find("\nreset_on_start = false") != std::string::npos);
    auto kline = text.find("\nkeepout = ", text.find("[display]"));
    CHECK(kline != std::string::npos && text.substr(kline, text.find('\n', kline + 1) - kline).find("\"top\" = 9") != std::string::npos);
    cfg["display"]["outputs"] = ojson::parse(R"([{"id":"m","type":"monitor","monitor":"","touch":false,"orientation":"reverse_landscape"}])");
    config::save(p, cfg);
    text = read_text(p);
    CHECK(text.find("\ntouch = false") != std::string::npos && text.find("\norientation = \"reverse_landscape\"") != std::string::npos);
    CHECK(text.find("\nbrightness = 50") != std::string::npos);   // Monitor hat kein brightness: Altfeld (Standard) bleibt
    CHECK(config::load(p)["display"]["touch"] == false);

    // Ungültige display.outputs in der Datei: Rückfall auf Altfelder, mit Warnung im Protokoll
    const fs::path logf = dir / "warn.log";
    log_init(logf, false);
    auto bad = config::load(write_config("bad-outputs.toml", "[display]\noutput = \"monitor\"\noutputs = [{type = \"network\"}, {type = \"network\"}]\n"));
    CHECK(outputs(bad).size() == 1 && outputs(bad)[0]["type"] == "monitor");
    auto bad2 = config::load(write_config("bad-outputs2.toml", "[display]\noutputs = \"serial\"\n"));
    CHECK(outputs(bad2)[0]["type"] == "serial");
    const std::string log1 = read_text(logf);
    CHECK(log1.find("WARNING") != std::string::npos && log1.find("display.outputs") != std::string::npos);
    CHECK(log1.find("at most one network") != std::string::npos);
    config::load(write_config("good-outputs.toml", "[display]\noutputs = [{type = \"serial\", port = \"COM5\"}]\n"));
    config::load(write_config("no-outputs.toml", "[display]\noutput = \"serial\"\n"));
    config::load(write_config("empty-outputs.toml", "[display]\noutputs = []\n"));
    CHECK(read_text(logf) == log1);   // gültig, fehlend oder leer: keine weitere Warnung
    log_init({}, false);
}

int main() {
    dir = fs::temp_directory_path() / ("fl-multi-output-tests-" + std::to_string(GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    try {
        migration();
        roundtrip();
        validation();
        targets();
        sync_option();
        legacy_followups();
    } catch (const std::exception& e) {
        ++failed;
        std::printf("FAIL: unexpected exception: %s\n", e.what());
    }
    fs::remove_all(dir, ec);
    std::printf("multi-output tests: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
