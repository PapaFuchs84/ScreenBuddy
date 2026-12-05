// © 2026 FuchsLabs — OpenLigaDB data and scheduling for the built-in football page.
#pragma once

#include <ctime>
#include <cstddef>
#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include "config.h"

namespace fl::football {
inline constexpr size_t MAX_FAVOURITES = 5;
inline constexpr size_t MAX_MATCHES = 100;
inline constexpr size_t MAX_GOALS = 100;
inline constexpr size_t MAX_TEAMS = 100;
inline constexpr size_t MAX_TABLE_ROWS = 100;
inline constexpr size_t MAX_TEXT = 160;
inline constexpr size_t MAX_RESPONSE = 1'000'000;

struct Favourite { std::string league; int team_id = 0; std::string name; };
struct Team { int id = 0; std::string name, short_name; };
struct Goal { int home = 0, away = 0; std::optional<int> minute; std::string scorer; bool penalty = false, own_goal = false; };
struct Match {
    int id = 0; std::time_t kickoff = 0; std::string league, competition, matchday, home_name, away_name;
    std::string home_short, away_short;
    int german_weekday = -1, german_hour = -1, german_minute = -1;   // Anstoß in deutscher Zeit, für die Senderregeln
    int home_id = 0, away_id = 0; bool finished = false; std::optional<int> home_score, away_score;
    std::vector<Goal> goals;
};
struct TableRow { int team_id=0, rank=0, points=0, matches=0, won=0, draw=0, lost=0, goals=0, opponent_goals=0, goal_diff=0; std::string name, short_name; };
struct Snapshot { std::vector<Favourite> favourites; std::vector<Match> matches; std::vector<TableRow> table; std::string message; std::time_t updated=0; };
struct FavouriteParse { std::vector<Favourite> values; bool valid = false; };

FavouriteParse parse_favourites(const ojson& value);
std::vector<std::string> favourite_lines(const std::vector<Favourite>& values);
int season_for(std::tm local);
int season_for(std::time_t now);
std::optional<std::vector<Match>> parse_matches(std::string_view json);
std::optional<Match> parse_match(std::string_view json);
std::optional<std::vector<Team>> parse_teams(std::string_view json);
std::optional<std::vector<TableRow>> parse_table(std::string_view json);
// Nur Männer-Profiwettbewerbe: unter derselben Team-ID liefert OpenLigaDB auch Frauen-, Test- und Spaßligen.
bool relevant(const Match& match);
bool is_live(const Match& match, std::time_t now);
std::string broadcaster(const Match& match, int season);
std::string broadcaster_text(const Match& match, int season, bool english);
double backoff_seconds(int failures, int http_status);
double next_refresh_seconds(unsigned jitter_seconds);
struct PollDecision { bool match = false, table = false; };
PollDecision poll_due(double now, double last_match_poll, double last_table_poll);
std::vector<Team> fetch_teams(const std::string& league, int season);
class Feed {
public:
    explicit Feed(std::vector<Favourite> favourites);
    ~Feed();
    void start(std::function<void()> changed);
    void stop();
    Snapshot snapshot() const;
private:
    std::vector<Favourite> favourites_;
    Snapshot snapshot_;
    mutable std::mutex mutex_;
    std::thread worker_;
    std::atomic<bool> stop_{false};
    std::function<void()> changed_;
    int last_error_status_ = 0;
    void run();
    bool refresh_matches();
    bool refresh_table();
    bool poll_live();
};
} // namespace fl::football
