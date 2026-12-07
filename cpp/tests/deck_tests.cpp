// © 2026 FuchsLabs – FuchsDeck-Modell: reine Prüfungen, ohne App, Netz und Ausführung.
#include "deck.h"
#include "render.h"
#include "deck_runner.h"
#include "deck_store.h"
#include "deck_view.h"
#include "gfx.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}
std::string doc(const std::string& keys, const std::string& extra = {}) {
    return R"({"id":"main","name":"Streaming","keys":[)" + keys + "]" + extra + "}";
}
std::string key(const std::string& action, int slot = 0) {
    return R"({"slot":)" + std::to_string(slot) + R"(,"label":"A","action":)" + action + "}";
}
}  // namespace

int main() {
    using namespace fl::deck;
    const auto empty = parse(doc(""));
    check(empty && empty->columns == 4 && empty->rows == 3, "default grid 4x3");
    check(!parse("not json"), "broken json rejected");
    check(!parse(doc("", R"(,"columns":4,"rows":2)")), "unknown grid rejected");

    const auto program = parse(doc(key(R"({"type":"program","target":"C:\\obs.exe"})")));
    check(program && program->keys[0].confirm, "program confirms by default");
    const auto url = parse(doc(key(R"({"type":"url","target":"https://twitch.tv"})")));
    check(url && !url->keys[0].confirm, "url does not confirm by default");
    check(!parse(doc(key(R"({"type":"url","target":"file:///c:/x.exe"})"))), "file url rejected");
    check(!parse(doc(key(R"({"type":"wait","ms":10})"))), "wait only inside macro");
    check(!parse(doc(key(R"({"type":"media","target":"eject"})"))), "unknown media key rejected");

    const auto macro = parse(doc(key(R"({"type":"macro","steps":[{"type":"wait","ms":3000},{"type":"hotkey","target":"ctrl+alt+s"}]})")));
    check(macro && macro->keys[0].steps.size() == 2 && macro->keys[0].confirm, "macro parsed");
    check(!parse(doc(key(R"({"type":"macro","steps":[{"type":"macro"}]})"))), "nested macro rejected");

    check(!parse(doc(key(R"({"type":"back"})") + "," + key(R"({"type":"back"})"))), "duplicate slot rejected");
    check(!parse(doc(key(R"({"type":"back"})", 12))), "slot outside grid rejected");
    check(!parse(doc(R"({"slot":0,"image":"..\\x.png","action":{"type":"back"}})")), "image path rejected");

    check(!parse(doc(key(R"({"type":"folder","target":"games"})"))), "missing folder rejected");
    const auto folder = parse(doc(key(R"({"type":"folder","target":"games"})"),
                                  R"(,"folders":[{"id":"games","name":"Spiele","keys":[)" + key(R"({"type":"back"})") + "]}]"));
    check(folder && folder->folder("games"), "folder parsed");
    check(folder && parse(to_json(*folder).dump()) && to_json(*parse(to_json(*folder).dump())) == to_json(*folder), "round trip");

    for (const auto& [c, r] : {std::pair{3, 2}, std::pair{4, 3}, std::pair{5, 3}}) {
        Deck d;
        d.columns = c;
        d.rows = r;
        for (int slot = 0; slot < c * r; ++slot) {
            const auto rect = key_rect(d, slot, 480, 320);
            check(rect.w > 0 && rect.h > 0 && rect.x + rect.w <= 480 && rect.y + rect.h <= 302, "key inside grid area");
            check(slot_at(d, rect.x + rect.w / 2, rect.y + rect.h / 2, 480, 320) == slot, "hit test");
        }
        check(!slot_at(d, 240, 10, 480, 320), "header is not a key");
        check(!slot_at(d, 240, 315, 480, 320), "footer is not a key");
    }

    // Bestätigung: erster Tipp scharf, zu schneller zweiter zählt nicht, danach Ausführung.
    Session session;
    Key confirmed;
    confirmed.slot = 2;
    confirmed.confirm = true;
    confirmed.action.type = Type::program;
    check(session.press("pc", "main", confirmed, 10) == Press::changed, "first tap arms");
    check(session.press("pc", "main", confirmed, 10.05) == Press::ignored, "bounce ignored");
    check(session.press("phone", "main", confirmed, 11) == Press::changed, "arming is per view");
    check(session.press("pc", "main", confirmed, 11) == Press::run, "second tap runs");
    check(session.press("pc", "main", confirmed, 20) == Press::changed, "arming starts over");
    check(session.press("pc", "main", confirmed, 30) == Press::changed, "arming expires");
    Key open;
    open.action.type = Type::folder;
    open.action.target = "games";
    session.press("pc", "main", open, 40);
    check(session.held("pc", 41) && !session.held("pc", 40 + hold_seconds + 1) && !session.held("tv", 41) && session.held("", 41), "page held after touch");
    session.start_progress("pc", "main", 3, 100, 4);
    check(session.progress("pc", "main", 3, 102) == .5 && session.progress("pc", "main", 3, 105) < 0, "macro progress");
    check(session.folder("pc", "main") == "games" && session.folder("phone", "main").empty(), "folder per view");

    const auto steps = steps_from_text("program C:\\obs.exe | --start\nwait 3\r\nhotkey ctrl+alt+s\n");
    check(steps && steps->size() == 3 && (*steps)[0].args == "--start" && (*steps)[1].wait_ms == 3000, "macro text");
    check(steps && steps_from_text(steps_to_text(*steps))->size() == 3, "macro text round trip");
    check(!steps_from_text("wait 999") && !steps_from_text("folder x") && !steps_from_text("url file:///x"), "bad macro text");

    check(may_run({true, {}}, {}) && !may_run({}, {"a"}), "local runs, unknown origin never");
    check(!may_run({false, "a"}, {}) && may_run({false, "a"}, {"a"}), "companion needs opt-in");

    check(parse_hotkey("Ctrl+Alt+S").size() == 3, "hotkey");
    check(parse_hotkey("win+f13").size() == 2, "function key");
    check(parse_hotkey("ctrl+").empty() && parse_hotkey("foo").empty() && parse_hotkey("a+a").empty(), "bad hotkeys");

    // Ausführung mit Attrappe: gesperrter PC löst nichts aus.
    {
        Platform fake;
        fake.locked = [] { return true; };
        Runner runner(std::move(fake));
        check(!runner.run(confirmed), "locked pc blocks");
    }
    {
        std::atomic<int> calls{0};
        Platform fake;
        fake.url = [&](const std::string&) { ++calls; return true; };
        Runner runner(std::move(fake));
        Key link;
        link.action.type = Type::macro;
        link.steps = {{Type::url, "https://a.example"}, {Type::wait, "", "", 10}, {Type::url, "https://b.example"}};
        check(runner.run(link), "macro queued");
        for (int i = 0; i < 200 && calls < 2; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        check(calls == 2, "macro runs all steps");
    }

    const auto dir = std::filesystem::temp_directory_path() / L"fl-deck-tests";
    std::filesystem::remove_all(dir);
    check(folder && save(dir, *folder).empty() && cached_deck(dir, "main"), "store save/load");
    check(allowed_devices(dir).empty(), "no device allowed by default");
    check(set_device_allowed(dir, "phone-1", true).empty() && allowed_devices(dir).contains("phone-1"), "allow device");
    check(erase(dir, "main").empty() && !cached_deck(dir, "main"), "store erase");

    // Zeichnen: Bild in Zielgröße, ein Ziel je Taste, ohne Rückruf keine Ziele.
    fl::gfx_init();
    if (folder) {
        DrawInput input;
        input.deck = &*folder;
        input.view = "x";
        input.width = 800;
        input.height = 480;
        input.clock = "09:41";
        check(draw(session, input).page.targets.empty(), "no targets without permission");
        int tapped = 0;
        input.tapped = [&](const Key&) { ++tapped; };
        const auto drawn = draw(session, input);
        check(drawn.page.image.w == 800 && drawn.page.image.h == 480 && drawn.page.targets.size() == folder->keys.size(), "draw");
    }
    std::filesystem::remove_all(dir);

    // Vorschaubild wie im Entwurf, nur auf Wunsch (FL_DECK_PREVIEW=<Ordner>).
    if (const char* out = std::getenv("FL_DECK_PREVIEW")) {
        Deck demo;
        demo.id = "demo";
        demo.name = "Streaming";
        demo.columns = 5;
        const char* icons[] = {"mic", "camera", "rocket", "record", "clip", "screen", "chat", "light", "gamepad", "bars", "volume_down", "volume_up", "web", "text", "lock"};
        const char* labels[] = {"Mikro", "Kamera", "Stream-Start", "Aufnahme", "Clip", "OBS", "Discord", "Licht", "Spiele", "Spotify", "Leiser", "Lauter", "Twitch", "GG-Text", "PC sperren"};
        for (int i = 0; i < 15; ++i) {
            Key k;
            k.slot = i;
            k.icon = icons[i];
            k.label = labels[i];
            k.action.type = i == 8 ? Type::folder : Type::url;
            k.effect = i == 2 ? Effect::flame : i == 9 ? Effect::bars : Effect::none;
            demo.keys.push_back(k);
        }
        DrawInput input;
        input.deck = &demo;
        input.view = "demo";
        input.width = 960;
        input.height = 640;
        input.clock = "09:41";
        input.pages = 3;
        input.now = .2;
        input.status = [](const Key& k) { return KeyStatus{k.slot == 7, k.slot == 5 || k.slot == 6, k.slot == 0}; };
        // je Farbdesign ein Bild: quer (3,5") und hochkant (Companion)
        for (const char* theme : {"hell", "dunkel", "material-orange", "cupertino", "fluent", "vice-sunset", "taktik-hud"}) {
            fl::render::apply_theme({{"theme", theme}});
            for (const bool phone : {false, true}) {
                input.width = phone ? 1080 : 960;
                input.height = phone ? 2400 : 640;
                const auto png = fl::encode_png(draw(Session{}, input).page.image);
                const auto file = std::string("deck-") + theme + (phone ? "-phone" : "") + ".png";
                std::ofstream(std::filesystem::path(out) / file, std::ios::binary).write(png.data(), std::streamsize(png.size()));
            }
        }
    }

    if (!failures) std::printf("deck tests ok\n");
    return failures ? 1 : 0;
}
