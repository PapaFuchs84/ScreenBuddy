// © 2026 FuchsLabs
#include "ui_pages.h"

#include <algorithm>

#include <windows.h>
#include <shellapi.h>

#include "key_help.h"
#include "util.h"

namespace fl::ui {

std::vector<std::unique_ptr<Page>> create_pages() {
    std::vector<std::unique_ptr<Page>> pages;
    // Ansicht
    pages.push_back(make_overview_page());
    pages.push_back(make_display_page());
    pages.push_back(make_pages_page());
    pages.push_back(make_design_page());
    // Seiten
    pages.push_back(make_system_page());
    pages.push_back(make_ai_page());
    pages.push_back(make_game_mode_page());
    pages.push_back(make_friends_page());
    pages.push_back(make_discord_page());
    pages.push_back(make_bf6_page());
    pages.push_back(make_rss_page());
    pages.push_back(make_streaming_page());
    pages.push_back(make_football_page());
    pages.push_back(make_homeassistant_page());
    pages.push_back(make_spotify_page());
    // App
    pages.push_back(make_companion_page());
    pages.push_back(make_plugins_page());
    pages.push_back(make_custom_views_page());
    pages.push_back(make_deck_page());
    pages.push_back(make_store_page());
    pages.push_back(make_app_page());
    return pages;
}

Text source_text(const std::string& key) { return Text(source_title(key, false), source_title(key, true)); }

std::vector<ItemList::Item> page_items(const ojson& order, const ojson& selected, const std::vector<PluginPageInfo>& plugins) {
    std::vector<ItemList::Item> items;
    auto has = [&](const std::string& k) { return std::any_of(items.begin(), items.end(), [&](auto& i) { return i.key == k; }); };
    auto chosen = [&](const std::string& k) {
        return selected.is_array() && std::any_of(selected.begin(), selected.end(), [&](const ojson& s) { return s.is_string() && s.get<std::string>() == k; });
    };
    if (order.is_array())
        for (const auto& key : order) {
            if (!key.is_string()) continue;
            std::string k = key.get<std::string>();
            if (has(k)) continue;
            if (std::find(config::PAGES.begin(), config::PAGES.end(), k) != config::PAGES.end()) {
                items.push_back({k, source_text(k), {}, chosen(k)});
                continue;
            }
            auto plugin = std::find_if(plugins.begin(), plugins.end(), [&](auto& p) { return p.first == k; });
            if (plugin != plugins.end()) items.push_back({k, plugin->second, k.starts_with("deck:")?T(L"Deck",L"Deck"):k.starts_with("custom:")?T(L"Eigene Ansicht",L"Custom view"):T(L"Plugin", L"Plugin"), chosen(k)});
        }
    for (const auto& k : config::PAGES)
        if (!has(k)) items.push_back({k, source_text(k), {}, false});
    // Plugins, die noch nicht in der Reihenfolge stehen, sind wie zur Laufzeit zunächst sichtbar (hinten).
    for (const auto& p : plugins)
        if (!has(p.first)) items.push_back({p.first, p.second, p.first.starts_with("deck:")?T(L"Deck",L"Deck"):p.first.starts_with("custom:")?T(L"Eigene Ansicht",L"Custom view"):T(L"Plugin", L"Plugin"), true});
    return items;
}

Text connection_text(const ojson& c, Label::Tone& tone) {
    const std::string state = c.is_object() ? c.value("state", "off") : "off";
    std::wstring detail = c.is_object() ? widen(c.value("detail", c.value("error", std::string()))) : L"";
    std::wstring name = c.is_object() ? widen(c.value("name", std::string())) : L"";
    std::wstring extra = name.empty() ? detail : (detail.empty() ? name : name + L" · " + detail);
    auto with = [&](const wchar_t* de, const wchar_t* en) {
        return extra.empty() ? T(de, en) : Text(std::wstring(de) + L" – " + extra, std::wstring(en) + L" – " + extra);
    };
    if (state == "ok") { tone = Label::Success; return with(L"Verbunden", L"Connected"); }
    if (state == "bad") { tone = Label::Danger; return with(L"Fehler", L"Error"); }
    if (state == "idle") { tone = Label::Muted; return with(L"Eingerichtet, gerade nicht aktiv", L"Configured, currently idle"); }
    tone = Label::Muted;
    return T(L"Nicht eingerichtet", L"Not configured");
}

bool flag(const ojson& cfg, const char* sec, const char* key) {
    return cfg.contains(sec) && cfg.at(sec).is_object() && cfg.at(sec).value(key, false);
}

Text join(const Text& a, const std::wstring& b) { return Text(a.de + b, a.en + b); }

Card* add_key_help(Column& root, Host& host, const std::string& id) {
    const keyhelp::Help* h = keyhelp::find(id);
    if (!h) return nullptr;
    Card* card = root.add<Card>(Text(h->title_de, h->title_en));
    for (size_t i = 0; i < h->steps_de.size(); ++i) {
        const std::wstring n = std::to_wstring(i + 1) + L". ";
        const std::wstring& en = i < h->steps_en.size() ? h->steps_en[i] : h->steps_de[i];
        card->add<Note>(Text(n + h->steps_de[i], n + en));
    }
    auto buttons = card->add<ButtonRow>();
    bool first = true;
    for (const auto& link : h->links) {
        const std::string url = link.url;
        Host* hp = &host;
        buttons->add(Text(link.de, link.en), first ? Button::Primary : Button::Secondary, [hp, url] {
            // Nur Adressen aus der Tabelle in key_help.cpp werden geöffnet.
            if (!keyhelp::is_official_url(url)) return;
            const HINSTANCE r = ShellExecuteW(hp->window(), L"open", widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(r) <= 32)
                hp->toast(T(L"Der Browser konnte nicht geöffnet werden.", L"Could not open the browser."), ToastKind::Error);
        });
        first = false;
    }
    return card;
}

}  // namespace fl::ui
