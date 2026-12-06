// © 2026 FuchsLabs — deterministic OpenLigaDB fixtures; never contacts the network.
#include "football.h"
#include "render.h"
#include <cstdio>
#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace fl;
using namespace fl::football;
static int passed=0,failed=0;
#define CHECK(x) do{if(x)++passed;else{++failed;std::printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
static constexpr const char* MATCH=R"({"matchID":17,"matchDateTime":"2026-11-07T15:30:00","matchDateTimeUTC":"2026-11-07T14:30:00Z","leagueShortcut":"bl1","leagueName":"Bundesliga","group":{"groupName":"11. Spieltag"},"team1":{"teamId":1,"teamName":"Beispiel FC","shortName":"BFC","teamIconUrl":"https://invalid/logo.png"},"team2":{"teamId":2,"teamName":"Muster 04","shortName":"M04"},"matchIsFinished":false,"matchResults":[{"resultTypeKind":"HalfTime","pointsTeam1":1,"pointsTeam2":0},{"resultTypeKind":"After90Minutes","pointsTeam1":2,"pointsTeam2":1}],"goals":[{"scoreTeam1":1,"scoreTeam2":0,"matchMinute":null,"goalGetterName":null,"isPenalty":false,"isOwnGoal":false},{"scoreTeam1":2,"scoreTeam2":1,"matchMinute":"garbage","goalGetterName":"Spieler","isPenalty":true,"isOwnGoal":false}],"location":null})";
static std::time_t local(int y,int m,int d,int h,int min){std::tm t{};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=d;t.tm_hour=h;t.tm_min=min;t.tm_isdst=-1;return std::mktime(&t);}
int main(){
    gfx_init();
    auto one=parse_match(MATCH);CHECK(one&&one->id==17&&one->league=="bl1");CHECK(one&&one->home_score==2&&one->away_score==1);CHECK(one&&one->goals.size()==2&&!one->goals[0].minute&&one->goals[1].minute==std::nullopt);CHECK(one&&one->home_name=="Beispiel FC");CHECK(one&&one->home_short=="BFC"&&one->german_weekday==6&&one->german_hour==15&&one->german_minute==30&&one->kickoff==1794061800);
    auto arr=parse_matches(std::string("[")+MATCH+",null,17,{\"bad\":true}]");CHECK(arr&&arr->size()==1);CHECK(!parse_matches("not json"));CHECK(!parse_matches(std::string(MAX_RESPONSE+1,'x')));
    auto teams=parse_teams(R"([null,{"teamId":3,"teamName":"Club","shortName":"C","teamIconUrl":"x"},{"teamId":"4","teamName":"bad"}])");CHECK(teams&&teams->size()==1&&teams->front().id==3);
    auto table=parse_table(R"([null,{"teamInfoId":1,"teamName":"One","shortName":"O","points":9,"matches":4,"won":3,"draw":0,"lost":1,"goals":8,"opponentGoals":2,"goalDiff":6},{"teamInfoId":2,"teamName":"Two","points":"bad"}])");CHECK(table&&table->size()==2&&table->front().rank==1&&table->front().goal_diff==6&&table->back().points==0);
    auto fav=parse_favourites(ojson::array({"bl1|1|One","bl2|2|Two","bl1|1|Duplicate"}));CHECK(fav.valid&&fav.values.size()==2);CHECK(!parse_favourites(ojson::array({"other|1|No"})).valid);CHECK(parse_favourites(ojson::array({"pl|7|Premier Club"})).valid);CHECK(!parse_favourites(ojson::array({"bl1|0|No"})).valid);CHECK(!parse_favourites(ojson::array({"bl1|1|A","bl1|2|B","bl1|3|C","bl1|4|D","bl1|5|E","bl1|6|F"})).valid);
    std::tm t{};t.tm_year=2026-1900;t.tm_mon=0;CHECK(season_for(t)==2025);t.tm_mon=6;CHECK(season_for(t)==2026);CHECK(season_for(local(2026,1,1,12,0))==2025);
    Match m;m.league="bl1";const auto at=[&](int weekday,int hour,int minute){m.german_weekday=weekday;m.german_hour=hour;m.german_minute=minute;};at(5,20,30);CHECK(broadcaster(m,2026)=="Sky");at(6,15,30);CHECK(broadcaster(m,2026)=="Sky · DAZN (Konferenz)");at(6,18,30);CHECK(broadcaster(m,2026)=="Sky");at(0,15,30);CHECK(broadcaster(m,2026)=="DAZN");m.league="bl2";at(6,20,30);CHECK(broadcaster(m,2026)=="Sky · RTL");m.league="bl3";CHECK(broadcaster(m,2026)=="keine Angabe");CHECK(broadcaster(m,2029)=="keine Angabe");
    m.kickoff=local(2026,11,7,15,30);m.finished=false;CHECK(is_live(m,m.kickoff+120));CHECK(is_live(m,m.kickoff+10800));CHECK(!is_live(m,m.kickoff-1));CHECK(!is_live(m,m.kickoff+10801));m.finished=true;CHECK(!is_live(m,m.kickoff+120));
    CHECK(backoff_seconds(1,429)==30&&backoff_seconds(2,429)==60&&backoff_seconds(50,503)==1800&&backoff_seconds(1,0)==30);CHECK(next_refresh_seconds(12)==3612);CHECK(poll_due(299,239,0).match&&!poll_due(299,239,0).table);CHECK(poll_due(300,240,0).match&&poll_due(300,240,0).table);
    auto cfg=config::merge(config::defaults(),{{"football",{{"favourites",{"bl1|1|Club"}}}}});CHECK(cfg["football"]["favourites"].size()==1);bool rejected=false;try{(void)config::merge(config::defaults(),{{"football",{{"favourites",{"bl9|1|Bad"}}}}});}catch(...){rejected=true;}CHECK(rejected);
    CHECK(parse_favourites(ojson::array({"bl1|40|A","bl2|40|A"})).values.size()==1);
    {   const auto file=std::filesystem::temp_directory_path()/"fl-football-migration.toml";
        { std::ofstream out(file,std::ios::binary); out<<"[display]\npages = [\"system\", \"rss\"]\nvisible_pages = [\"system\"]\n[companion]\npages = [\"rss\"]\n"; }
        auto old=config::load(file);
        const auto has=[](const ojson& list){return std::find(list.begin(),list.end(),ojson("football"))!=list.end();};
        CHECK(has(old["display"]["pages"])&&has(old["display"]["visible_pages"])&&has(old["companion"]["pages"]));
        std::filesystem::remove(file); }
    Match league;league.league="bl1";league.competition="1. Fußball-Bundesliga";CHECK(relevant(league));league.league="BLSupercup";CHECK(relevant(league));
    league.league="PL";league.competition="Premier League 2026/2027";CHECK(relevant(league));league.competition="1. Fußball-Bundesliga";league.league="ffb1";CHECK(!relevant(league));league.league="bl1";league.competition="Frauen Bundesliga";CHECK(!relevant(league));league.league="bl1test";league.competition="Bundesliga";CHECK(!relevant(league));
    auto* catalog=builtin::find("football");CHECK(catalog!=nullptr);
    for(auto size:std::vector<std::pair<int,int>>{{480,320},{320,480},{1280,720}}){render::FootballRenderer r(size.first,size.second,"Fußball");auto image=r.render({},local(2026,11,7,12,0));CHECK(image.w==size.first&&image.h==size.second&&!image.px.empty());if(catalog){auto arranged=r.render_arranged({},builtin::standard(*catalog),local(2026,11,7,12,0));CHECK(arranged.image.w==size.first&&arranged.image.h==size.second&&!arranged.image.px.empty());}}
    std::printf("fl-football-tests: %d passed, %d failed\n",passed,failed);return failed?1:0;
}
