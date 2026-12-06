// © 2026 FuchsLabs — bounded, defensive OpenLigaDB parsing and fair-use rules.
#include "football.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <random>
#include <sstream>
#include <windows.h>
#include <nlohmann/json.hpp>
#include "http.h"
#include "netguard.h"
#include "util.h"

namespace fl::football {
namespace {
using Json = nlohmann::json;
bool league_ok(const std::string& s) { return s=="bl1" || s=="bl2" || s=="bl3" || s=="pl"; }
std::string safe_text(const Json& j, size_t cap=MAX_TEXT) {
    if (!j.is_string()) return {};
    auto s=j.get<std::string>();
    s.erase(std::remove_if(s.begin(),s.end(),[](unsigned char c){return c<0x20 && c!='\t';}),s.end());
    if(s.size()>cap) { while(cap>0 && (static_cast<unsigned char>(s[cap])&0xC0)==0x80) --cap; s.resize(cap); }   // nie mitten in einem UTF-8-Zeichen trennen
    return s;
}
int number(const Json& j,const char* key,int fallback=0) {
    if(!j.is_object() || !j.contains(key) || !j[key].is_number_integer()) return fallback;
    const auto v=j[key].get<long long>(); return v<0 || v>2'000'000'000LL?fallback:(int)v;
}
std::optional<int> optional_number(const Json& j,const char* key) {
    if(!j.is_object() || !j.contains(key) || !j[key].is_number_integer()) return {};
    auto v=j[key].get<long long>(); if(v<0 || v>10000) return {}; return (int)v;
}
std::optional<std::tm> date_time(const Json& j) {
    if(!j.is_string()) return {};
    const std::string s=j.get<std::string>(); std::tm tm{}; int y=0,mo=0,d=0,h=0,mi=0,se=0;
    if(std::sscanf(s.c_str(),"%4d-%2d-%2dT%2d:%2d:%2d",&y,&mo,&d,&h,&mi,&se)!=6 || y<2000 || y>2100 || mo<1 || mo>12 || d<1 || d>31 || h>23 || mi>59 || se>60) return {};
    tm.tm_year=y-1900;tm.tm_mon=mo-1;tm.tm_mday=d;tm.tm_hour=h;tm.tm_min=mi;tm.tm_sec=se;tm.tm_isdst=-1;
    return tm;
}
std::optional<Match> match_from(const Json& j) {
    if(!j.is_object()) return {};
    Match m;m.id=number(j,"matchID"); if(!m.id) return {};
    // matchDateTime ist deutsche Ortszeit (Senderregeln), matchDateTimeUTC bestimmt den Anstoß auf diesem PC.
    auto german=date_time(j.value("matchDateTime",Json{})); auto utc=date_time(j.value("matchDateTimeUTC",Json{})); if(!german) return {};
    std::tm day=*german; if(_mkgmtime(&day)<0) return {}; m.german_weekday=day.tm_wday; m.german_hour=german->tm_hour; m.german_minute=german->tm_min;
    std::tm copy=utc?*utc:*german; if(utc) copy.tm_isdst=0; m.kickoff=utc?_mkgmtime(&copy):std::mktime(&copy); if(m.kickoff<0) return {};
    m.league=safe_text(j.value("leagueShortcut",Json{}),16);m.competition=safe_text(j.value("leagueName",Json{}));
    auto group=j.find("group"); if(group!=j.end() && group->is_object()) m.matchday=safe_text(group->value("groupName",Json{}),64);
    auto team=[&](const char* key,int& id,std::string& name,std::string& short_name) {
        auto it=j.find(key); if(it==j.end() || !it->is_object()) return;
        id=number(*it,"teamId");name=safe_text(it->value("teamName",Json{}));short_name=safe_text(it->value("shortName",Json{}),40);
    };
    team("team1",m.home_id,m.home_name,m.home_short); team("team2",m.away_id,m.away_name,m.away_short);
    auto fin=j.find("matchIsFinished");m.finished=fin!=j.end() && fin->is_boolean() && fin->get<bool>();
    auto results=j.find("matchResults"); if(results!=j.end() && results->is_array()) for(const auto& r:*results) {
        if(!r.is_object() || safe_text(r.value("resultTypeKind",Json{}),40)!="After90Minutes") continue;
        auto a=optional_number(r,"pointsTeam1"),b=optional_number(r,"pointsTeam2");if(a&&b){m.home_score=*a;m.away_score=*b;}
    }
    auto goals=j.find("goals"); if(goals!=j.end() && goals->is_array()) for(const auto& g:*goals) {
        if(m.goals.size()>=MAX_GOALS) break; if(!g.is_object()) continue;
        Goal x;x.home=number(g,"scoreTeam1");x.away=number(g,"scoreTeam2");x.minute=optional_number(g,"matchMinute");
        x.scorer=safe_text(g.value("goalGetterName",Json{}),80);
        if(g.contains("isPenalty") && g["isPenalty"].is_boolean())x.penalty=g["isPenalty"].get<bool>();
        if(g.contains("isOwnGoal") && g["isOwnGoal"].is_boolean())x.own_goal=g["isOwnGoal"].get<bool>();
        m.goals.push_back(std::move(x));
    }
    std::stable_sort(m.goals.begin(),m.goals.end(),[](const Goal&a,const Goal&b){return a.home+a.away<b.home+b.away;});
    if(!m.goals.empty()&&(!m.home_score||!m.away_score)){m.home_score=m.goals.back().home;m.away_score=m.goals.back().away;}
    return m;
}
int clamp_num(const Json& j,const char* k) { return std::clamp(number(j,k),0,10000); }
struct ApiResult {int status=0;std::string body;};
ApiResult api_get(const std::string& path) {
    try {
        if(!netguard::public_url("https://api.openligadb.de"))return {};
        http::Request request;request.url="https://api.openligadb.de"+path;request.timeout_ms=8000;request.max_bytes=MAX_RESPONSE;request.follow_redirects=false;
        request.headers={{"User-Agent",std::string("ScreenBuddy/")+VERSION+" (+https://github.com/PapaFuchs84/ScreenBuddy)"},{"Accept","application/json"}};
        auto response=http::fetch(request);return {response.truncated?-1:response.status,std::move(response.body)};
    } catch(...) {return {};}
}
}

FavouriteParse parse_favourites(const ojson& raw) {
    FavouriteParse out; if(!raw.is_array()) return out;out.valid=true;
    for(const auto& v:raw) {
        if(!v.is_string()) {out.valid=false;continue;}
        auto line=v.get<std::string>();if(line.size()>512){out.valid=false;continue;}auto a=line.find('|'),b=a==std::string::npos?a:line.find('|',a+1);
        if(a==std::string::npos || b==std::string::npos) {out.valid=false;continue;}
        auto league=line.substr(0,a),idtext=line.substr(a+1,b-a-1),name=trim(safe_text(Json(line.substr(b+1))));int id=0;
        try { size_t n=0;id=std::stoi(idtext,&n);if(n!=idtext.size())id=0; } catch(...) {id=0;}
        if(!league_ok(league)||id<1||name.empty()) {out.valid=false;continue;}
        if(name.size()>MAX_TEXT)name.resize(MAX_TEXT);
        if(std::none_of(out.values.begin(),out.values.end(),[&](const auto& f){return f.team_id==id;})) out.values.push_back({league,id,std::move(name)});
        if(out.values.size()>=MAX_FAVOURITES) {if(out.values.size()<raw.size())out.valid=false;break;}
    }
    return out;
}
std::vector<std::string> favourite_lines(const std::vector<Favourite>& values) {
    std::vector<std::string> out;for(const auto& f:values)if(out.size()<MAX_FAVOURITES&&league_ok(f.league)&&f.team_id>0&&!f.name.empty())out.push_back(f.league+"|"+std::to_string(f.team_id)+"|"+f.name.substr(0,MAX_TEXT));return out;
}
int season_for(std::tm t) { const int y=t.tm_year>1900?t.tm_year:t.tm_year+1900;return y-(t.tm_mon>=6?0:1); }
int season_for(std::time_t now) { std::tm t{};
#ifdef _WIN32
    localtime_s(&t,&now);
#else
    localtime_r(&now,&t);
#endif
    return season_for(t);
}
std::optional<std::vector<Match>> parse_matches(std::string_view text) {
    if(text.size()>MAX_RESPONSE)return {};try { auto j=Json::parse(text);if(!j.is_array())return {};std::vector<Match> out;
        for(const auto& v:j){if(out.size()>=MAX_MATCHES)break;if(auto m=match_from(v))out.push_back(std::move(*m));}return out;
    }catch(...){return {};}
}
std::optional<Match> parse_match(std::string_view text) {
    if(text.size()>MAX_RESPONSE)return {};try {auto j=Json::parse(text);return match_from(j);}catch(...){return {};}
}
std::optional<std::vector<Team>> parse_teams(std::string_view text) {
    if(text.size()>MAX_RESPONSE)return {};try{auto j=Json::parse(text);if(!j.is_array())return {};std::vector<Team> out;
        for(const auto& v:j){if(out.size()>=MAX_TEAMS)break;if(!v.is_object())continue;Team t;t.id=number(v,"teamId");t.name=safe_text(v.value("teamName",Json{}));t.short_name=safe_text(v.value("shortName",Json{}),40);if(t.id>0&&!t.name.empty())out.push_back(std::move(t));}return out;
    }catch(...){return {};}
}
std::optional<std::vector<TableRow>> parse_table(std::string_view text) {
    if(text.size()>MAX_RESPONSE)return {};try{auto j=Json::parse(text);if(!j.is_array())return {};std::vector<TableRow> out;int rank=0;
        for(const auto& v:j){if(out.size()>=MAX_TABLE_ROWS)break;if(!v.is_object())continue;TableRow r;r.team_id=number(v,"teamInfoId");r.name=safe_text(v.value("teamName",Json{}));r.short_name=safe_text(v.value("shortName",Json{}),40);
            if(!r.team_id||r.name.empty())continue;r.rank=++rank;r.points=clamp_num(v,"points");r.matches=clamp_num(v,"matches");r.won=clamp_num(v,"won");r.draw=clamp_num(v,"draw");r.lost=clamp_num(v,"lost");r.goals=clamp_num(v,"goals");r.opponent_goals=clamp_num(v,"opponentGoals");if(v.contains("goalDiff")&&v["goalDiff"].is_number_integer())r.goal_diff=static_cast<int>(std::clamp<long long>(v["goalDiff"].get<long long>(),-10000,10000));out.push_back(std::move(r));}return out;
    }catch(...){return {};}
}
bool relevant(const Match& m) {
    std::string code=m.league; for(auto& c:code) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    static const char* const allowed[]={"bl1","bl2","bl3","pl","dfb","ucl","uel","uecl","ucol","blsupercup"};
    return m.competition.find("Frauen")==std::string::npos && std::any_of(std::begin(allowed),std::end(allowed),[&](const char* a){return code==a;});
}
bool is_live(const Match& m,std::time_t now) { return !m.finished && now>=m.kickoff && now-m.kickoff<=3*60*60; }
std::string broadcaster(const Match& m,int season) {
    if(season<2025||season>2028)return "keine Angabe";
    if(m.league=="bl1") {
        if(m.german_weekday==5) return "Sky";
        if(m.german_weekday==6) return (m.german_hour==15&&m.german_minute==30)?"Sky · DAZN (Konferenz)":"Sky";
        if(m.german_weekday==0) return "DAZN";
    }
    if(m.league=="bl2") return (m.german_weekday==6&&m.german_hour==20&&m.german_minute==30)?"Sky · RTL":"Sky";
    return "keine Angabe";
}
std::string broadcaster_text(const Match& m,int season,bool en) {auto v=broadcaster(m,season);return en&&v=="keine Angabe"?"not available":v;}
double backoff_seconds(int failures,int status) {const int cap=status==429?3600:1800;if(status!=429&&status!=0&&status<500)return 3600;return std::min<double>(cap,30.0*std::pow(2.0,std::clamp(failures-1,0,10)));}
double next_refresh_seconds(unsigned jitter) {return 3600.0+std::min(jitter,900u);}
PollDecision poll_due(double now,double last_match,double last_table) {return {now-last_match>=60.0,now-last_table>=300.0};}
std::vector<Team> fetch_teams(const std::string& league,int season) {
    if(!league_ok(league)||season<2000||season>2100)return {};
    auto response=api_get("/getavailableteams/"+league+"/"+std::to_string(season));if(response.status!=200)return {};
    auto parsed=parse_teams(response.body);return parsed?std::move(*parsed):std::vector<Team>{};
}

Feed::Feed(std::vector<Favourite> favourites):favourites_(std::move(favourites)){snapshot_.favourites=favourites_;}
Feed::~Feed(){stop();}
void Feed::start(std::function<void()> changed){if(worker_.joinable())return;changed_=std::move(changed);stop_=false;worker_=std::thread([this]{run();});}
void Feed::stop(){stop_=true;if(worker_.joinable())worker_.join();}
Snapshot Feed::snapshot() const {std::lock_guard lock(mutex_);return snapshot_;}
bool Feed::refresh_matches(){
    std::map<int,Match> merged;bool success=true;last_error_status_=0;
    for(const auto& fav:favourites_){if(stop_)return false;auto r=api_get("/getmatchesbyteamid/"+std::to_string(fav.team_id)+"/4/8");if(r.status!=200){success=false;last_error_status_=r.status;break;}auto parsed=parse_matches(r.body);if(!parsed){success=false;last_error_status_=-1;break;}for(auto&m:*parsed)if((m.home_id==fav.team_id||m.away_id==fav.team_id)&&relevant(m)&&merged.size()<MAX_MATCHES)merged[m.id]=std::move(m);Sleep(250);}
    if(success){std::vector<Match> matches;for(auto&[id,m]:merged)matches.push_back(std::move(m));std::sort(matches.begin(),matches.end(),[](const auto&a,const auto&b){return a.kickoff<b.kickoff;});std::lock_guard lock(mutex_);snapshot_.matches=std::move(matches);snapshot_.updated=std::time(nullptr);snapshot_.message.clear();}
    return success;
}
bool Feed::refresh_table(){if(favourites_.empty()||stop_)return false;const auto&f=favourites_.front();
    // Nach Auf-/Abstieg zählt die Liga des letzten Ligaspiels, nicht die beim Anlegen gespeicherte.
    std::string league=f.league;for(const auto&m:snapshot().matches)if((m.home_id==f.team_id||m.away_id==f.team_id)&&(m.league=="bl1"||m.league=="bl2"||m.league=="bl3"||m.league=="pl")){league=m.league;if(m.kickoff>=std::time(nullptr))break;}
    auto r=api_get("/getbltable/"+league+"/"+std::to_string(season_for(std::time(nullptr))));if(r.status!=200){last_error_status_=r.status;return false;}auto parsed=parse_table(r.body);if(!parsed){last_error_status_=-1;return false;}std::lock_guard lock(mutex_);snapshot_.table=std::move(*parsed);return true;}
bool Feed::poll_live(){
    auto snap=snapshot();const auto now=std::time(nullptr);std::vector<Match> live;for(const auto&m:snap.matches)if(is_live(m,now))live.push_back(m);bool success=true;
    last_error_status_=0;for(const auto&m:live){if(stop_)return false;auto r=api_get("/getmatchdata/"+std::to_string(m.id));if(r.status!=200){success=false;last_error_status_=r.status;break;}auto parsed=parse_match(r.body);if(!parsed){success=false;last_error_status_=-1;break;}{std::lock_guard lock(mutex_);auto it=std::find_if(snapshot_.matches.begin(),snapshot_.matches.end(),[&](const auto&x){return x.id==m.id;});if(it!=snapshot_.matches.end())*it=std::move(*parsed);}Sleep(200);}
    return success;
}
void Feed::run(){
    std::mt19937 rng(std::random_device{}());std::uniform_int_distribution<unsigned> jitter(0,900);int failures=0;double next_match=0,next_live=0,next_table=0;
    while(!stop_){const double now=static_cast<double>(std::time(nullptr));bool changed=false;
        if(now>=next_match){if(refresh_matches()){failures=0;next_match=now+next_refresh_seconds(jitter(rng));if(refresh_table())next_table=now+300;else{++failures;next_table=now+backoff_seconds(failures,last_error_status_);}}else{++failures;next_match=now+backoff_seconds(failures,last_error_status_);}changed=true;}
        { std::lock_guard lock(mutex_); if(failures && !snapshot_.updated) snapshot_.message="offline"; }
        if(stop_)break;
        const auto current=snapshot();const bool live=std::any_of(current.matches.begin(),current.matches.end(),[&](const auto&m){return is_live(m,std::time(nullptr));});
        if(live&&now>=next_live){if(poll_live()){next_live=now+60;}else{++failures;next_live=now+backoff_seconds(failures,last_error_status_);}changed=true;}
        if(live&&now>=next_table){if(refresh_table()){next_table=now+300;}else{++failures;next_table=now+backoff_seconds(failures,last_error_status_);}changed=true;}
        if(changed&&changed_)changed_();for(int i=0;i<10&&!stop_;++i)Sleep(100);
    }
}
} // namespace fl::football
