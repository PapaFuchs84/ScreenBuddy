// © 2026 FuchsLabs — responsive, theme-aware football page (modules arranged by the page editor).
#include "render.h"
#include "i18n.h"
#include "util.h"
#include "layout_edit.h"
#include <algorithm>
#include <ctime>

namespace fl::render {
namespace {
std::string when(std::time_t t, const char* fmt) {
    std::tm tm{};
    localtime_s(&tm, &t);
    char b[40]{};
    std::strftime(b, sizeof b, fmt, &tm);
    return b;
}
// Wochentag und Datum in der gewählten Sprache (strftime kennt hier nur Englisch).
std::string kickoff_text(std::time_t t, bool en) {
    std::tm tm{};
    localtime_s(&tm, &t);
    static const char* const de_days[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
    static const char* const en_days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    return std::string((en ? en_days : de_days)[tm.tm_wday]) + " " + when(t, en ? "%d/%m %H:%M" : "%d.%m. %H:%M");
}
// Initialen statt Wappen (Wappen sind nicht lizenziert): zwei Großbuchstaben.
std::string initials(const std::string& n) {
    std::string out;
    for (unsigned char c : n) if (c >= 'A' && c <= 'Z') { out.push_back(static_cast<char>(c)); if (out.size() == 2) break; }
    if (out.empty() && !n.empty() && static_cast<unsigned char>(n[0]) < 0x80) out = n.substr(0, 1);
    return out;
}
const std::string& label(const std::string& short_name, const std::string& name) { return short_name.empty() ? name : short_name; }
}

Image FootballRenderer::render(const football::Snapshot& snap, std::time_t now) {
    return render_arranged(snap, builtin::standard(*builtin::find("football")), now).image;
}

bool FootballRenderer::uses_arrangement(const builtin::Overlay& overlay) const {
    const auto* c = builtin::find("football");
    return c && builtin::validate(*c, overlay).empty();
}

BuiltinDrawOut FootballRenderer::render_arranged(const football::Snapshot& snap, const builtin::Overlay& overlay, std::time_t now) {
    if (!now) now = std::time(nullptr);
    const bool en = i18n::lang() == "en";
    const auto say = [&](const char* de, const char* english) { return std::string(en ? english : de); };
    const auto& th = theme();
    Canvas d(W, H, s, th.bg);
    if (!overlay.single_tile) header(d, now, "");
    const std::string credit = say("Daten: OpenLigaDB (ODbL 1.0)", "Data: OpenLigaDB (ODbL 1.0)");
    const auto* c = builtin::find("football");
    if (!c || !uses_arrangement(overlay)) { footer(d, credit); return {d.finish(), {}}; }
    const auto& model = overlay.portrait && H > W ? *overlay.portrait : overlay.model;
    const auto layout = plugins::edit::geometry(model);
    if (!layout) { footer(d, credit); return {d.finish(), {}}; }
    auto plan = plugins::zones::plan({8, 36, w - 16, h - 54}, *layout, builtin::inputs(*c, model), 6);
    plan = builtin::tile_plan(std::move(plan), overlay);

    const football::Match* next = nullptr;   // laufendes Spiel hat Vorrang, sonst das nächste
    const football::Match* live = nullptr;
    const football::Match* last = nullptr;
    for (const auto& m : snap.matches) {
        if (!live && football::is_live(m, now)) live = &m;
        if (!next && !m.finished && m.kickoff >= now) next = &m;
        if (m.finished && !m.goals.empty() && (!last || m.kickoff > last->kickoff)) last = &m;
    }
    const auto* focus = live ? live : next;
    const std::string empty_hint = snap.favourites.empty()
        ? say("Favoriten in den Einstellungen wählen", "Choose favourites in settings")
        : !snap.updated ? (snap.message.empty() ? say("Lade Spieldaten …", "Loading matches …") : say("OpenLigaDB nicht erreichbar", "OpenLigaDB unavailable"))
        : say("Keine Spiele gefunden", "No matches found");

    const auto small = font(9), small_bold = font(9, true), head = font(10, true), team = font(13, true), score = font(15, true);
    for (const auto& block : plan.blocks) {
        if (!block.visible()) continue;
        const auto& a = block.area;
        d.clip_push(a.x, a.y, a.x + a.width, a.y + a.height);
        d.rounded_rectangle(a.x, a.y, a.x + a.width, a.y + a.height, 5, th.card);
        const float pad = 6, left = a.x + pad, right = a.x + a.width - pad, inner = a.width - 2 * pad, bottom = a.y + a.height - 2;
        float y = a.y + 4;
        const auto text = [&](float x, float ty, const std::string& value, const Font& f, Color color, float width) {
            d.text(x, ty, fit(d, value, f, std::max(0.f, width)), f, color);
        };
        const auto title = [&](const std::string& value, Color color) { text(left, y, value, head, color, inner); y += 15; };

        if (block.id == "football.next") {
            const std::string caption = live ? "LIVE" : say("Nächstes Spiel", "Next match");
            title(caption, live ? th.orange : th.accent);
            if (!focus) { text(left, y + 2, empty_hint, small, th.muted, inner); d.clip_pop(); continue; }
            const std::string competition = focus->competition + (focus->matchday.empty() ? "" : " · " + focus->matchday);
            const float caption_w = d.textlength(caption, head) + 10;
            if (inner - caption_w > 40) {
                const auto shown = fit(d, competition, small, inner - caption_w);
                d.text(right, a.y + 5, shown, small, th.muted, "ra");
            }
            const float row_h = std::clamp((a.height - 34) / 2, 15.f, 24.f);
            const auto side = [&](const std::string& name, const std::string& short_name, const std::optional<int>& goals) {
                d.rounded_rectangle(left, y, left + 20, y + row_h - 2, 3, th.line);
                d.text(left + 10, y + (row_h - 2) / 2, initials(label(short_name, name)), small_bold, th.text, "mm");
                text(left + 26, y + 1, d.textlength(name, team) > inner - 26 - 30 ? label(short_name, name) : name, team, th.text, inner - 26 - 30);
                if (live || goals) d.text(right, y + 1, std::to_string(goals.value_or(0)), score, th.text, "ra");
                y += row_h;
            };
            side(focus->home_name, focus->home_short, focus->home_score);
            side(focus->away_name, focus->away_short, focus->away_score);
            std::string line;
            if (!live) line = kickoff_text(focus->kickoff, en);
            else if (!focus->goals.empty()) {
                const auto& g = focus->goals.back();
                line = say("Letztes Tor: ", "Latest goal: ") + (g.minute ? std::to_string(*g.minute) + "' " : "") + g.scorer;
            } else line = say("Noch kein Tor", "No goal yet");
            if (y + 10 <= bottom) { text(left, y + 1, line, small, th.muted, inner); y += 13; }
            // Sender mit anzeigen, solange das eigene Modul „Läuft auf“ nicht eingeblendet ist.
            const bool own_tv = std::any_of(plan.blocks.begin(), plan.blocks.end(), [](const auto& b) { return b.id == "football.tv" && b.visible(); });
            const auto tv = football::broadcaster(*focus, football::season_for(focus->kickoff));
            if (!own_tv && !overlay.single_tile && tv != "keine Angabe" && y + 10 <= bottom)
                text(left, y + 1, say("Läuft auf: ", "On TV: ") + tv + say(" (voraussichtlich)", " (expected)"), small_bold, th.text, inner);
        } else if (block.id == "football.tv") {
            const auto raw = focus ? football::broadcaster(*focus, football::season_for(focus->kickoff)) : std::string("keine Angabe");
            const bool known = raw != "keine Angabe";
            const std::string value = known ? raw : say("keine Angabe", "not available");
            const std::string caption = say("Läuft auf", "On TV") + (known ? say(" (voraussichtlich)", " (expected)") : "");
            if (a.height >= 38) { title(caption, th.accent); text(left, y, value, font(12, true), th.text, inner); }
            else {
                const std::string compact = say("TV: ", "TV: ") + value + (known ? say(" (vorauss.)", " (expected)") : "");
                text(left, a.y + (a.height - 14) / 2, compact, head, th.text, inner);
            }
        } else if (block.id == "football.upcoming") {
            title(say("Weitere Spiele", "Upcoming"), th.accent);
            int shown = 0;
            for (const auto& m : snap.matches) {
                if (m.finished || m.kickoff < now || &m == focus || y + 11 > bottom) continue;
                const std::string date = when(m.kickoff, en ? "%d/%m %H:%M" : "%d.%m. %H:%M");
                const float date_w = d.textlength("00.00. 00:00", small) + 6;
                d.text(left, y, date, small, th.muted);
                text(left + date_w, y, label(m.home_short, m.home_name) + " – " + label(m.away_short, m.away_name), small, th.text, inner - date_w);
                y += 12; ++shown;
            }
            if (!shown && y + 11 <= bottom) text(left, y, empty_hint, small, th.muted, inner);
        } else if (block.id == "football.table") {
            title(say("Tabelle", "Table"), th.accent);
            if (snap.table.empty()) { text(left, y, say("Keine Daten", "No data"), small, th.muted, inner); d.clip_pop(); continue; }
            const int fav = snap.favourites.empty() ? 0 : snap.favourites.front().team_id;
            size_t center = 0;
            for (size_t i = 0; i < snap.table.size(); ++i) if (snap.table[i].team_id == fav) center = i;
            const size_t rows = std::min(snap.table.size(), static_cast<size_t>(std::max(1.f, (bottom - y) / 12)));
            size_t start = center > rows / 2 ? center - rows / 2 : 0;
            start = std::min(start, snap.table.size() - rows);
            for (size_t i = start; i < start + rows; ++i, y += 12) {
                const auto& r = snap.table[i];
                const bool mine = r.team_id == fav;
                if (mine) d.rounded_rectangle(a.x + 2, y - 1, a.x + a.width - 2, y + 11, 3, th.line);
                const auto color = mine ? th.text : th.muted;
                d.text(left + 14, y, std::to_string(r.rank) + ".", small, color, "ra");
                text(left + 18, y, label(r.short_name, r.name), mine ? small_bold : small, th.text, inner - 18 - 50);
                d.text(right - 24, y, std::to_string(r.matches), small, color, "ra");
                d.text(right, y, std::to_string(r.points), small_bold, th.text, "ra");
            }
        } else if (block.id == "football.ticker") {
            const auto* m = live ? live : last;
            const bool results = m && !live;
            title(results ? say("Letzte Tore", "Latest goals") : say("Ticker", "Ticker"), th.accent);
            if (!m || m->goals.empty()) { text(left, y, say("Keine Tore", "No goals"), small, th.muted, inner); d.clip_pop(); continue; }
            if (results && y + 11 <= bottom) {
                text(left, y, label(m->home_short, m->home_name) + " – " + label(m->away_short, m->away_name), small_bold, th.text, inner);
                y += 12;
            }
            for (auto it = m->goals.rbegin(); it != m->goals.rend() && y + 11 <= bottom; ++it, y += 12) {
                const std::string result = std::to_string(it->home) + ":" + std::to_string(it->away);
                std::string who = (it->minute ? std::to_string(*it->minute) + "'  " : "") + it->scorer;
                if (it->penalty) who += say(" (Elfmeter)", " (pen.)");
                if (it->own_goal) who += say(" (Eigentor)", " (o.g.)");
                text(left, y, who, small, th.text, inner - 28);
                d.text(right, y, result, small_bold, th.text, "ra");
            }
        }
        d.clip_pop();
    }
    if (!overlay.single_tile) footer(d, credit);
    return {d.finish(), {}};
}
}  // namespace fl::render
