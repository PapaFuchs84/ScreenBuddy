// © 2026 FuchsLabs – Tests ohne Netz und ohne Display: fl-tests.exe [render <ordner>]
#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <set>
#include <fstream>

#include "config.h"
#include "output.h"
#include "friends.h"
#include "audio_levels.h"
#include "ha.h"
#include "gfx.h"
#include "resources.h"
#include "http.h"
#include "i18n.h"
#include "installer.h"
#include "netguard.h"
#include "render.h"
#include "theme.h"
#include "ui_pages.h"
#include "brand.h"
#include "rss.h"
#include "spotify.h"
#include "bf6.h"
#include "secure.h"
#include "util.h"
#include "touch.h"
#include "update.h"
#include "ui_logic.h"
#include "ui_shell_material.h"

using namespace fl;
namespace fs = std::filesystem;
int ai_cli_fixture(int argc,char** argv);
int test_ai_cli(bool real);
int test_ai_status(const std::filesystem::path& output = {});

static int g_fail = 0, g_ok = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (cond) ++g_ok;                                                        \
        else {                                                                   \
            ++g_fail;                                                            \
            std::printf("FEHLER %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
        }                                                                        \
    } while (0)
#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        auto _a = (a);                                                           \
        auto _b = (b);                                                           \
        if (_a == _b) ++g_ok;                                                    \
        else {                                                                   \
            ++g_fail;                                                            \
            std::printf("FEHLER %s:%d: %s\n", __FILE__, __LINE__, #a " == " #b); \
        }                                                                        \
    } while (0)

static void save_png(const fs::path& p, const Image& img) {
    std::ofstream f(p, std::ios::binary);
    std::string png = encode_png(img);
    f.write(png.data(), (std::streamsize)png.size());
}

static void test_config() {
    auto tmp = fs::temp_directory_path() / "fl-test-config.toml";
    fs::remove(tmp);
    ojson cfg = config::load(tmp);
    CHECK_EQ(cfg["ui"]["port"].get<int>(), 8765);
    CHECK_EQ(cfg["display"]["pages"].size(), 10u);
    ojson in = {{"display", {{"brightness", "250"}, {"theme", "dunkel"}, {"color_bg", "#aabbcc"}}},
                {"discord", {{"token", "geheim"}, {"guild_ids", {"123456789012345678", " ", "5"}}}},
                {"rss", {{"feeds", {"a.de", "a.de", " b.de "}}}}};
    ojson m = config::merge(cfg, in);
    CHECK_EQ(m["display"]["brightness"].get<int>(), 100);
    CHECK_EQ(m["display"]["color_bg"].get<std::string>(), std::string("#AABBCC"));
    CHECK_EQ(m["discord"]["guild_ids"].size(), (size_t)2);
    CHECK_EQ(m["rss"]["feeds"].size(), (size_t)2);
    // Streaming-Neustarts: Standardwerte, Region, Anbieter-Zeilen, Key-Prüfung
    CHECK_EQ(cfg["streaming"]["providers"].size(), (size_t)7);
    CHECK_EQ(cfg["streaming"]["api_key"].get<std::string>(), std::string(""));
    ojson sm = config::merge(cfg, {{"streaming", {{"region", "at"}, {"max_items", 99}, {"refresh_minutes", 5},
                                                  {"providers", {"8|Netflix", "x", "8|doppelt", " 337 ", "350|A|B"}}}}});
    CHECK_EQ(sm["streaming"]["region"].get<std::string>(), std::string("AT"));
    CHECK_EQ(sm["streaming"]["max_items"].get<int>(), 6);
    CHECK_EQ(sm["streaming"]["refresh_minutes"].get<int>(), 60);
    CHECK_EQ(sm["streaming"]["providers"], ojson::array({"8|Netflix", "337", "350|A B"}));
    bool bad_region = false, bad_key = false;
    try { config::merge(cfg, {{"streaming", {{"region", "Deutschland"}}}}); } catch (const std::invalid_argument&) { bad_region = true; }
    try { config::merge(cfg, {{"streaming", {{"api_key", "zu kurz & ungültig"}}}}); } catch (const std::invalid_argument&) { bad_key = true; }
    CHECK(bad_region && bad_key);
    // Der Key kommt nie in die öffentliche Sicht
    ojson keyed = config::merge(cfg, {{"streaming", {{"api_key", "0123456789abcdef0123456789abcdef"}}}});
    CHECK_EQ(keyed["streaming"]["api_key"].get<std::string>(), std::string("0123456789abcdef0123456789abcdef"));
    ojson pub_stream = config::public_view(keyed);
    CHECK(pub_stream["streaming"]["api_key"].get<std::string>().empty() && pub_stream["streaming"]["api_key_set"].get<bool>());
    bool threw = false;
    try {
        config::merge(cfg, {{"display", {{"theme", "rosa"}}}});
    } catch (const std::invalid_argument& e) {
        threw = std::string(e.what()).find("display.theme: erlaubt:") == 0;
    }
    CHECK(threw);
    threw = false;
    try {
        config::merge(cfg, {{"display", {{"touch", "ja"}}}});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    // Darstellung des nativen Einstellungsfensters: auto/hell/dunkel
    CHECK_EQ(cfg["ui"]["settings_theme"].get<std::string>(), std::string("auto"));
    CHECK_EQ(config::merge(cfg, {{"ui", {{"settings_theme", "dunkel"}}}})["ui"]["settings_theme"].get<std::string>(), std::string("dunkel"));
    threw = false;
    try {
        config::merge(cfg, {{"ui", {{"settings_theme", "rosa"}}}});
    } catch (const std::invalid_argument& e) {
        threw = std::string(e.what()).find("ui.settings_theme") == 0;
    }
    CHECK(threw);
    // Companion: standardmäßig aus, Port 8777; nie 8765 bzw. der Port der Einstellungsseite
    CHECK(!cfg["companion"]["enabled"].get<bool>());
    CHECK_EQ(cfg["companion"]["port"].get<int>(), 8777);
    CHECK_EQ(config::merge(cfg, {{"display", {{"output", "network"}}}})["display"]["output"].get<std::string>(), std::string("network"));
    for (ojson bad : {ojson{{"companion", {{"enabled", true}, {"port", 8765}}}},
                      ojson{{"companion", {{"enabled", true}, {"port", 9000}}}, {"ui", {{"port", 9000}}}}}) {
        threw = false;
        try {
            config::merge(cfg, bad);
        } catch (const std::invalid_argument& e) {
            threw = std::string(e.what()).find("companion.port") == 0;
        }
        CHECK(threw);
    }
    CHECK_EQ(config::merge(cfg, {{"companion", {{"port", 8765}}}})["companion"]["port"].get<int>(), 8765);  // aus: egal
    auto separate = config::merge(cfg, {{"display", {{"visible_pages", {"system"}}, {"page_seconds", 60}}},
        {"companion", {{"pages", {"rss", "rss", "invalid", "system"}}, {"page_seconds", 5}}}});
    CHECK_EQ(separate["display"]["visible_pages"], ojson::array({"system"}));
    CHECK_EQ(separate["companion"]["pages"], ojson::array({"rss","system"}));
    CHECK_EQ(separate["display"]["page_seconds"].get<int>(), 60);
    CHECK_EQ(separate["companion"]["page_seconds"].get<int>(), 5);
    CHECK(config::merge(cfg, {{"companion", {{"pages", ojson::array()}}}})["companion"]["pages"].empty());
    // Plugin-Seiten stehen in Reihenfolge und Auswahl; unbekannte Schlüssel fallen weg
    auto with_plugin = config::merge(cfg, {{"display", {{"pages", {"plugin:wetter", "system", "x:y", "plugin:wetter"}},
                                                        {"visible_pages", {"system", "plugin:wetter", "plugin:"}}}}});
    CHECK_EQ(with_plugin["display"]["pages"][0], ojson("plugin:wetter"));
    CHECK_EQ(with_plugin["display"]["pages"][1], ojson("system"));
    CHECK_EQ(with_plugin["display"]["pages"].size(), 11u);
    CHECK_EQ(with_plugin["display"]["visible_pages"], ojson::array({"system", "plugin:wetter"}));
    CHECK(config::is_page_key("plugin:wetter"));
    CHECK(!config::is_page_key("plugin:"));
    CHECK(!config::is_page_key("wetter"));
    ojson pub = config::public_view(m);
    CHECK_EQ(pub["discord"]["token"].get<std::string>(), std::string(""));
    CHECK(pub["discord"]["token_set"].get<bool>());
    CHECK(pub["discord"]["guild_ids"][0].is_string());
    config::save(tmp, m);
    std::string text;
    {
        std::ifstream f(tmp);
        text.assign((std::istreambuf_iterator<char>(f)), {});
    }
    CHECK(text.find("geheim") == std::string::npos);  // Token nie im Klartext
    CHECK(text.find("dpapi:") != std::string::npos);
    ojson back = config::load(tmp);
    CHECK_EQ(back["discord"]["token"].get<std::string>(), std::string("geheim"));
    CHECK_EQ(back["display"]["theme"].get<std::string>(), std::string("dunkel"));
    CHECK_EQ(back["discord"]["guild_ids"][1].get<uint64_t>(), 123456789012345678ull);
    CHECK(!config::token_is_plaintext(tmp));
    fs::remove(tmp);
    // Zeichen, die TOML sprengen würden
    ojson odd = config::merge(cfg, {{"display", {{"title", "a\"b\\c\td"}}}});
    config::save(tmp, odd);
    CHECK_EQ(config::load(tmp)["display"]["title"].get<std::string>(), std::string("a\"b\\c\td"));
    fs::remove(tmp);
    fs::path bak = tmp;
    bak.replace_extension(".toml.bak");
    fs::remove(bak);
}

static void test_secure() {
    std::string p = secure::protect("Hallo Welt ✓");
    CHECK(secure::is_protected(p));
    CHECK_EQ(secure::unprotect(p), std::string("Hallo Welt ✓"));
    CHECK_EQ(secure::unprotect("klartext"), std::string("klartext"));
    CHECK_EQ(secure::unprotect("dpapi:!!!"), std::string(""));
    CHECK_EQ(secure::base64_encode("abc"), std::string("YWJj"));
    CHECK_EQ(secure::base64_decode("YWI="), std::string("ab"));
    // Datei mit einem von Version 1.x (Python) verschlüsselten Wert, falls vorhanden
    if (const char* f = std::getenv("FL_PY_DPAPI")) {
        std::ifstream in(f);
        std::string v;
        std::getline(in, v);
        CHECK_EQ(secure::unprotect(trim(v)), std::string("kompatibel-1.x"));
    }
}

static void test_i18n() {
    i18n::set_lang("en");
    CHECK_EQ(tr("Spielt Battlefield 6 · 42 min"), std::string("Playing Battlefield 6 · 42 min"));
    CHECK_EQ(tr("Hört Numb – Linkin Park"), std::string("Listening to Numb – Linkin Park"));
    CHECK_EQ(tr("Seite 1/3 · Stand 20:15"), std::string("Page 1/3 · Updated 20:15"));
    CHECK_EQ(tr("display.theme: erlaubt: hell, dunkel"), std::string("display.theme: allowed: hell, dunkel"));
    CHECK_EQ(tr("12 Freunde, 3 online"), std::string("12 friends, 3 online"));
    CHECK_EQ(tr("Unbekannt"), std::string("Unbekannt"));
    CHECK_EQ(tr("Nicht verfügbar"), std::string("Unavailable"));
    CHECK_EQ(tr("3 Entitäten"), std::string("3 entities"));
    CHECK_EQ(tr("Rang 174 · First Lieutenant III"), std::string("Rank 174 · First Lieutenant III"));
    CHECK_EQ(tr("An"), std::string("An"));   // Namen wie "An" bleiben unverändert
    CHECK_EQ(ha::format_value("on"), std::string("On"));
    i18n::set_lang("de");
    CHECK_EQ(tr("Spielt X"), std::string("Spielt X"));
}

static void test_rss() {
    std::string rss2 = R"(<?xml version="1.0"?><rss version="2.0" xmlns:dc="http://purl.org/dc/elements/1.1/"><channel>
<title>Mein &amp; Blog</title><item><title><![CDATA[Hallo <b>Welt</b>]]></title><pubDate>Wed, 02 Oct 2002 13:00:00 GMT</pubDate>
<link> https://x.de/1 </link></item><item><title>Zwei</title><dc:date>2024-01-31T10:00:00+02:00</dc:date></item></channel></rss>)";
    auto p = rss::parse_feed(rss2, "x.de");
    CHECK(p.has_value());
    if (p) {
        CHECK_EQ(p->name, std::string("Mein & Blog"));
        CHECK_EQ(p->posts.size(), (size_t)2);
        CHECK_EQ(p->posts[0].title, std::string("Hallo Welt"));
        CHECK_EQ(p->posts[0].link, std::string("https://x.de/1"));
        CHECK(p->posts[0].published && *p->posts[0].published == 1033563600);
        CHECK(p->posts[1].published && *p->posts[1].published == 1706688000);
    }
    std::string atom = R"(<feed xmlns="http://www.w3.org/2005/Atom"><title>Atom-Blog</title>
<entry><title>Eintrag</title><updated>2024-01-31T08:00:00Z</updated><link href="https://a/b"/></entry></feed>)";
    auto a = rss::parse_feed(atom, "a");
    CHECK(a && a->name == "Atom-Blog" && a->posts.size() == 1 && a->posts[0].link == "https://a/b");
    std::string rdf = R"(<rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#" xmlns="http://purl.org/rss/1.0/">
<channel><title>RDF</title></channel><item><title>R1</title></item></rdf:RDF>)";
    auto r = rss::parse_feed(rdf, "fallback");
    CHECK(r && r->posts.size() == 1 && r->posts[0].title == "R1" && r->name == "fallback");
    std::string latin = "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><rss><channel><title>Gr\xFC\xDF" "e</title>"
                        "<item><title>\xC4pfel</title></item></channel></rss>";
    auto l = rss::parse_feed(latin, "l");
    CHECK(l && l->name == "Grüße" && l->posts[0].title == "Äpfel");
    CHECK(!rss::parse_feed("<!DOCTYPE x [<!ENTITY a \"b\">]><rss/>", "x"));
    CHECK(!rss::parse_feed("kein xml", "x"));
    CHECK(rss::parse_date("Tue, 1 Oct 2024 10:00 +0200") == 1727769600);
    CHECK(rss::parse_date("2024-10-01") == 1727740800);
    auto links = rss::discover(R"(<html><link rel="alternate" type="application/rss+xml" href="/feed.xml?a=1&amp;b=2"></html>)",
                               "https://blog.de/post/1");
    CHECK(!links.empty() && links[0] == "https://blog.de/feed.xml?a=1&b=2");
    CHECK_EQ(links.back(), std::string("https://blog.de/index.xml"));
    CHECK_EQ(rss::html_unescape("&auml;&#228;&#xE4;&bogus;"), std::string("äää&bogus;"));
}

static void test_urls() {
    CHECK_EQ(http::url_join("https://a.de/x/y.html", "z.xml"), std::string("https://a.de/x/z.xml"));
    CHECK_EQ(http::url_join("https://a.de/x/y.html", "../z"), std::string("https://a.de/z"));
    CHECK_EQ(http::url_join("https://a.de/x/", "/feed"), std::string("https://a.de/feed"));
    CHECK_EQ(http::url_join("https://a.de/x", "//b.de/f"), std::string("https://b.de/f"));
    CHECK_EQ(http::url_join("https://a.de/x", "http://c.de/"), std::string("http://c.de/"));
    auto u = http::parse_url("https://www.heise.de:8443/rss?x=1");
    CHECK(u.valid && u.host == "www.heise.de" && u.port == 8443 && u.path == "/rss?x=1");
    CHECK(!http::parse_url("ftp://x").valid);
}

static void test_netguard() {
    for (auto ip : {"127.0.0.1", "10.1.2.3", "192.168.178.1", "172.16.0.1", "169.254.1.1", "100.64.0.1", "0.0.0.0", "::1",
                    "fe80::1", "fd00::1", "::ffff:192.168.0.1", "224.0.0.1", "2001:db8::1"})
        CHECK(!netguard::is_global_ip(ip));
    for (auto ip : {"1.1.1.1", "8.8.8.8", "2606:4700:4700::1111", "::ffff:8.8.8.8"}) CHECK(netguard::is_global_ip(ip));
    CHECK(!netguard::public_url("http://localhost/feed"));
    CHECK(!netguard::public_url("http://127.0.0.1:8765/api/quit"));
    CHECK(!netguard::public_url("file:///c:/x"));
}

static void test_friends() {
    // Werte wie difflib.SequenceMatcher(None, a, b).ratio()
    CHECK(std::abs(friends::similarity("fuchsbau", "fuchsbaux") - 0.9411764705882353) < 1e-9);
    CHECK(std::abs(friends::similarity("abcd", "bcde") - 0.75) < 1e-9);
    CHECK(std::abs(friends::similarity("papafox", "papafuchs") - 0.625) < 1e-9);
    CHECK_EQ(friends::norm("Ünïcödé-Fuchs_84"), std::string("unicodefuchs84"));
    std::vector<friends::Account> acc = {
        {"discord", "1", "Basti", "online", "Spielt BF6"}, {"steam", "765", "basti", "offline"}, {"xbox", "x1", "B4sti", "online"},
        {"steam", "766", "Lena", "idle"}};
    auto merged = friends::merge_accounts(acc, {}, true);
    CHECK_EQ(merged.size(), (size_t)3);
    CHECK(merged[0].name == "Basti" && merged[0].platforms.size() == 2 && merged[0].activity == "Spielt BF6");
    auto linked = friends::merge_accounts(acc, {"Basti|discord:1|xbox:B4sti|steam:765"}, true);
    CHECK_EQ(linked.size(), (size_t)2);
    CHECK_EQ(linked[0].platforms.size(), (size_t)3);
    ojson accounts = ojson::array();
    for (auto& a : acc) accounts.push_back({{"platform", a.platform}, {"id", a.uid}, {"name", a.name}});
    ojson sug = friends::suggest_links(accounts, {}, true);
    CHECK(!sug.empty());
    nlohmann::json steam = nlohmann::json::parse(
        R"({"response":{"players":[{"steamid":"7656","personaname":"Fuchs 🦊","personastate":1,"gameextrainfo":"Battlefield 6","avatarmedium":"https://a/b.jpg"}]}})");
    auto sp = friends::parse_steam_players(steam);
    CHECK(sp.size() == 1 && sp[0].name == "Fuchs" && sp[0].activity == "Spielt Battlefield 6" && sp[0].status == "online");
    nlohmann::json xbox = nlohmann::json::parse(
        R"({"content":{"people":[{"xuid":"1","gamertag":"Fox","presenceState":"Online","presenceText":"Playing Halo"},{"xuid":"2","gamertag":"Off","presenceState":"Offline","presenceText":"Zuletzt online"}]}})");
    auto xp = friends::parse_xbox_people(xbox);
    CHECK(xp.size() == 2 && xp[0].activity == "Spielt Halo" && xp[1].status == "offline" && xp[1].activity.empty());
}

static void test_ui_logic() {
    using namespace fl::ui::logic;
    CHECK(normalize_hex("#aBc") == std::optional<std::string>("#AABBCC"));
    CHECK(normalize_hex(" 12ef90 ") == std::optional<std::string>("#12EF90"));
    CHECK(!normalize_hex("") && !normalize_hex("#12") && !normalize_hex("#GG0000") && !normalize_hex("#1234567"));
    CHECK_EQ(lines_join(lines_of(" a \r\n\r\nb\nc\r")), std::string("a\r\nb\r\nc"));
    CHECK_EQ(lines_of("").size(), (size_t)0);
    CHECK_EQ(lines_join(id_list("12, 34;12\n5x6")), std::string("12\r\n34\r\n5\r\n6"));
    CHECK_EQ(set_id("1\r\n2", "3", true), std::string("1\r\n2\r\n3"));
    CHECK_EQ(set_id("1\r\n2", "2", true), std::string("1\r\n2"));
    CHECK_EQ(set_id("1\r\n2\r\n3", "2", false), std::string("1\r\n3"));
    CHECK_EQ(set_id("1", "9", false), std::string("1"));
    // Verknüpfen: neue Zeile, vorhandene erweitern, keine Doppelten
    auto l1 = link_accounts({}, {"steam", "765", "Basti"}, {"xbox", "B4sti", "B4sti"});
    CHECK_EQ(l1.size(), (size_t)1);
    CHECK_EQ(l1[0], std::string("Basti|steam:765|xbox:B4sti"));
    auto l2 = link_accounts(l1, {"xbox", "b4sti", "B4sti"}, {"discord", "1", "Basti"});
    CHECK_EQ(l2.size(), (size_t)1);
    CHECK_EQ(l2[0], std::string("Basti|steam:765|xbox:B4sti|discord:1"));
    auto l3 = link_accounts(l2, {"steam", "766", "Lena"}, {"xbox", "lena", "lena"});
    CHECK_EQ(l3.size(), (size_t)2);
    // Die Verknüpfung versteht friends.cpp
    ojson accounts = ojson::array({{{"platform", "steam"}, {"id", "765"}, {"name", "basti"}},
                                   {{"platform", "xbox"}, {"id", "B4sti"}, {"name", "B4sti"}},
                                   {{"platform", "discord"}, {"id", "1"}, {"name", "Basti"}}});
    std::vector<fl::friends::Account> acc = {{"steam", "765", "basti"}, {"xbox", "B4sti", "B4sti"}, {"discord", "1", "Basti"}};
    CHECK_EQ(fl::friends::merge_accounts(acc, l2, false).size(), (size_t)1);
    // Anzeigenamen
    {
        std::vector<std::string> al;
        al = set_alias(al, {"steam", "765", "basti"}, "  Bastian | der Boss ");
        CHECK_EQ(al.size(), (size_t)1);
        CHECK_EQ(al[0], std::string("Bastian  der Boss|steam:765"));
        CHECK_EQ(alias_of(al, {"STEAM", "765", ""}), std::string("Bastian  der Boss"));
        al = set_alias(al, {"steam", "765", "basti"}, "Bas");  // ersetzt, kein Duplikat
        CHECK_EQ(al.size(), (size_t)1);
        CHECK_EQ(alias_of(al, {"steam", "765", ""}), std::string("Bas"));
        al = set_alias(al, {"xbox", "Lena", "Lena"}, "Lenchen");
        CHECK_EQ(al.size(), (size_t)2);
        al = set_alias(al, {"steam", "765", "basti"}, "");  // leer entfernt
        CHECK_EQ(al.size(), (size_t)1);
        CHECK_EQ(alias_of(al, {"steam", "765", ""}), std::string());
        // 40 Zeichen, nicht Bytes (Umlaute); Mehrkonten-Zeile bleibt für das andere Konto erhalten
        CHECK_EQ(from_u32(to_u32(alias_of(set_alias({}, {"steam", "9", ""}, std::string(45 * 1, 'x') + "ä"), {"steam", "9", ""}))).size(), (size_t)40);
        std::string umlauts;
        for (int i = 0; i < 30; ++i) umlauts += "ä";
        CHECK_EQ(to_u32(alias_of(set_alias({}, {"steam", "9", ""}, umlauts), {"steam", "9", ""})).size(), (size_t)30);
        auto multi = set_alias({"Max|steam:1|xbox:2"}, {"steam", "1", ""}, "");
        CHECK_EQ(multi.size(), (size_t)1);
        CHECK_EQ(multi[0], std::string("Max|xbox:2"));
        CHECK_EQ(alias_of(multi, {"steam", "1", ""}), std::string());
        CHECK_EQ(set_alias({"Max|steam:1"}, {"steam", "1", ""}, "").size(), (size_t)0);
        // friends.cpp: Alias auf verknüpfter Person (über zweites Konto), Plattformname bleibt Gruppenname sonst
        std::vector<std::string> al2 = {"Chef|xbox:b4sti"};
        auto merged = fl::friends::merge_accounts(acc, l2, false, al2);
        CHECK_EQ(merged.size(), (size_t)1);
        CHECK_EQ(merged[0].name, std::string("Chef"));
        CHECK_EQ(fl::friends::merge_accounts(acc, l2, false)[0].name, std::string("Basti"));
        // Alias nach Handle/Name und für Einzelkonten
        std::vector<fl::friends::Account> solo = {{"steam", "1", "Anna"}, {"discord", "2", "Ben"}};
        auto s = fl::friends::merge_accounts(solo, {}, true, {"Annchen|steam:1", "Benni|discord:2"});
        CHECK_EQ(s.size(), (size_t)2);
        CHECK_EQ(s[0].name, std::string("Annchen"));
        CHECK_EQ(s[1].name, std::string("Benni"));
        // Nur-Discord-Liste
        fl::Friend d;
        d.name = "Ben";
        d.ids["discord"] = "2";
        std::vector<fl::Friend> dl = {d};
        fl::friends::apply_aliases(dl, {"Benni|discord:2"});
        CHECK_EQ(dl[0].name, std::string("Benni"));
    }
    // Home-Assistant-Entitäten
    std::vector<std::string> ents;
    CHECK_EQ(add_entity(ents, "Sensor.Temp", 4), std::string());
    CHECK_EQ(add_entity(ents, "sensor.temp", 4), std::string());  // schon da
    CHECK_EQ(ents.size(), (size_t)1);
    CHECK_EQ(add_entity(ents, "kein id", 4), std::string("invalid"));
    CHECK_EQ(add_entity(ents, "sensor", 4), std::string("invalid"));
    ents = {"sensor.a|Küche", "sensor.b", "light.c", "switch.d"};
    CHECK_EQ(add_entity(ents, "sensor.e", 4), std::string("full"));
    remove_entity(ents, "sensor.a");
    CHECK(ents.size() == 3 && ents[0] == "sensor.b" && !has_entity(ents, "sensor.a"));
    CHECK(entity_id_of("Sensor.A | Küche") == "sensor.a");
    // Lesbarkeit
    CHECK(color_warnings({{"text", "#111111"}, {"bg", "#FFFFFF"}, {"card", "#EEEEEE"}, {"muted", "#555555"}, {"accent", "#003366"}}).empty());
    auto w = color_warnings({{"text", "#CCCCCC"}, {"bg", "#FFFFFF"}, {"card", "#EEEEEE"}});
    CHECK(w.size() == 2 && w[0] == "text_bg" && w[1] == "text_card");
    CHECK(color_warnings({{"text", "#CCCCCC"}}).empty());  // unvollständig: nichts zu prüfen
    // Filter: Suche ohne Groß/Kleinschreibung, Angehakte zuerst, Obergrenze
    std::vector<std::string> names = {"Anna", "Bernd", "Anja", "Clara"};
    auto idx = filter_indices(names, {false, false, true, false}, "AN", 10);
    CHECK(idx.size() == 2 && idx[0] == 2 && idx[1] == 0);
    CHECK_EQ(filter_indices(names, {}, "", 3).size(), (size_t)3);
    CHECK(filter_indices(names, {}, "xyz", 3).empty());
    // QR: quadratisch, weiße Ruhezone, dunkle Module
    Image qr = qr_image("screenbuddy://pair?x=1", 4);
    CHECK(qr.w == qr.h && qr.w > 40 && qr.px.front() == 0xFFFFFFFFu);
    CHECK(std::count(qr.px.begin(), qr.px.end(), 0xFF000000u) > 100);
}
static void test_bf6_platforms() {
    // gametools akzeptiert für PC nur noch "pc"; "ea" bleibt als Rückfall, PSN/Xbox mit Alternativen
    auto pc = bf6::platform_candidates("pc");
    CHECK(pc.size() == 2 && pc[0] == "pc" && pc[1] == "ea");
    CHECK(bf6::platform_candidates("steam")[0] == "pc");
    CHECK(bf6::platform_candidates("psn")[0] == "psn" && bf6::platform_candidates("xbox")[0] == "xboxseries");
    CHECK(bf6::platform_candidates("unbekannt")[0] == "pc");
    auto n = bf6::name_candidates("P4p4F0x");
    CHECK(n.size() == 2 && n[0] == "P4p4F0x" && n[1] == "p4p4f0x");
    CHECK(bf6::name_candidates("abc").size() == 1);
    // Spieler-ID im Eintrag: "Name#id" / "Name@psn#id", alte Formate unverändert
    auto e = bf6::parse_entry_full("schmieselbeehee#1008293746");
    CHECK(e.name == "schmieselbeehee" && e.platform == "pc" && e.id == "1008293746");
    e = bf6::parse_entry_full(" Fox@psn#1234567 ");
    CHECK(e.name == "Fox" && e.platform == "psn" && e.id == "1234567");
    e = bf6::parse_entry_full("Fox@XBOX");
    CHECK(e.name == "Fox" && e.platform == "xbox" && e.id.empty());
    e = bf6::parse_entry_full("Fox");
    CHECK(e.name == "Fox" && e.platform == "pc" && e.id.empty());
    e = bf6::parse_entry_full("Fox#1234");  // kurze Zahl = Teil des Gamertags, keine ID
    CHECK(e.name == "Fox#1234" && e.id.empty());
    e = bf6::parse_entry_full("Fox #1@xbox");
    CHECK(e.name == "Fox #1" && e.platform == "xbox" && e.id.empty());
    e = bf6::parse_entry_full("Fox@unbekannt#123456");
    CHECK(e.name == "Fox@unbekannt" && e.platform == "pc" && e.id == "123456");
    e = bf6::parse_entry_full("#1234567");  // nur eine Zahl: bleibt Name
    CHECK(e.name == "#1234567" && e.id.empty());
    CHECK(bf6::parse_entry("Fox@psn#1234567") == std::make_pair(std::string("Fox"), std::string("psn")));
    CHECK(bf6::parse_entry("Fox")  == std::make_pair(std::string("Fox"), std::string("pc")));
    // ID aus JSON und Suchtreffer (Name nur exakt bzw. ohne Groß/Klein, sonst keine ID)
    CHECK(bf6::json_id(nlohmann::json(1008293746LL)) == "1008293746" && bf6::json_id(nlohmann::json(" 77 ")) == "77");
    CHECK(bf6::json_id(nlohmann::json(0)).empty() && bf6::json_id(nlohmann::json()).empty() && bf6::json_id(nlohmann::json(false)).empty());
    auto res = nlohmann::json::parse(R"({"results":[{"name":"abc","id":1},{"userName":"ABC","personaId":"22"},{"name":"abcd","id":3}]})");
    CHECK(bf6::pick_search_id(res, "ABC") == "22" && bf6::pick_search_id(res, "abc") == "1");
    CHECK(bf6::pick_search_id(res, "AbC") == "1");
    CHECK(bf6::pick_search_id(res, "xyz").empty() && bf6::pick_search_id(nlohmann::json::parse(R"({"results":[]})"), "abc").empty());
    CHECK(bf6::pick_search_id(nlohmann::json::parse(R"([{"name":"Fox","nucleusId":99}])"), "fox") == "99");
    // HTTP 5xx = "Quelle gestört", 404 und Netzwerkfehler (Status 0) bleiben "nicht gefunden"
    CHECK(bf6::is_server_error(500) && bf6::is_server_error(502) && bf6::is_server_error(503) && bf6::is_server_error(599));
    CHECK(!bf6::is_server_error(0) && !bf6::is_server_error(200) && !bf6::is_server_error(404) && !bf6::is_server_error(429) &&
          !bf6::is_server_error(499) && !bf6::is_server_error(600));
    CHECK_EQ(bf6::failure_text(true), std::string("Quelle gestört"));
    CHECK_EQ(bf6::failure_text(false), std::string("nicht gefunden"));
    CHECK_EQ(i18n::to_english(bf6::failure_text(true)), std::string("source unavailable"));
    const auto global = nlohmann::json::parse(R"({"personaId":111222333,"personaName":"FoxOne","userId":4445556667})");
    CHECK_EQ(bf6::pick_global_ids(global, "foxone").first, std::string("111222333"));
    CHECK_EQ(bf6::pick_global_ids(global, "foxone").second, std::string("4445556667"));
    CHECK(bf6::pick_global_ids(global, "anders").first.empty());
    CHECK(bf6::pick_global_ids(nlohmann::json::parse(R"({"personaId":0,"personaName":null})"), "x").first.empty());
    const auto both = bf6::parse_entry_full("Fox@psn#1000000000001#1000000000002");
    CHECK(both.name == "Fox" && both.platform == "psn" && both.id == "1000000000001" && both.user_id == "1000000000002");
    CHECK(bf6::parse_entry_full("Fox#1234#1000000000001").name == "Fox#1234");
    // Speicher der letzten Werte: Schlüssel ohne "#id", Hin- und Rückweg, kaputte Daten
    CHECK_EQ(bf6::cache_key("Fox#1234567"), bf6::cache_key("fox@steam"));
    CHECK(bf6::cache_key("fox") != bf6::cache_key("fox@psn"));
    Bf6Player kept;
    kept.name = "Fox";
    kept.rank = 12;
    kept.kd = 1.5;
    kept.user_id = "42";
    kept.as_of = 1700000000;
    const Bf6Player back = bf6::player_from_json(bf6::player_to_json(kept));
    CHECK(back.rank == 12 && back.kd == 1.5 && !back.hours && back.user_id == "42" && back.as_of == 1700000000);
    CHECK(!bf6::player_from_json(nlohmann::json::parse(R"({"rank":"x","kd":null})")).rank);
    CHECK_EQ(bf6::stale_text(1700000000, 1700000000).substr(0, 6), std::string("Stand "));
    CHECK_EQ(bf6::stale_text(1700000000, 1700000000 + 5 * 86400).back(), '.');
    CHECK_EQ(i18n::to_english("Rang 12 · Stand 05.12."), std::string("Rank 12 · Updated 05.12."));
}

static void test_spotify() {
    // Slow serial writes must not expire the visible playback lease.
    {
        audio::LevelMeter meter([] {});
        meter.touch();
        meter.visible_transfer(true);
        Sleep(3100);
        CHECK(meter.active());
        meter.visible_transfer(false);
        CHECK(!meter.active());
        meter.touch();
        CHECK(meter.active());
    }
    // RFC 7636, Anhang B: bekannter PKCE-Testvektor
    CHECK_EQ(spotify::challenge_of("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"), std::string("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
    std::string v = spotify::make_verifier();
    CHECK_EQ(v.size(), (size_t)64);
    CHECK(v != spotify::make_verifier());
    const std::string raw("\xfb\xff\xfe", 3);
    CHECK_EQ(spotify::base64url(raw), std::string("-__-"));
    CHECK(spotify::valid_client_id("0123456789abcdef0123456789ABCDEF"));
    CHECK(!spotify::valid_client_id("zzzz") && !spotify::valid_client_id("") && !spotify::valid_client_id("0123456789abcdef0123456789abcdeg"));
    CHECK_EQ(spotify::redirect_uri(8765), std::string("http://127.0.0.1:8765/spotify/callback"));
    std::string url = spotify::authorize_url("abc", spotify::redirect_uri(8765), "chal", "st");
    CHECK(url.rfind("https://accounts.spotify.com/authorize?", 0) == 0);
    CHECK(url.find("code_challenge_method=S256") != std::string::npos && url.find("state=st") != std::string::npos);
    CHECK(url.find("redirect_uri=http%3A%2F%2F127.0.0.1%3A8765%2Fspotify%2Fcallback") != std::string::npos);
    CHECK(url.find("client_secret") == std::string::npos);

    nlohmann::json data = {{"is_playing", true}, {"progress_ms", 83000},
                           {"item", {{"name", "Numb"}, {"duration_ms", 187000},
                                     {"artists", {{{"name", "Linkin Park"}}, {{"name", "Jay-Z"}}}},
                                     {"album", {{"name", "Meteora"},
                                                {"images", {{{"url", "https://i.scdn.co/image/big"}, {"width", 640}},
                                                            {{"url", "https://i.scdn.co/image/mid"}, {"width", 300}},
                                                            {{"url", "https://i.scdn.co/image/small"}, {"width", 64}},
                                                            {{"url", "https://evil.example/x.png"}, {"width", 250}}}}}}}}};
    auto snap = spotify::parse_player(data, true);
    CHECK(snap.state == spotify::State::Playing && snap.playing && snap.controls);
    CHECK_EQ(snap.title, std::string("Numb"));
    CHECK_EQ(snap.artist, std::string("Linkin Park, Jay-Z"));
    CHECK_EQ(snap.album, std::string("Meteora"));
    CHECK(snap.progress_ms == 83000 && snap.duration_ms == 187000);
    CHECK_EQ(spotify::cover_url(data), std::string("https://i.scdn.co/image/mid"));   // kleinstes ab 200 px, nur Spotify-Server
    data["is_playing"] = false;
    CHECK(spotify::parse_player(data, false).state == spotify::State::Paused);
    CHECK(spotify::parse_player(nlohmann::json(), true).state == spotify::State::Idle);
    CHECK_EQ(spotify::cover_url(nlohmann::json::object()), std::string(""));
    nlohmann::json episode = {{"is_playing", true}, {"item", {{"name", "Folge 1"}, {"duration_ms", 1000}, {"show", {{"name", "Podcast"}}}}}};
    CHECK_EQ(spotify::parse_player(episode, false).artist, std::string("Podcast"));

    CHECK(url.find("user-read-recently-played") != std::string::npos);
    auto recent = nlohmann::json::parse(R"({"items":[{"track":{"name":"Song","artists":[{"name":"A"},{"name":"B"}],
        "album":{"name":"Alb","images":[{"url":"https://i.scdn.co/image/big","width":640},{"url":"https://evil.example/x","width":300}]}}}]})");
    auto rs = spotify::parse_recent(recent, true);
    CHECK(rs.state == spotify::State::Idle && rs.last_played && !rs.playing);
    CHECK_EQ(rs.title, std::string("Song"));
    CHECK_EQ(rs.artist, std::string("A, B"));
    CHECK_EQ(spotify::recent_cover_url(recent), std::string("https://i.scdn.co/image/big"));
    CHECK(!spotify::parse_recent(nlohmann::json::parse(R"({"items":[]})"), true).last_played);
    CHECK(!spotify::parse_recent(nlohmann::json(), true).last_played);
    CHECK_EQ(spotify::recent_cover_url(nlohmann::json()), std::string(""));
    CHECK_EQ(spotify::format_time(187000), std::string("3:07"));
    CHECK_EQ(spotify::format_time(-5), std::string("0:00"));
    CHECK_EQ(spotify::format_time(3725000), std::string("1:02:05"));
    spotify::Snapshot s;
    s.playing = true; s.progress_ms = 10000; s.duration_ms = 12000; s.fetched_at = 100;
    CHECK_EQ(spotify::live_progress(s, 101), 11000LL);
    CHECK_EQ(spotify::live_progress(s, 150), 12000LL);   // nie über die Dauer
    s.playing = false;
    CHECK_EQ(spotify::live_progress(s, 150), 10000LL);

    // Tasten: es gibt Treffer für alle drei, in der Kopfzeile keinen
    for (auto sz : {std::pair<int, int>{480, 320}, std::pair<int, int>{320, 480}, std::pair<int, int>{800, 480}}) {
        int hits[4] = {0, 0, 0, 0};
        for (int y = 0; y < sz.second; ++y)
            for (int x = 0; x < sz.first; ++x) {
                int b = render::SpotifyRenderer::button_at(sz.first, sz.second, x, y);
                if (b >= 0) ++hits[b];
            }
        CHECK(hits[0] > 0 && hits[1] > 0 && hits[2] > 0 && hits[3] > 0);
        CHECK_EQ(render::SpotifyRenderer::button_at(sz.first, sz.second, 2, 2), -1);
    }
    // Rendern mit Titel, ohne Cover und in den Zuständen ohne Wiedergabe
    render::SpotifyRenderer r(480, 320, "Spotify");
    CHECK_EQ(r.render(render::demo_spotify()).w, 480);
    // Amplifier: Spektrumbänder (reine Logik) und Balkenzeichnung
    {
        const int sr = 48000, n = 2048;
        std::vector<float> sine(n), silence(n, 0.f);
        for (int i = 0; i < n; ++i) sine[(size_t)i] = 0.5f * std::sin(2.0f * 3.14159265f * 1000.0f * float(i) / float(sr));
        float lv[audio::Bands], lv0[audio::Bands];
        audio::spectrum_bands(sine.data(), n, sr, lv, audio::Bands);
        audio::spectrum_bands(silence.data(), n, sr, lv0, audio::Bands);
        int peak = 0;
        for (int b = 1; b < audio::Bands; ++b) if (lv[b] > lv[peak]) peak = b;
        // 1 kHz liegt bei logarithmisch geteilten Bändern 60 Hz … 14 kHz im Band 8 oder 9 (Index ≈ 7–9)
        CHECK(peak >= 6 && peak <= 10);
        CHECK(lv[peak] > 0.5f);
        float quiet = 0; for (int b = 0; b < audio::Bands; ++b) quiet = std::max(quiet, lv0[b]);
        CHECK(quiet == 0.f);
        for (int b = 0; b < audio::Bands; ++b) CHECK(lv[b] >= 0.f && lv[b] <= 1.f);
        // Veröffentlichte Pegel müssen bei Stille vollständig verschwinden (auch Schritte < 0.012).
        float current = 1.f, published = 1.f, zero = 0.f;
        for (int step = 0; step < 32; ++step) {
            if (audio::smooth_levels(&current, &zero, 1)) published = current;
        }
        CHECK_EQ(published, 0.f);
        CHECK(!audio::smooth_levels(&current, &zero, 1));
        float full = 1.f;
        CHECK(audio::smooth_levels(&current, &full, 1));
        CHECK_EQ(current, 0.75f);
        float tiny[16] = {};
        audio::spectrum_bands(tiny, 16, sr, lv, audio::Bands);   // zu wenig Samples: alles 0, kein Absturz
        CHECK(lv[0] == 0.f);
        std::vector<float> bars(audio::Bands, 0.7f);
        auto with = r.render(render::demo_spotify(), 0, &bars), without = r.render(render::demo_spotify(), 0, nullptr);
        CHECK(with.px != without.px);   // Balken verändern das Bild
        spotify::Snapshot paused = render::demo_spotify(); paused.playing = false;
        CHECK(r.render(paused, 0, &bars).px == r.render(paused, 0, nullptr).px);   // bei Pause keine Balken
    }
    spotify::Snapshot idle;
    for (auto st : {spotify::State::NotSetUp, spotify::State::LoggedOut, spotify::State::Connecting, spotify::State::Idle, spotify::State::Error}) {
        idle.state = st;
        CHECK_EQ(r.render(idle).h, 320);
    }
    // Touch: ein Tipp auf die Wiedergabetaste führt zur Aktion
    int taps = 0;
    touch::Tile tile{};
    tile.box = render::Box{0, 0, 480, 320};
    tile.spotify = true;
    for (int i = 0; i < 3; ++i) tile.cells.push_back([&taps] { ++taps; });
    std::vector<touch::Tile> tiles = {tile};
    int bx = 0, by = 0;
    for (int y = 0; y < 320 && !bx; ++y)
        for (int x = 0; x < 480; ++x)
            if (render::SpotifyRenderer::button_at(480, 320, x, y) == 1) { bx = x; by = y; break; }
    auto* act = touch::action_at(tiles, bx, by);
    CHECK(act != nullptr);
    if (act) (*act)();
    CHECK_EQ(taps, 1);
    CHECK(touch::action_at(tiles, 2, 2) == nullptr);
    // Cover öffnet auch ohne Premium/Steueraktionen; Wiedergabetasten bleiben inaktiv.
    tile.cells.assign(4, {});
    int coverTaps = 0;
    tile.cells[render::SpotifyRenderer::COVER] = [&coverTaps] { ++coverTaps; };
    tile.box = {480, 0, 480, 320};
    tiles = {tile};
    auto* coverAction = touch::action_at(tiles, 500, 100);
    CHECK(coverAction != nullptr);
    if (coverAction) (*coverAction)();
    CHECK_EQ(coverTaps, 1);
    CHECK(touch::action_at(tiles, 480 + bx, by) == nullptr);
    tiles[0].cells[render::SpotifyRenderer::COVER] = {};
    CHECK(touch::action_at(tiles, 500, 100) == nullptr);
}
static void test_ha() {    auto sp = ha::parse_spec(" sensor.wohnzimmer_temp | Wohnzimmer ");
    CHECK(sp && sp->id == "sensor.wohnzimmer_temp" && sp->label == "Wohnzimmer");
    CHECK(!ha::parse_spec("Sensor.X"));
    CHECK(!ha::parse_spec("kein id"));
    CHECK(!ha::parse_spec("sensor.a/../b"));
    CHECK(ha::toggle_domain("switch.x") && ha::toggle_domain("light.x") && ha::toggle_domain("input_boolean.x"));
    CHECK(!ha::toggle_domain("lock.haustuer") && !ha::toggle_domain("cover.garage") && !ha::toggle_domain("sensor.x"));
    CHECK_EQ(ha::base_url("http://homeassistant.local:8123/"), std::string("http://homeassistant.local:8123"));
    CHECK_EQ(ha::base_url("192.168.1.5:8123"), std::string("http://192.168.1.5:8123"));
    CHECK_EQ(ha::base_url("https://ha.example.org/lovelace/0"), std::string("https://ha.example.org"));
    CHECK_EQ(ha::base_url("http://user:pw@host:8123"), std::string(""));
    CHECK_EQ(ha::base_url(""), std::string(""));
    CHECK_EQ(ha::format_value("21.53"), std::string("21,5"));
    CHECK_EQ(ha::format_value("2840"), std::string("2840"));
    CHECK_EQ(ha::format_value("0.05"), std::string("0,05"));
    CHECK_EQ(ha::format_value("on"), std::string("An"));
    CHECK_EQ(ha::format_value("Sonnig"), std::string("Sonnig"));
    nlohmann::json st = {{"entity_id", "switch.kaffee"}, {"state", "on"}, {"attributes", {{"friendly_name", "Kaffeemaschine"}}}};
    auto e = ha::parse_state(st, {"switch.kaffee", ""}, true);
    CHECK(e.available && e.on && e.toggle && e.name == "Kaffeemaschine");
    CHECK(!ha::parse_state(st, {"switch.kaffee", ""}, false).toggle);   // ohne Touch nie schaltbar
    nlohmann::json off = {{"state", "unavailable"}, {"attributes", {}}};
    CHECK(!ha::parse_state(off, {"switch.kaffee", "Eigen"}, true).available);
    nlohmann::json se = {{"state", "21.5"}, {"attributes", {{"unit_of_measurement", "°C"}}}};
    CHECK_EQ(ha::parse_state(se, {"sensor.t", ""}, true).unit, std::string("°C"));
    CHECK(!ha::parse_state(se, {"sensor.t", ""}, true).toggle);
    // Konfiguration: höchstens 4 Entitäten, Token verschlüsselt/verborgen, ohne Touch keine Schalter im Client
    ojson cfg = config::load(fs::temp_directory_path() / "fl-test-ha-none.toml");
    ojson m = config::merge(cfg, {{"homeassistant", {{"entities", {"sensor.a", "sensor.b", "sensor.c", "sensor.d", "sensor.e"}}, {"token", "geheim"}}}});
    CHECK_EQ(m["homeassistant"]["entities"].size(), (size_t)4);
    CHECK_EQ(config::public_view(m)["homeassistant"]["token"].get<std::string>(), std::string(""));
    CHECK(config::public_view(m)["homeassistant"]["token_set"].get<bool>());
    ojson hc = {{"url", "http://x:8123"}, {"token", "t"}, {"entities", {"sensor.a", "switch.b", "light.c|Lampe"}}};
    ha::HaClient no_touch(hc, false, nullptr), with_touch(hc, true, nullptr);
    CHECK_EQ(no_touch.entities().size(), (size_t)1);
    CHECK_EQ(with_touch.entities().size(), (size_t)3);
    // Kacheln und Treffer
    auto cs = render::HaRenderer::cells(4, 480, 320);
    CHECK_EQ(cs.size(), (size_t)4);
    CHECK_EQ(render::HaRenderer::cell_at(480, 320, 4, 100, 80), 0);
    CHECK_EQ(render::HaRenderer::cell_at(480, 320, 4, 400, 80), 1);
    CHECK_EQ(render::HaRenderer::cell_at(480, 320, 4, 100, 250), 2);
    CHECK_EQ(render::HaRenderer::cell_at(480, 320, 4, 400, 250), 3);
    CHECK_EQ(render::HaRenderer::cell_at(480, 320, 4, 100, 10), -1);   // Kopfzeile
    CHECK_EQ(render::HaRenderer::cell_at(480, 320, 3, 400, 250), 2);   // dritte Kachel über die ganze Breite
    CHECK_EQ(render::HaRenderer::cell_at(960, 640, 4, 800, 500), 3);   // skaliertes Display
}

// Systemansicht: Tippen auf RAM / Datenträger / Netzwerk
static void test_system_touch() {
    using S = render::SysRenderer;
    CHECK_EQ(S::zone_at(480, 320, 380, 60), (int)S::ZONE_RAM);
    CHECK_EQ(S::zone_at(480, 320, 380, 120), (int)S::ZONE_DISK);
    CHECK_EQ(S::zone_at(480, 320, 380, 250), (int)S::ZONE_NET);
    CHECK_EQ(S::zone_at(480, 320, 100, 60), -1);    // CPU-Karte links
    CHECK_EQ(S::zone_at(480, 320, 380, 10), -1);    // Kopfzeile
    CHECK_EQ(S::zone_at(480, 320, 380, 315), -1);   // Fußzeile
    CHECK_EQ(S::zone_at(960, 640, 760, 500), (int)S::ZONE_NET);   // skaliertes Display
    int hit = -1;
    touch::Tile t{{0, 0, 480, 320}};
    t.sys = true;
    for (int i = 0; i < 3; ++i) t.cells.push_back([&hit, i] { hit = i; });
    std::vector<touch::Tile> tiles{t};
    const auto* a = touch::action_at(tiles, 380, 120);
    CHECK(a != nullptr);
    if (a) (*a)();
    CHECK_EQ(hit, 1);
    CHECK(touch::action_at(tiles, 100, 120) == nullptr);
}

// Update-Hinweis: Versionsvergleich und Auswertung der GitHub-Antwort
static void test_update() {
    CHECK(update::is_newer("v2.2.0", "2.1.0"));
    CHECK(update::is_newer("2.10.0", "2.9.5"));
    CHECK(!update::is_newer("2.1.0", "2.1.0"));
    CHECK(!update::is_newer("v2.0.9", "2.1.0"));
    CHECK(!update::is_newer("2.2.0-rc1", "2.1.0"));   // Vorabversion
    CHECK(!update::is_newer("kaputt", "2.1.0"));
    auto ok = update::parse_release({{"tag_name", "v2.2.0"}, {"html_url", "https://github.com/PapaFuchs84/ScreenBuddy/releases/tag/v2.2.0"}});
    CHECK(ok.has_value());
    if (ok) CHECK_EQ(ok->version, std::string("2.2.0"));
    auto foreign = update::parse_release({{"tag_name", "v2.2.0"}, {"html_url", "https://boese.example/x"}});
    CHECK(foreign.has_value());
    if (foreign) CHECK(foreign->url.rfind(update::RELEASES_PAGE_PREFIX, 0) == 0);   // fremde Adresse wird nicht übernommen
    CHECK(!update::parse_release({{"tag_name", "v2.3.0"}, {"prerelease", true}}).has_value());
    CHECK(!update::parse_release({{"tag_name", "v2.3.0"}, {"draft", true}}).has_value());
    CHECK(!update::parse_release(nlohmann::json::array()).has_value());
}

// Nur mit FL_HA_FAKE=http://127.0.0.1:PORT (Testserver, Token testtoken123): echte Abfrage und Schalten
static void test_ha_live() {
    char* fake = nullptr;
    size_t n = 0;
    if (_dupenv_s(&fake, &n, "FL_HA_FAKE") != 0 || !fake) return;
    std::string url = fake;
    free(fake);
    ojson hc = {{"url", url}, {"token", "testtoken123"},
                {"entities", {"sensor.wohnzimmer_temperatur", "binary_sensor.fenster", "light.schreibtisch", "switch.kaffee|Kaffee", "sensor.gibts_nicht"}}};
    ha::HaClient cl(hc, true, nullptr);
    CHECK_EQ(cl.entities().size(), (size_t)4);   // höchstens 4
    cl.start();
    for (int i = 0; i < 100 && !cl.has_data(); ++i) Sleep(100);
    CHECK(cl.has_data());
    auto es = cl.entities();
    CHECK(es.size() == 4 && es[0].unit == "°C" && es[0].name == "Wohnzimmer Temperatur" && !es[0].toggle);
    CHECK(es[2].toggle && es[2].on && es[2].name == "Schreibtischlampe");
    CHECK(es[3].toggle && !es[3].on && es[3].name == "Kaffee");
    cl.request_toggle("switch.kaffee");
    bool flipped = false;
    for (int i = 0; i < 100 && !flipped; ++i) {
        Sleep(100);
        auto e2 = cl.entities();
        flipped = e2.size() == 4 && e2[3].on;
    }
    CHECK(flipped);
    cl.request_toggle("lock.haustuer");   // kein Schalter-Bereich: wird nie gesendet
    cl.request_toggle("sensor.wohnzimmer_temperatur");
    Sleep(500);
    cl.stop();
    auto r = http::get(url + "/_calls");
    CHECK_EQ(r.body, std::string("[\"switch.kaffee\"]"));
    // Falsches Token
    ojson bad = hc;
    bad["token"] = "falsch";
    try {
        ha::list_entities(url, "falsch", true);
        CHECK(false);
    } catch (const ha::HaError& e) {
        CHECK(std::string(e.what()).find("Token") != std::string::npos);
    }
    auto list = ha::list_entities(url, "testtoken123", false);
    bool has_light = false, has_lock = false;
    for (auto& e : list) { has_light |= e["id"] == "light.schreibtisch"; has_lock |= e["id"] == "lock.haustuer"; }
    CHECK(!has_light && !has_lock);   // ohne Touch keine Schalter, Schlösser nie
    CHECK(ha::list_entities(url, "testtoken123", true).size() == list.size() + 2);
}

static void test_touch_targets() {
    Friend f;
    f.ids = {{"discord", "123456789012345678"}, {"steam", "76561198000000001"}, {"xbox", "Fox #1234"}};
    f.online_on = {"discord", "steam", "xbox"};
    auto targets = touch::friend_targets(f);
    CHECK(targets.size() == 3 && targets[0].protocol == "steam" && targets[1].protocol == "discord");
    CHECK_EQ(targets[0].url, std::string("steam://friends/message/76561198000000001"));
    CHECK_EQ(targets[1].url, std::string("discord://-/users/123456789012345678"));
    CHECK_EQ(targets[2].url, std::string("https://account.xbox.com/Profile?gamertag=Fox%20%231234"));
    std::vector<std::string> launches;
    auto launcher = [&](const std::string& url) { launches.push_back(url); return true; };
    CHECK(touch::dispatch(targets, [](auto&) { return true; }, launcher));
    CHECK(launches.size() == 1 && launches[0] == targets[0].url);
    launches.clear();
    CHECK(touch::dispatch(targets, [](auto& p) { return p == "discord"; }, launcher)); // Steam fehlt -> Discord
    CHECK(launches.size() == 1 && launches[0] == targets[1].url);
    launches.clear();
    CHECK(touch::dispatch(targets, [](auto&) { return false; }, launcher)); // keine App -> Xbox im Browser
    CHECK(launches.size() == 1 && launches[0] == targets[2].url);
    CHECK(!touch::dispatch(targets, [](auto&) { return true; }, [](auto&) { return false; }));
    CHECK(!touch::dispatch({}, [](auto&) { return true; }, launcher));
    f.ids = {{"discord", "123456789012345678"}, {"xbox", "Fox #1234"}};
    targets = touch::friend_targets(f);
    CHECK(targets.size() == 2 && targets[0].protocol == "discord"); // ohne Steam: Discord vor Xbox
    f.ids = {{"xbox", "Fox #1234"}};
    targets = touch::friend_targets(f);
    CHECK(targets.size() == 1 && targets[0].protocol.empty());
    f.ids = {{"steam", "1?command=x"}, {"discord", "1/../../bad"}};
    CHECK(touch::friend_targets(f).empty());

    Bf6Player p;
    p.query = "Fox #1@xbox";
    CHECK_EQ(touch::player_targets(p)[0].url, std::string("https://gametools.network/stats/xboxone/name/Fox%20%231?game=bf6"));
    p.query = "Üni/code?x=1@psn";
    CHECK_EQ(touch::player_targets(p)[0].url, std::string("https://gametools.network/stats/ps4/name/%C3%9Cni%2Fcode%3Fx%3D1?game=bf6"));
    p.query = "Fox@steam";
    CHECK_EQ(touch::player_targets(p)[0].url, std::string("https://gametools.network/stats/pc/name/Fox?game=bf6"));
    // mit Spieler-ID (Eintrag oder Abfrage) zeigt der Link auf tracker.gg (gleiche ID wie bei gametools)
    p.query = "Fox@psn#1234567890";
    CHECK_EQ(touch::player_targets(p)[0].url, std::string("https://tracker.gg/bf6/profile/1234567890/overview"));
    p.query = "Schmieselbee@psn#1001451188320";
    CHECK_EQ(touch::player_targets(p)[0].url, std::string("https://tracker.gg/bf6/profile/1001451188320/overview"));
    p.query = "Fox"; p.id = "42424242";
    CHECK_EQ(touch::player_targets(p)[0].url, std::string("https://tracker.gg/bf6/profile/42424242/overview"));
    p.id.clear();
    p.error = "nicht gefunden";
    CHECK(touch::player_targets(p).empty());
    p.error = "Quelle gestört";
    CHECK(touch::player_targets(p).empty());
    p.error.clear(); p.query.clear();
    CHECK(touch::player_targets(p).empty());

    auto people = render::demo_friends();
    for (auto& person : people) person.ids["steam"] = std::to_string(person.user_id);
    auto rows = touch::friend_rows(people, 0, 6);
    CHECK(rows.size() == 6 && rows[0][0].url == "steam://friends/message/1");
    auto second = touch::friend_rows(people, 1, 6);
    CHECK(second.size() == 2 && second[1][0].url == "steam://friends/message/6"); // offline Tom last
    CHECK_EQ(touch::friend_rows(people, -1, 6)[1][0].url, second[1][0].url);
    CHECK_EQ(touch::friend_rows(people, 2, 6)[0][0].url, rows[0][0].url);
    CHECK(touch::friend_rows({}, 0, 6).empty());
    CHECK(touch::friend_rows(people, 0, 0).empty());
    auto players = render::demo_players();
    std::reverse(players.begin(), players.end());
    auto bfrows = touch::player_rows(players, 0, 6);
    CHECK(bfrows.size() == 6 && bfrows[0][0].url.find("/name/Fuchs?") != std::string::npos && bfrows.back().empty());
    auto saved = bfrows[0][0].url;
    players[0].query = "Changed";
    CHECK_EQ(bfrows[0][0].url, saved);  // Ziele bleiben an den angezeigten Snapshot gebunden

    std::vector<StreamItem> stream(3);
    stream[0].id = 11;
    stream[1].id = 22; stream[1].series = true;
    auto streamrows = touch::stream_rows(stream);
    CHECK_EQ(streamrows[0][0].url, std::string("https://www.themoviedb.org/movie/11"));
    CHECK_EQ(streamrows[1][0].url, std::string("https://www.themoviedb.org/tv/22"));
    CHECK(streamrows[2].empty());
    stream[0].id = 99;
    CHECK_EQ(streamrows[0][0].url, std::string("https://www.themoviedb.org/movie/11"));
    touch::Tile streamingTile{{480, 0, 480, 320}, false, streamrows};
    streamingTile.streaming = true;
    CHECK(touch::at({streamingTile}, 490, 95)->at(0).url == streamrows[1][0].url);
    CHECK(!touch::at({streamingTile}, 490, 10));
    CHECK(!touch::at({streamingTile}, 490, 150));
    CHECK(!touch::at({streamingTile}, 490, 310));
    CHECK(!touch::at({streamingTile}, 479, 95));
    for (auto [w, h] : {std::pair{480, 320}, {320, 480}, {637, 720}, {1280, 720}}) {
        int counts[6] = {};
        for (int y = 0; y < h; ++y) {
            int row = render::StreamRenderer::row_at(w, h, y);
            if (row >= 0) { CHECK(row < 6); ++counts[row]; }
        }
        for (int count : counts) CHECK(count > 0);
        CHECK_EQ(render::StreamRenderer::row_at(w, h, 0), -1);
        CHECK_EQ(render::StreamRenderer::row_at(w, h, h - 1), -1);
    }
    int spotifyLaunches = 0;
    CHECK(!touch::dispatch({{"spotify:", "spotify"}}, [](auto&) { return false; },
        [&spotifyLaunches](auto&) { ++spotifyLaunches; return true; }));
    CHECK_EQ(spotifyLaunches, 0);

    auto posts = touch::post_rows({{"", "", {}, "https://example.org/article"}, {"", "", {}, "file:///C:/evil.exe"},
                                  {"", "", {}, "steam://run/123"}, {"", "", {}, "https://example.org/\n"},
                                  {"", "", {}, "https://example.org/hidden"}});
    CHECK(posts.size() == 4 && posts[0].size() == 1 && posts[1].empty() && posts[2].empty());
    // Zeilengrenzen, Leerraum und Kopf-/Fußzeile dürfen keine fremde Zeile auswählen.
    for (auto [w, h] : {std::pair{480, 320}, {320, 480}, {637, 720}, {1280, 720}}) {
        render::Renderer renderer(w, h, "Test");
        float scale = render::scale_for(w, h);
        CHECK(render::Renderer::row_at(w, h, 0) == -1);
        CHECK(render::Renderer::row_at(w, h, h - 1) == -1);
        for (int i = 0; i < renderer.rows_per_page(); ++i)
            CHECK(render::Renderer::row_at(w, h, (int)((36 + 44 * i + 22) * scale)) == i);
    }
    std::vector<touch::Tile> tiles = {{{0, 0, 480, 320}, false, rows}, {{480, 0, 480, 320}, false, second},
                                      {{960, 0, 480, 320}, true, posts}};
    CHECK(touch::at(tiles, 10, 58) && touch::at(tiles, 10, 58)->at(0).url == rows[0][0].url);
    CHECK(touch::at(tiles, 490, 102) && touch::at(tiles, 490, 102)->at(0).url == second[1][0].url);
    CHECK(touch::at(tiles, 970, 58) && touch::at(tiles, 970, 58)->at(0).url == posts[0][0].url);
    CHECK(!touch::at(tiles, 490, 146)); // unbefüllte Zeile der letzten Unterseite
    CHECK(!touch::at(tiles, 970, 120)); // RSS-Zeile mit Dateipfad
    CHECK(!touch::at(tiles, 10, 301)); // Leerraum nach den sechs Zeilen
    CHECK(!touch::at(tiles, 10, 10));
    CHECK(!touch::at(tiles, -1, 58));
    CHECK(!touch::at(tiles, 1440, 58));
    CHECK(!touch::at(tiles, 10, 320));

    auto xbox = friends::parse_xbox_people(nlohmann::json::parse(
        R"({"people":[{"xuid":"1","gamertag":"Fox #1234","presenceState":"Online"}]})"));
    auto merged = friends::merge_accounts(xbox, {}, true);
    CHECK(merged.size() == 1 && merged[0].ids.at("xbox") == "Fox #1234" && merged[0].online_on.size() == 1);
}

static void test_render(const fs::path& out) {
    fs::create_directories(out);
    std::lock_guard rl(render::mutex());
    bool english = i18n::lang() == "en";
    for (auto [w, h, tag] : {std::tuple{480, 320, "480x320"}, std::tuple{320, 480, "320x480"}, std::tuple{1920, 720, "1920x720"},
                             std::tuple{637, 720, "637x720"}}) {
        for (auto th : {"hell", "dunkel"}) {
            render::set_theme(th);
            std::string pre = std::string(tag) + "-" + th + "-";
            render::Renderer r(w, h, "Discord-Freunde");
            save_png(out / (pre + "freunde.png"), r.render_friends(render::demo_friends(), 0, true, "", 1792606500));
            save_png(out / (pre + "welcome.png"), r.welcome("Willkommen!", "Öffne die Einstellungen über das ScreenBuddy-Symbol im "
                                                                           "Infobereich oder im Browser: 127.0.0.1:8765"));
            render::Bf6Renderer b(w, h, "Battlefield 6 · Rangliste");
            save_png(out / (pre + "bf6.png"), b.render(render::demo_players(), 0, 1792606500, 1792606500));
            render::RssRenderer rr(w, h, "Blog-Updates");
            std::vector<Post> posts = english
                ? std::vector<Post>{{"Example blog", "A short title for the preview", 1792606500 - 600, ""},
                                    {"Another blog", "Second post with a slightly longer title that wraps onto another line", 1792606500 - 7200, ""},
                                    {"Tech digest", "A longer headline for the example feed", std::nullopt, ""}}
                : std::vector<Post>{{"Beispiel-Blog", "Ein kurzer Titel für die Vorschau", 1792606500 - 600, ""},
                                    {"Noch ein Blog", "Zweiter Beitrag mit etwas längerem Titel, der umbricht und noch weiter geht als gedacht", 1792606500 - 7200, ""},
                                    {"heise online", "heise+ | Test: Sehr langer Titel mit Präfix", std::nullopt, ""}};
            save_png(out / (pre + "blogs.png"), rr.render(posts, 1792606500, 1792606500));
            const StreamLogos stream_logos = render::demo_stream_logos();
            render::StreamRenderer st(w, h, "Neu bei Streaming");
            save_png(out / (pre + "streaming.png"), st.render(StreamState::Ok, render::demo_stream(), 1792606500, 1792606500, &stream_logos));
            save_png(out / (pre + "streaming-nokey.png"), st.render(StreamState::NoKey, {}, std::nullopt, 1792606500));
            save_png(out / (pre + "streaming-error.png"), st.render(StreamState::Error, {}, std::nullopt, 1792606500));
            render::SysRenderer sr(w, h, "System", "bit");
            SysSnapshot sn;
            sn.cpu_name = "Ryzen 7 5700X";
            sn.cpu_pct = 23; sn.cpu_ghz = 4.45; sn.cpu_temp = 61; sn.cpu_fan = 1180;
            sn.gpu_name = "RTX 4070"; sn.gpu_pct = 91; sn.gpu_temp = 77; sn.gpu_fan = 45; sn.gpu_mem_used = 5300; sn.gpu_mem_total = 12282;
            sn.ram_pct = 48; sn.ram_used = 15.4; sn.ram_total = 32;
            sn.disk_pct = 71; sn.net_name = "Skynet"; sn.net_down = 2.5e6; sn.net_up = 180e3; sn.hwinfo = true;
            for (int i = 0; i < 60; ++i) {
                sn.down_hist.push_back(1e6 + 1e6 * std::sin(i / 6.0));
                sn.up_hist.push_back(2e5 + 1e5 * std::cos(i / 5.0));
            }
            save_png(out / (pre + "system.png"), sr.render(sn, 1792606500));
            render::HaRenderer hr(w, h, "Home Assistant");
            auto demo = render::demo_ha();
            if (english) {
                demo[0].name = "Living room";
                demo[2].name = "Desk lamp";
                demo[3].name = "Coffee maker";
            }
            save_png(out / (pre + "ha.png"), hr.render(demo, true, "", 1792606500, 1792606500));
            save_png(out / (pre + "ha3.png"), hr.render({demo[0], demo[1], demo[2]}, true, "", 1792606500, 1792606500));
            save_png(out / (pre + "ha2.png"), hr.render({demo[2], demo[0]}, true, "", 1792606500, 1792606500));
            save_png(out / (pre + "ha1.png"), hr.render({demo[0]}, true, "", 1792606500, 1792606500));
            save_png(out / (pre + "ha-fehler.png"), hr.render({}, false, "Home Assistant ist nicht erreichbar – Adresse und Netzwerk prüfen", std::nullopt, 1792606500));
        }
    }
    auto write = [&](const char* name, const std::string& png) {
        std::ofstream f(out / name, std::ios::binary);
        f.write(png.data(), (std::streamsize)png.size());
    };
    write("setup-neu.png", installer::preview_png(false, false, 0, "", 1.0f));
    write("setup-update.png", installer::preview_png(true, true, 0, "", 1.5f));
    write("setup-arbeit.png", installer::preview_png(true, true, 1, tr("Dateien werden kopiert …"), 1.0f));
    write("setup-fehler.png", installer::preview_png(false, false, 3,
        tr("Die laufende App ließ sich nicht beenden. Bitte über das ScreenBuddy-Symbol beenden und erneut versuchen."), 1.0f));
    render::set_theme("eigen", {{"header", "#202020"}, {"bg", "#FFFFFF"}});
    render::Renderer r(480, 320, "Eigen");
    save_png(out / "480x320-eigen-freunde.png", r.render_friends(render::demo_friends(), 0, true, "", 1792606500));
    render::set_theme("hell");
}

static void test_themes() {
    namespace th = theme;
    // Same palette, different structural profiles: strict input, round-trip,
    // geometry and matching row hit targets, independent of color differences.
    for (auto style : {th::Style::FuchsLabs, th::Style::Cupertino, th::Style::Fluent, th::Style::Material}) {
        th::Custom source;
        source.name = "Profile test"; source.base = "hell";
        source.colors = th::builtin(false); source.style = style;
        std::string error;
        auto parsed = th::parse(th::to_json(source), error);
        CHECK(parsed && parsed->style == style);
        CHECK(th::resolve_custom(*parsed).style == style);
        render::apply_theme({{"theme_inline", th::to_json(source)}});
        using Sys = render::SysRenderer;
        const auto areas = Sys::regions(480, 320, style);
        for (size_t i = 0; i < areas.size(); ++i) {
            const auto& a = areas[i];
            CHECK(a.x >= 0 && a.y >= 34 && a.w > 0 && a.h > 0 && a.x + a.w <= 480 && a.y + a.h <= 302);
            for (int scale : {1, 2})
                CHECK_EQ(Sys::zone_at(480 * scale, 320 * scale, int((a.x + a.w / 2) * scale), int((a.y + a.h / 2) * scale)), a.zone);
            for (size_t j = 0; j < i; ++j) {
                const auto& b = areas[j];
                CHECK(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
            }
        }
        render::Renderer renderer(480, 320, "Profile");
        CHECK(renderer.rows_per_page() == (style == th::Style::Cupertino ? 5 : style == th::Style::Material ? 5 : 6));
        const int row = style == th::Style::Cupertino ? 48 : style == th::Style::Material ? 52 : 44;
        CHECK(render::Renderer::row_at(480, 320, 36 + row) == 1);
        CHECK(render::Renderer::row_at(480, 320, 35 + row) == 0);
        auto j = th::to_json(source); j["style"] = "download-and-run";
        CHECK(!th::parse(j, error));
        j["style"] = 9; CHECK(!th::parse(j, error));
    }
    th::Custom legacy; legacy.name = "Cupertino-Stil"; legacy.base = "hell"; legacy.colors = th::builtin(false);
    std::string profile_error;
    auto old_starter = th::to_json(legacy); old_starter.erase("style");
    CHECK(th::parse(old_starter, profile_error)->style == th::Style::Cupertino);
    auto override_style = th::to_json(legacy); override_style["style"] = "fuchslabs";
    CHECK(th::parse(override_style, profile_error)->style == th::Style::FuchsLabs);
    CHECK(th::parse(th::to_json(*th::parse(override_style, profile_error)), profile_error)->style == th::Style::FuchsLabs);
    for (auto style : {th::Style::Cupertino, th::Style::Fluent, th::Style::Material}) {
        for (bool dark : {false, true}) {
            const auto p = th::correct_contrast(th::profile_palette(style, dark));
            CHECK(th::contrast_warnings(p).empty());
            CHECK(th::contrast(p.text, p.bg) >= th::MIN_TEXT);
            CHECK(th::contrast(p.text, p.card) >= th::MIN_TEXT);
            CHECK(dark ? p.bg.r < 60 : p.bg.r > 200);
        }
    }
    render::set_theme("hell");

    // FuchsLabs-CI: Text und Akzentschrift lesbar
    for (bool dark : {false, true}) {
        auto p = th::builtin(dark);
        CHECK(th::contrast(p.text, p.bg) >= th::MIN_TEXT);
        CHECK(th::contrast(p.text, p.card) >= th::MIN_TEXT);
        CHECK(th::contrast(p.accent, p.bg) >= th::MIN_TEXT);
    }
    CHECK(th::contrast_warnings(th::builtin(false)).empty());
    CHECK(th::contrast_warnings(th::builtin(true)).empty());
    // Windows-Farben: Hell/Dunkel, Akzent ersetzt nur accent, Kopfzeile bleibt Fuchs-Orange
    th::WindowsSettings w;
    w.light = true; w.has_accent = true; w.accent = {255, 255, 0};   // Gelb auf Hell: müsste korrigiert werden
    auto pl = th::windows_palette(w);
    CHECK(pl.header == brand::ORANGE);
    CHECK(th::contrast(pl.accent, pl.bg) >= th::MIN_TEXT);
    CHECK(th::contrast(pl.accent, pl.card) >= th::MIN_BAR);
    CHECK(th::contrast_warnings(th::Palette{pl.bg, pl.card, pl.line, pl.header, pl.accent, pl.text, pl.muted, pl.success, pl.danger}).size() <= 1);
    {   // 2.9.1: Korrekturen gegen bg und card dürfen sich nicht gegenseitig aufheben (Hintergrund und Karte beide hell, aber verschieden)
        th::Palette q = th::builtin(false);
        q.bg = {0xE8, 0xE0, 0xD0}; q.card = {0xFF, 0xFF, 0xFF};
        for (Color c : {Color{255, 255, 0}, Color{200, 200, 200}, Color{120, 120, 120}, Color{0, 0, 0}}) {
            q.text = q.muted = q.accent = q.success = q.danger = c;
            auto fixed = th::correct_contrast(q);
            CHECK(th::contrast_warnings(fixed).empty());
            CHECK(fixed.bg == q.bg && fixed.card == q.card);
        }
    }
    w.light = false; w.accent = {0, 0, 128};   // Dunkelblau auf Dunkel: muss aufgehellt werden
    auto pd = th::windows_palette(w);
    CHECK(th::contrast(pd.accent, pd.bg) >= th::MIN_TEXT);
    CHECK(th::contrast(pd.text, pd.bg) >= th::MIN_TEXT);
    CHECK(pd.bg.r < 64 && pl.bg.r > 200);
    w.has_accent = false;   // ohne Windows-Akzent: Markenfarbe
    CHECK(th::windows_palette(w).accent == (w.light ? brand::AKTION : brand::AKTION_D));
    // Kontrastdesign: Systemfarben
    th::WindowsSettings hc;
    hc.high_contrast = true; hc.light = false;
    hc.hc_bg = {0, 0, 0}; hc.hc_text = {255, 255, 255}; hc.hc_accent = {255, 255, 0}; hc.hc_muted = {60, 60, 60};
    auto ph = th::windows_palette(hc);
    CHECK(ph.bg == Color(0, 0, 0));
    CHECK(ph.accent == Color(255, 255, 0));
    CHECK(th::contrast(ph.muted, ph.bg) >= th::MIN_TEXT);   // dunkles GrayText wird angehoben
    // Balken-Farbe ≥ 3:1 gegen Hintergrund und Karte
    for (bool light : {true, false}) {
        th::WindowsSettings x; x.light = light; x.has_accent = true; x.accent = {200, 200, 200};
        auto r = th::resolve("windows", th::Store(fs::temp_directory_path() / "fl-no-such-themes"), &x);
        CHECK(r.windows);
        CHECK(th::contrast(r.bar, r.colors.bg) >= th::MIN_BAR);
        CHECK(th::contrast(r.bar, r.colors.card) >= th::MIN_BAR);
    }
    // Korrektur: zu geringer Kontrast wird behoben, bg bleibt
    th::Palette bad = th::builtin(false);
    bad.text = bad.bg; bad.muted = bad.card;
    std::vector<std::string> changed;
    auto fixed = th::correct_contrast(bad, &changed);
    CHECK(fixed.bg == bad.bg);
    CHECK(th::contrast(fixed.text, fixed.bg) >= th::MIN_TEXT && th::contrast(fixed.text, fixed.card) >= th::MIN_TEXT);
    CHECK(!changed.empty());
    CHECK(!th::contrast_warnings(bad).empty());

    // JSON strikt
    th::Custom c;
    c.name = "Mein Design"; c.base = "dunkel"; c.dark = true; c.colors = th::builtin(true);
    ojson j = th::to_json(c);
    std::string err;
    auto back = th::parse(j, err);
    CHECK(back.has_value());
    CHECK(back && back->colors == c.colors && back->name == c.name && back->dark);
    auto bad_json = [&](auto mutate) { ojson x = th::to_json(c); mutate(x); std::string e; return !th::parse(x, e).has_value() && !e.empty(); };
    CHECK(bad_json([](ojson& x) { x["extra"] = 1; }));
    CHECK(bad_json([](ojson& x) { x.erase("version"); }));
    CHECK(bad_json([](ojson& x) { x["version"] = 2; }));
    CHECK(bad_json([](ojson& x) { x["version"] = "1"; }));
    CHECK(bad_json([](ojson& x) { x["name"] = ""; }));
    CHECK(bad_json([](ojson& x) { x["name"] = "<b>x</b>"; }));
    CHECK(bad_json([](ojson& x) { x["name"] = "a/b"; }));
    CHECK(bad_json([](ojson& x) { x["name"] = std::string(41, 'a'); }));
    CHECK(bad_json([](ojson& x) { x["name"] = " lead"; }));
    CHECK(bad_json([](ojson& x) { x["name"] = "tab\there"; }));
    CHECK(bad_json([](ojson& x) { x["name"] = "rtl\xE2\x80\xAE" "x"; }));
    CHECK(bad_json([](ojson& x) { x["name"] = "\xC3\x28"; }));
    CHECK(bad_json([](ojson& x) { x["base"] = "windows"; }));
    CHECK(bad_json([](ojson& x) { x["dark"] = "yes"; }));
    CHECK(bad_json([](ojson& x) { x["colors"]["bg"] = "#FFF"; }));
    CHECK(bad_json([](ojson& x) { x["colors"]["bg"] = "red"; }));
    CHECK(bad_json([](ojson& x) { x["colors"]["bg"] = "#GG0000"; }));
    CHECK(bad_json([](ojson& x) { x["colors"]["bg"] = "#12345678"; }));
    CHECK(bad_json([](ojson& x) { x["colors"]["bg"] = " #123456"; }));
    CHECK(bad_json([](ojson& x) { x["colors"]["bg"] = 5; }));
    CHECK(bad_json([](ojson& x) { x["colors"].erase("danger"); }));
    CHECK(bad_json([](ojson& x) { x["colors"]["glow"] = "#000000"; }));
    CHECK(bad_json([](ojson& x) { x["colors"] = ojson::array(); }));
    { std::string e; CHECK(!th::parse(ojson::array(), e).has_value()); }
    CHECK_EQ(th::slugify("Mein Design!"), std::string("mein-design"));
    CHECK_EQ(th::slugify("Größe"), std::string("gr-e"));
    CHECK_EQ(th::slugify("!!!"), std::string("theme"));
    CHECK_EQ(th::slugify("Windows"), std::string("windows-theme"));
    CHECK(th::valid_id("abc-1") && !th::valid_id("../x") && !th::valid_id("A") && !th::valid_id("-a") && !th::valid_id("hell") && !th::valid_id(""));
    CHECK(th::valid_theme_key("hell") && th::valid_theme_key("windows") && th::valid_theme_key("custom:abc"));
    CHECK(!th::valid_theme_key("custom:../x") && !th::valid_theme_key("Windows") && !th::valid_theme_key("custom:") && !th::valid_theme_key("eigen"));

    // Statuspunkte der Navigation: reine Einstellungsseiten sind immer grün, abschaltbare folgen ihrem Schalter
    {
        ojson on, off;
        on["ui"]["plugin_store"] = true; on["game_mode"]["enabled"] = true; on["ai"]["enabled"] = true;
        off["ui"]["plugin_store"] = false; off["game_mode"]["enabled"] = false; off["ai"]["enabled"] = false;
        for (auto& page : ui::create_pages()) {
            const std::string id = page->info().id;
            if (id == "overview" || id == "display" || id == "pages" || id == "design") CHECK(page->active(off));
            if (id == "store" || id == "game_mode" || id == "ai") CHECK(page->active(on) && !page->active(off));
        }
    }
    // Mitgelieferte Beispiel-Themes (Stil-Anlehnung): gültig und gut lesbar
    for (const char* f : {"cupertino-stil", "material-stil", "fluent-stil"}) {
        std::ifstream in(fs::path(FL_THEME_EXAMPLE_DIR) / (std::string(f) + ".json"), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto ex = th::parse(ojson::parse(text, nullptr, false), err);
        CHECK(ex.has_value());
        CHECK(ex && th::contrast_warnings(ex->colors).empty());
    }
    // Ablage (eigener Ordner, nie die echte Installation)
    fs::path dir = fs::temp_directory_path() / "fl-test-themes";
    std::error_code ec;
    fs::remove_all(dir, ec);
    th::Store st(dir);
    CHECK(st.list().empty());
    th::Custom a = c;
    CHECK(st.save(a, err) && a.id == "mein-design");
    th::Custom a2 = c;
    CHECK(st.save(a2, err) && a2.id == "mein-design-2");   // gleicher Name: eigene Datei
    CHECK_EQ(st.list().size(), (size_t)2);
    auto ld = st.load("mein-design");
    CHECK(ld && ld->colors == c.colors);
    CHECK(!st.load("../mein-design") && !st.load("nope"));
    auto dup = st.duplicate("mein-design", err);
    CHECK(dup && dup->name == "Mein Design (Kopie)" && dup->id != "mein-design");
    CHECK(st.rename("mein-design", "Neuer Name", err));
    CHECK(st.load("mein-design") && st.load("mein-design")->name == "Neuer Name");
    CHECK(!st.rename("mein-design", "<x>", err));
    fs::path exp = fs::temp_directory_path() / "fl-test-theme-export.json";
    CHECK(st.export_file("mein-design", exp, err));
    auto imp = st.import_file(exp, err);
    CHECK(imp && imp->name == "Neuer Name" && imp->id != "mein-design");
    auto write_file = [&](const fs::path& p, const std::string& s) { std::ofstream f(p, std::ios::binary); f << s; };
    write_file(dir / "kaputt.json", "{ nicht json");
    write_file(dir / "zu-gross.json", std::string(th::MAX_FILE_BYTES + 1, ' '));
    write_file(dir / "Gross.json", th::to_json(c).dump());
    std::vector<std::string> problems;
    auto all = st.list(&problems);
    CHECK_EQ(problems.size(), (size_t)3);
    for (auto& t : all) CHECK(th::valid_id(t.id));
    write_file(exp, std::string(th::MAX_FILE_BYTES + 1, ' '));
    CHECK(!st.import_file(exp, err));
    write_file(exp, "{}");
    CHECK(!st.import_file(exp, err));
    CHECK(!st.import_file(fs::temp_directory_path() / "fl-test-theme-export.txt", err));
    CHECK(st.import_text(std::string("\xEF\xBB\xBF") + th::to_json(c).dump(), err).has_value());   // BOM erlaubt
    CHECK(st.remove("mein-design-2", err) && !st.remove("mein-design-2", err) && !st.remove("../x", err));
    // Resolve
    auto rc = th::resolve("custom:mein-design", st);
    CHECK(rc.found && !rc.windows && rc.dark && rc.colors == c.colors && rc.bar == c.colors.header);
    CHECK(!th::resolve("custom:gibts-nicht", st).found);
    CHECK(th::resolve("dunkel", st).dark && !th::resolve("hell", st).dark);
    // Migration von "Eigene Farben"
    ojson cfg = {{"display", {{"theme", "eigen"}, {"color_base", "dunkel"}, {"color_bg", "#101010"}, {"color_card", ""},
                              {"color_header", "#00AA00"}, {"color_accent", ""}, {"color_text", "#FFFFFF"}, {"color_muted", ""}}}};
    CHECK(th::migrate_config(cfg, st));
    CHECK_EQ(cfg["display"]["theme"].get<std::string>(), std::string("custom:eigene-farben"));
    CHECK_EQ(cfg["display"]["color_bg"].get<std::string>(), std::string(""));
    auto mig = st.load("eigene-farben");
    CHECK(mig && mig->dark && mig->colors.bg == Color(16, 16, 16) && mig->colors.header == Color(0, 170, 0) &&
          mig->colors.card == brand::FLAECHE_D);
    CHECK(!th::migrate_config(cfg, st));
    // Vorhandenes Theme gleicher ID wird nie überschrieben; nicht beschreibbare Ablage lässt die Einstellung unverändert
    ojson cfg2 = {{"display", {{"theme", "eigen"}, {"color_base", "hell"}, {"color_bg", "#222222"}}}};
    CHECK(th::migrate_config(cfg2, st));
    CHECK_EQ(cfg2["display"]["theme"].get<std::string>(), std::string("custom:eigene-farben-2"));
    CHECK(st.load("eigene-farben") && st.load("eigene-farben")->colors.bg == Color(16, 16, 16));
    ojson cfg3 = {{"display", {{"theme", "eigen"}, {"color_bg", "#222222"}}}};
    {   // Ablage ist eine Datei statt eines Ordners
        fs::path blocked = fs::temp_directory_path() / "fl-test-themes-blocked";
        std::ofstream(blocked) << "x";
        CHECK(!th::migrate_config(cfg3, th::Store(blocked)));
        CHECK_EQ(cfg3["display"]["theme"].get<std::string>(), std::string("eigen"));
        CHECK_EQ(cfg3["display"]["color_bg"].get<std::string>(), std::string("#222222"));
        fs::remove(blocked, ec);
    }
    // Einstellungen: nur gültige Themes
    ojson inc = {{"display", {{"theme", "windows"}}}};
    CHECK_EQ(config::merge(config::defaults(), inc)["display"]["theme"].get<std::string>(), std::string("windows"));
    inc["display"]["theme"] = "custom:mein-design";
    CHECK(config::merge(config::defaults(), inc)["display"]["theme"] == "custom:mein-design");
    for (const char* bad : {"custom:../x", "Windows", "custom:", "blau"}) {
        inc["display"]["theme"] = bad;
        bool threw = false;
        try { config::merge(config::defaults(), inc); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }
    // Darstellung: Windows-Thema und Vorschau eines ungespeicherten Themes
    render::apply_theme({{"theme", "windows"}});
    CHECK(render::theme().bar.r + render::theme().bar.g + render::theme().bar.b >= 0);
    ojson inl = th::to_json(c);
    inl["colors"]["bg"] = "#123456";
    render::apply_theme({{"theme", "hell"}, {"theme_inline", inl}});
    CHECK(render::theme().bg == Color(0x12, 0x34, 0x56));
    render::apply_theme({{"theme", "hell"}, {"theme_inline", ojson{{"x", 1}}}});   // ungültige Vorschau → Theme gilt
    CHECK(render::theme().bg == brand::CREME);
    render::set_theme("dunkel");
    CHECK(render::theme().bar == render::theme().orange);
    render::set_theme("hell");
    fs::remove_all(dir, ec);
    fs::remove(exp, ec);
}
#include <dpp/dpp.h>

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>

static void ssl_probe(bool winstore) {
    SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
    int dp = SSL_CTX_set_default_verify_paths(ctx);
    int ws = winstore ? SSL_CTX_load_verify_store(ctx, "org.openssl.winstore://") : -1;
    std::printf("default_paths=%d winstore=%d file=%s dir=%s\n", dp, ws, X509_get_default_cert_file(), X509_get_default_cert_dir());
    BIO* b = BIO_new_ssl_connect(ctx);
    SSL* ssl = nullptr;
    BIO_get_ssl(b, &ssl);
    SSL_set_tlsext_host_name(ssl, "discord.com");
    SSL_set1_host(ssl, "discord.com");
    BIO_set_conn_hostname(b, "discord.com:443");
    int rc = BIO_do_handshake(b);
    std::printf("handshake=%d verify=%ld (%s) err=%lu\n", rc, SSL_get_verify_result(ssl),
                X509_verify_cert_error_string(SSL_get_verify_result(ssl)), ERR_get_error());
    BIO_free_all(b);
    SSL_CTX_free(ctx);
}

static bool argc_probe_winstore = false;
static int dpp_probe() {
    // Diagnose: kann D++ (OpenSSL) eine HTTPS-Verbindung zu Discord aufbauen?
    if (argc_probe_winstore) _putenv_s("SSL_CERT_URI", "org.openssl.winstore://");
    dpp::cluster c("x", 0, 0, 0, 1, true, dpp::cache_policy::cpol_none, 1);
    c.on_log([](const dpp::log_t& e) { std::printf("[%d] %s\n", (int)e.severity, e.message.c_str()); });
    std::atomic<bool> done{false};
    c.start(dpp::st_return);
    Sleep(3000);
    c.request("https://discord.com/api/v10/gateway", dpp::m_get, [&](const dpp::http_request_completion_t& r) {
        std::printf("Status %u, Fehler %d, %zu Bytes: %.200s\n", r.status, (int)r.error, r.body.size(), r.body.c_str());
        done = true;
    });
    for (int i = 0; i < 100 && !done; ++i) Sleep(100);
    return done ? 0 : 1;
}

// Diagnose: fl-tests touch <x0> <y0> <x1> <y1> – eine Berührung (Tippen, wenn Start = Ende) per Windows-Touch-Injektion
static int touch_probe(int x0, int y0, int x1, int y1) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!InitializeTouchInjection(2, TOUCH_FEEDBACK_NONE)) return 2;
    auto contact = [](DWORD flags, int x, int y) {
        POINTER_TOUCH_INFO p{};
        p.pointerInfo.pointerType = PT_TOUCH;
        p.pointerInfo.pointerId = 1;
        p.pointerInfo.pointerFlags = flags;
        p.pointerInfo.ptPixelLocation = {x, y};
        p.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
        p.rcContact = {x - 2, y - 2, x + 2, y + 2};
        p.orientation = 90;
        p.pressure = 32000;
        Sleep(25);
        bool r = InjectTouchInput(1, &p) != FALSE;
        if (!r) std::printf("InjectTouchInput Fehler %lu bei %d/%d\n", GetLastError(), x, y);
        return r;
    };
    bool ok = contact(POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT, x0, y0);
    if (x1 != x0 || y1 != y0) ok &= contact(POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT, x1, y1);
    ok &= contact(POINTER_FLAG_UP, x1, y1);
    std::printf("touch %s\n", ok ? "ok" : "fehlgeschlagen");
    return ok ? 0 : 1;
}

static void test_material_shell() {
    using namespace ui::shell;
    const auto inside = [](const ui::Rect& r, float w, float h) {
        return r.left >= 0 && r.top >= 0 && r.right >= r.left && r.bottom >= r.top && r.right <= w && r.bottom <= h;
    };
    for (float w : {980.f, 1180.f, 1920.f}) for (float h : {680.f, 800.f, 1080.f})
        for (bool inspector : {false, true}) for (bool dirty : {false, true}) {
            const auto m = layout_material(w, h, inspector, dirty, 220, 80);
            CHECK(inside(m.body, w, h) && m.body.right > m.body.left && m.body.bottom > m.body.top);
            CHECK(m.tabs.bottom <= m.body.top && m.header.bottom <= m.tabs.top);
            CHECK(m.appearance.right < m.language.left && m.language.right < m.preview_toggle.left);
            CHECK(m.rail.right < m.body.left && m.inspector_visible == inspector);
            if (inspector) CHECK(m.body.right < m.inspector.left && inside(m.inspector, w, h));
            if (dirty) {
                CHECK(inside(m.save, w, h) && inside(m.discard, w, h));
                CHECK(m.discard.left >= m.body.left && m.discard.right < m.save.left && m.save.top > m.body.bottom);
            } else CHECK(m.save.right == 0 && m.discard.right == 0);
            for (size_t i = 0; i < m.destinations.size(); ++i) {
                CHECK(inside(m.destinations[i], w, h));
                CHECK(m.destinations[i].bottom - m.destinations[i].top >= 48);
                if (i) CHECK(m.destinations[i-1].bottom < m.destinations[i].top);
            }
        }
}

static void test_transfer_simulated() {
    CHECK(std::abs(ewma(ewma(ewma({},100),200),300)-181)<.0001);
    CHECK(!TransferStats{}.bytes_per_second);
    TransferStats simulated;
    // Simulierte Strecke mit 1 MB/s: keine Uhr, kein Port, kein Output::connect().
    record_transfer(simulated,320,480,.3072,false);CHECK(!simulated.bytes_per_second);
    record_transfer(simulated,8,480,.00768,true);CHECK(std::abs(*simulated.bytes_per_second-1000000)<.001);
    record_transfer(simulated,0,480,.00001,true);CHECK(simulated.last_seconds==.00768);
    record_transfer(simulated,3,480,.003,true);CHECK(std::abs(*simulated.bytes_per_second-1000000)<.001);
    std::printf("Simulierte Strecke: %.0f Byte/s, reale Messung durch Basti offen\n",*simulated.bytes_per_second);
    Image a(4,19), b=a;
    CHECK(changed_bands(a,b).empty());
    b.px[4]=1; CHECK((changed_bands(a,b)==std::vector<std::pair<int,int>>{{0,8}}));
    b.px[8*4]=1; CHECK((changed_bands(a,b)==std::vector<std::pair<int,int>>{{0,16}}));
    b=a;b.px[18*4]=1;CHECK((changed_bands(a,b)==std::vector<std::pair<int,int>>{{16,19}}));
}
static void test_plugin_taps() {
    using namespace fl::touch;
    Tile tile;tile.box={40,30,480,320};
    tile.plugin={{{10,20,100,50},"test-plugin","card","zone","open_link","https://news.example.org/old",7,10,false}};
    std::vector<Tile> shown={tile}, computed=shown;
    PluginAccess grant{true,true,7,{"news.example.org"}};
    auto access=[&](const std::string&) {return grant;};
    auto decide=[&](double now,double min=1.) {return plugin_decide(shown,60,60,now,min,access);};
    CHECK(decide(10.99).kind==PluginDecision::swallow);
    CHECK(decide(10.29,.3).kind==PluginDecision::swallow);
    CHECK(decide(10.31,.3).kind==PluginDecision::open_link);
    computed[0].plugin[0].url="https://news.example.org/new";
    CHECK(decide(11).url=="https://news.example.org/old");
    stabilize_plugins(computed,shown,11);CHECK(computed[0].plugin[0].stable_since==11);
    auto unchanged=shown;stabilize_plugins(unchanged,shown,11);CHECK(unchanged[0].plugin[0].stable_since==10);
    computed[0].plugin[0].transitioning=true;
    CHECK(plugin_decide(computed,60,60,20,1,access).kind==PluginDecision::swallow);
    computed[0].plugin[0].transitioning=false;auto previous=computed;previous[0].plugin[0].transitioning=true;
    stabilize_plugins(computed,previous,20);CHECK(computed[0].plugin[0].stable_since==20);
    grant.consent=false;CHECK(decide(12).kind==PluginDecision::swallow);grant.consent=true;
    grant.enabled=false;CHECK(decide(12).kind==PluginDecision::swallow);grant.enabled=true;
    grant.generation=8;CHECK(decide(12).kind==PluginDecision::swallow);grant.generation=7;
    grant.hosts={"other.example.org"};CHECK(decide(12).kind==PluginDecision::swallow);grant.hosts={"news.example.org"};
    auto saved=shown[0].plugin[0].url;
    for(const auto& bad:{"http://news.example.org/a","https://news.example.org/a\n","https://news.example.org/#fragment","https://user@news.example.org/a","https://news.example.org:444/a","https://news.example.org.evil.org/a","https://NEWS.example.org/a","https://news.example.org/a/.","https://news.example.org/a/../b","https://news.example.org/%2e","https://news.example.org/%GG","https://news.example.org/{{settings.x}}","https://news.example.org/a b","https://news.example.org/ä","https://news.example.org/<","https://news.example.org/\""}) {
        shown[0].plugin[0].url=bad;CHECK(decide(12).kind==PluginDecision::swallow);
    }
    shown[0].plugin[0].url=saved;
    std::map<std::string,double> rate;std::vector<std::string> launched;
    auto launch=[&](const std::string& url) {launched.push_back(url);return true;};
    CHECK(plugin_dispatch(decide(12),12,rate,launch));CHECK(!plugin_dispatch(decide(13.9),13.9,rate,launch));
    CHECK(plugin_dispatch(decide(14),14,rate,launch));CHECK(launched==std::vector<std::string>({saved,saved}));
    CHECK(!plugin_dispatch(PluginDecision{},20,rate,launch));
    // Zwei Ansichten, gleiche Koordinaten, getrennte URLs und Ruhezeiten.
    computed[0].plugin[0].stable_since=10;
    CHECK(plugin_decide(computed,60,60,12,1,access).url=="https://news.example.org/new");
    CHECK(decide(12).url==saved);
    shown[0].plugin[0].action="next";grant.consent=false;
    CHECK(decide(12).kind==PluginDecision::next);CHECK(decide(12).zone=="zone");
    CHECK(plugin_decide(shown,0,0,12,1,access).kind==PluginDecision::none);
    shown[0].plugin.clear();CHECK(decide(12).kind==PluginDecision::none);
}
static void test_editor_contrast() {
    auto color=[](ui::Rgba c) { return Color{uint8_t(c.r*255+.5f),uint8_t(c.g*255+.5f),uint8_t(c.b*255+.5f)}; };
    auto check=[&](const ui::Theme& t) {
        for(auto bg:{t.bg,t.card,t.input}) {
            CHECK(theme::contrast(color(t.text),color(bg))>=4.5);
            CHECK(theme::contrast(color(t.muted),color(bg))>=4.5);
            CHECK(theme::contrast(color(ui::focus_color(t)),color(bg))>=3);
            CHECK(theme::contrast(color(t.text),color(bg))>=3); // Rasterrahmen/Auswahl
        }
        CHECK(theme::contrast(color(t.on_accent),color(t.accent))>=4.5);
        CHECK(theme::contrast(color(t.danger),color(t.card))>=4.5);
        auto blend=[](ui::Rgba fg,ui::Rgba bg,float alpha) { return ui::Rgba{fg.r*alpha+bg.r*(1-alpha),fg.g*alpha+bg.g*(1-alpha),fg.b*alpha+bg.b*(1-alpha),1}; };
        // Editor-Liste: Titel und Detail nutzen Textfarbe, die ausgewählte Fläche 20 % davon auf input.
        CHECK(theme::contrast(color(t.text),color(blend(t.text,t.input,.2f)))>=4.5);
        CHECK(theme::contrast(color(t.text),color(blend(t.accent,t.bg,.12f)))>=4.5); // Hilfetext
    };
    check(ui::Theme::get(false));
    ui::Kit kit; kit.dark=false;
    for(auto style:{theme::Style::Cupertino,theme::Style::Fluent,theme::Style::Material}) {
        theme::Custom t; t.name="Editor"; t.base="hell"; t.style=style; t.colors=theme::profile_palette(style,false);
        kit.use_design({{"theme_inline",theme::to_json(t)}}); check(kit.theme());
    }
    kit.use_design({{"theme",theme::DEFAULT_ID}});kit.dark=true;check(kit.theme());
    kit.dark=false;
    kit.use_design({{"theme","hell"}});
    theme::WindowsSettings fixed; fixed.light=true; fixed.has_accent=true;
    kit.use_windows(true,&fixed); check(kit.theme());
}
// P7b-0: frische Installation, Bestandsmigration und gespeicherte Ja/Nein/keine Antwort.
// Vice Sunset: Bangers ist als Resource eingebettet und wird geladen (Breite weicht von Segoe UI ab)
static void test_vice_font() {
    Canvas c(100, 30, 1, Color{0, 0, 0});
    Font b{20, false}; b.family = L"Bangers";
    Font s{20, false};
    CHECK(fl::bangers_collection() != nullptr);
    CHECK(c.textlength("Vice Sunset", b) != c.textlength("Vice Sunset", s));
}
static void test_standard_theme() {
    const auto root=fs::temp_directory_path()/("fl-standard-theme-"+std::to_string(GetCurrentProcessId()));
    fs::create_directories(root);const auto path=root/"config.toml";fs::remove(path);
    auto fresh=config::load(path);
    CHECK(fresh["display"]["theme"]==theme::DEFAULT_ID);CHECK(!config::standard_theme_pending(fresh));
    auto legacy=[&](const std::string& display) {std::ofstream out(path);out<<display<<"\n[ui]\nsettings_theme = \"hell\"\n";out.close();return config::load(path);};
    auto old=legacy("[display]\ntheme = \"custom:previous\"");
    CHECK(config::standard_theme_pending(old));CHECK(old["display"]["theme"]=="custom:previous");
    const auto unchanged=old;
    CHECK(!config::save_standard_theme_answer(path,old,std::nullopt));CHECK(old==unchanged);
    CHECK(config::save_standard_theme_answer(path,old,false));CHECK(old["display"]["theme"]=="custom:previous");
    CHECK(old["ui"]["settings_theme"]=="hell");CHECK(!config::standard_theme_pending(config::load(path)));
    CHECK(!config::save_standard_theme_answer(path,old,true));CHECK(old["display"]["theme"]=="custom:previous");
    old=legacy("[display]");CHECK(old["display"]["theme"]=="hell");
    CHECK(config::save_standard_theme_answer(path,old,true));CHECK(old["display"]["theme"]==theme::DEFAULT_ID);
    CHECK(old["ui"]["settings_theme"]=="dunkel");CHECK(!config::standard_theme_pending(config::load(path)));
    old=legacy("[display]\ntheme = \"dunkel\"");const auto before=old;
    bool failed=false;try {config::save_standard_theme_answer(root/"missing"/"config.toml",old,true);}catch(const std::exception&){failed=true;}
    CHECK(failed);CHECK(old==before);
    for(bool en:{false,true}) {auto prompt=theme::default_prompt(en);CHECK(!prompt.default_yes);CHECK(prompt.no==(en?L"No":L"Nein"));CHECK(prompt.title==(en?L"Set the new default?":L"Neuen Standard setzen?"));}
    const auto resolved=theme::resolve(theme::DEFAULT_ID,theme::Store(root/"themes"));
    CHECK(resolved.found && resolved.dark && resolved.style==theme::Style::Material);
    CHECK(resolved.colors.accent==brand::AKTION_D);CHECK(theme::contrast_warnings(resolved.colors).empty());
    for(auto bg:{resolved.colors.bg,resolved.colors.card}) {
        CHECK(theme::contrast(resolved.colors.text,bg)>=4.5);CHECK(theme::contrast(resolved.colors.muted,bg)>=4.5);
        CHECK(theme::contrast(resolved.colors.accent,bg)>=4.5);CHECK(theme::contrast(resolved.bar,bg)>=3);
    }
    const auto taktik=theme::resolve(theme::TAKTIK_ID,theme::Store(root/"themes"));
    CHECK(theme::valid_theme_key(theme::TAKTIK_ID));CHECK(taktik.found && taktik.dark && taktik.style==theme::Style::Taktik);
    CHECK(std::string(theme::style_name(taktik.style))=="taktik");CHECK(theme::parse_style("taktik")==theme::Style::Taktik);
    CHECK((taktik.colors.bg==Color{16,24,30}));CHECK((taktik.colors.card==Color{25,36,44}));CHECK((taktik.colors.accent==Color{255,145,66}));
    // Der Zeichner muss den Schlüssel selbst annehmen, sonst fällt er still auf Hell zurück.
    render::apply_theme({{"theme",theme::TAKTIK_ID}});CHECK(render::theme().style==theme::Style::Taktik);
    render::apply_theme({{"theme","hell"}});
    CHECK(!res::get(res::TAKTIK_SCENE_JPG).empty());
    CHECK(taktik_scene_background(240,120)->w==240 && taktik_scene_background(240,120)->h==120);
    CHECK(taktik_scene_header(240,17)->w==240 && taktik_scene_intro(240,160)->h==160);
    for(auto key:{"cupertino","fluent","vice-sunset",theme::TAKTIK_ID,"hell","dunkel"}) {CHECK(theme::valid_theme_key(key));CHECK(theme::resolve(key,theme::Store(root/"themes")).found);}
    fs::remove_all(root);
}
int main(int argc, char** argv) {
    wchar_t aiModule[MAX_PATH];GetModuleFileNameW(nullptr,aiModule,MAX_PATH);
    if(std::filesystem::path(aiModule).filename()==L"codex.exe" || std::filesystem::path(aiModule).filename()==L"claude.exe") return ai_cli_fixture(argc,argv);
    if(argc>=2 && std::string(argv[1])=="ai-cli-test") return test_ai_cli(false);
    if(argc>=2 && std::string(argv[1])=="ai-cli-probe") return test_ai_cli(true);

    if (argc == 2 && std::string(argv[1]) == "plugin-touch") {
        gfx_init();
        test_touch_targets(); test_system_touch(); test_plugin_taps();
        std::printf("plugin-touch: %d passed, %d failed\n",g_ok,g_fail); return g_fail ? 1 : 0;
    }
    if (argc == 2 && std::string(argv[1]) == "transfer-sim") {
        test_transfer_simulated();
        std::printf("transfer-sim: %d passed, %d failed\n",g_ok,g_fail); return g_fail ? 1 : 0;
    }
    SetConsoleOutputCP(CP_UTF8);
    if (argc >= 6 && std::string(argv[1]) == "touch")
        return touch_probe(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]));
    gfx_init();
    if (argc >= 2 && std::string(argv[1]) == "ai-status") {
        try {return test_ai_status(argc>=3?fs::path(argv[2]):fs::path{}) ? 1 : 0;}
        catch(const std::exception& e) {std::printf("AI exception: %s\n",e.what());return 1;}
    }
    CHECK(test_ai_status()==0);
    // AI rendering uses Material; legacy geometry probes start in their original light theme.
    render::set_theme("hell");
    test_editor_contrast();
    test_transfer_simulated();
    test_plugin_taps();
    test_material_shell();
    if (argc >= 2 && std::string(argv[1]) == "dpp") {
        argc_probe_winstore = argc >= 3;
        ssl_probe(false);
        ssl_probe(true);
        return dpp_probe();
    }
    if (argc >= 3 && std::string(argv[1]) == "render") {
        i18n::set_lang(argc >= 4 ? argv[3] : "de");
        test_render(argv[2]);
        std::printf("Bilder geschrieben: %s\n", argv[2]);
        return 0;
    }
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::set_terminate([] {
        try {
            if (auto e = std::current_exception()) std::rethrow_exception(e);
        } catch (const std::exception& ex) {
            std::printf("Ausnahme: %s\n", ex.what());
        } catch (...) {
        }
        std::abort();
    });
    for (auto [name, fn] : {std::pair{"config", test_config}, {"secure", test_secure}, {"i18n", test_i18n}, {"rss", test_rss},
                            {"urls", test_urls}, {"netguard", test_netguard}, {"friends", test_friends}, {"homeassistant", test_ha}, {"spotify", test_spotify}, {"bf6-platforms", test_bf6_platforms},{"ui-logic", test_ui_logic}, {"homeassistant-live", test_ha_live}, {"touch-targets", test_touch_targets}, {"system-touch", test_system_touch}, {"update", test_update}, {"themes", test_themes}, {"standard-theme",test_standard_theme}, {"vice-font",test_vice_font}}) {
        std::printf("· %s\n", name);
        fn();
    }
    std::printf("%d Prüfungen bestanden, %d fehlgeschlagen\n", g_ok, g_fail);
    return g_fail ? 1 : 0;
}
