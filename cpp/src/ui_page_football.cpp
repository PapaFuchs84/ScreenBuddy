// © 2026 FuchsLabs — OpenLigaDB club favourites, fetched only on explicit request.
#include "ui_pages.h"
#include <algorithm>
#include "app.h"
#include "football.h"
#include "i18n.h"
#include "ui_logic.h"
#include "util.h"

namespace fl::ui { namespace {
class FootballPage final : public Page {
public:
    PageInfo info() const override { return {"football",Group::Sources,T(L"Fußball",L"Football"),T(L"Favoriten und Fußballseite · OpenLigaDB",L"Favourites and football page · OpenLigaDB")}; }
    bool shows_status() const override { return true; }
    bool active(const ojson& cfg) const override { auto p=football::parse_favourites(cfg.value("football",ojson::object()).value("favourites",ojson::array()));return cfg.value("football",ojson::object()).value("enabled",false)&&p.valid&&!p.values.empty(); }
    void build(Host& host,Column& root) override {
        host_=&host;form_=Form(host);
        auto* page=root.add<Card>(T(L"Seite",L"Page"));form_.toggle(*page,"football","enabled",T(L"Seite anzeigen",L"Show page"));form_.text(*page,"football","title",T(L"Titel",L"Title"));
        auto* pick=root.add<Card>(T(L"Favoriten auswählen",L"Choose favourites"),T(L"Bis zu fünf Vereine aus Bundesliga, 2. Bundesliga, 3. Liga oder Premier League. Vereinslisten werden nur auf Knopfdruck geladen.",L"Up to five clubs from Bundesliga, 2. Bundesliga, 3. Liga or Premier League. Club lists load only when requested."));
        league_=pick->add<Combo>(std::vector<Text>{Text(L"Bundesliga"),Text(L"2. Bundesliga"),Text(L"3. Liga"),Text(L"Premier League")},0);
        league_->track_dirty=false;
        league_->on_change=[this]{teams_.clear();status_->text=T(L"Noch nicht geladen.",L"Not loaded yet.");refill();};   // Vereine gehören zur geladenen Liga
        status_=pick->row<Label>(T(L"Vereine",L"Clubs"),Text(),T(L"Noch nicht geladen.",L"Not loaded yet."),Font::Small,Label::Muted);
        load_=pick->add<ButtonRow>()->add(T(L"Vereine laden",L"Load clubs"),Button::Secondary,[this]{load();});
        clubs_=pick->add<ItemList>(std::vector<ItemList::Item>{});clubs_->name=T(L"Vereine",L"Clubs");clubs_->reorder=false;clubs_->track_dirty=false;clubs_->on_change=[this]{sync();};
        auto* chosen=root.add<Card>(T(L"Gewählte Favoriten",L"Selected favourites"));favs_=form_.list(*chosen,"football","favourites",T(L"Liga|Team-ID|Name",L"League|team ID|name"),T(L"Eine Zeile pro Verein; höchstens fünf.",L"One club per line; at most five."),5);
        favs_->on_change=[this]{if(!syncing_)refill();};refill();
    }
    void collect(Host&,ojson& patch) override { form_.collect(patch); }
    void tick(Host&,const Status&) override { if(load_)load_->enabled=!host_->busy(); }
private:
    Form form_;Host* host_=nullptr;Combo* league_=nullptr;Label* status_=nullptr;Button* load_=nullptr;ItemList* clubs_=nullptr;TextField* favs_=nullptr;std::vector<football::Team> teams_;bool syncing_=false;
    std::string selected_league() const { return !league_||league_->index==0?"bl1":league_->index==1?"bl2":league_->index==2?"bl3":"pl"; }
    std::vector<football::Favourite> current() const {auto p=football::parse_favourites(ojson(logic::lines_of(narrow(favs_->text()))));return p.values;}
    void load(){const std::string league=selected_league();const int season=football::season_for(std::time(nullptr));status_->text=T(L"Lade Vereine …",L"Loading clubs …");Host* h=host_;h->run([this,h,league,season]()->std::function<void()>{auto teams=football::fetch_teams(league,season);return [this,teams=std::move(teams),league]() mutable {if(league!=selected_league())return;teams_=std::move(teams);status_->text=teams_.empty()?T(L"OpenLigaDB nicht erreichbar oder keine Vereine gefunden.",L"OpenLigaDB unavailable or no clubs found."):Text(std::to_wstring(teams_.size())+L" Vereine",std::to_wstring(teams_.size())+L" clubs");refill();};});}
    void refill(){if(!clubs_||!favs_)return;auto fav=current();std::vector<ItemList::Item> rows;for(const auto&t:teams_)if(fav.size()<football::MAX_FAVOURITES||std::any_of(fav.begin(),fav.end(),[&](const auto&f){return f.team_id==t.id&&f.league==selected_league();})){bool on=std::any_of(fav.begin(),fav.end(),[&](const auto&f){return f.team_id==t.id&&f.league==selected_league();});rows.push_back({std::to_string(t.id),Text(widen(t.name)),Text(widen(t.short_name)),on});}clubs_->items=rows;clubs_->original=rows;if(clubs_->selected>=int(rows.size()))clubs_->selected=rows.empty()?-1:0;host_->relayout();}
    void sync(){if(syncing_||!favs_)return;auto fav=current();bool full=false;for(auto&item:clubs_->items){int id=std::stoi(item.key);auto it=std::find_if(fav.begin(),fav.end(),[&](const auto&f){return f.team_id==id&&f.league==selected_league();});if(item.enabled&&it==fav.end()){if(fav.size()>=football::MAX_FAVOURITES){item.enabled=false;full=true;continue;}auto team=std::find_if(teams_.begin(),teams_.end(),[&](const auto&t){return t.id==id;});if(team!=teams_.end())fav.push_back({selected_league(),id,team->name});}else if(!item.enabled&&it!=fav.end())fav.erase(it);}if(full)host_->toast(T(L"Höchstens fünf Favoriten möglich.",L"At most five favourites are allowed."),ToastKind::Error);syncing_=true;std::vector<std::string> lines;for(const auto&f:fav)lines.push_back(f.league+"|"+std::to_string(f.team_id)+"|"+f.name);favs_->set_text(widen(logic::lines_join(lines)));syncing_=false;refill();}
};
} std::unique_ptr<Page> make_football_page(){return std::make_unique<FootballPage>();} }
