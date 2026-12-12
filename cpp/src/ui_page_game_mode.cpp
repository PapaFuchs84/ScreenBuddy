// © 2026 FuchsLabs
#include "ui_pages.h"
#include "app.h"
#include "native_settings.h"
#include "output_config.h"
#include "ui_logic.h"
#include <algorithm>
#include "util.h"
#include "perflog.h"
#include "distribution.h"
#include "sysinfo.h"
namespace fl::ui {
namespace {
class GameModePage:public Page {
    Form form_;
    Label* fps_status_=nullptr;Combo* mode_=nullptr;Button* fps_button_=nullptr;ItemList* targets_=nullptr;
    static bool hwinfo_fps(){
        if(perflog::test_override_active() || perflog::access()==perflog::Access::Granted)return false;
        auto readings=sysinfo::hwinfo_readings();return readings && sysinfo::presentmon_values(*readings).fps;
    }
    static Text status_text(){
        if(hwinfo_fps())return T(L"Status: FPS über HWiNFO (PresentMon-Sensoren) – eigene Messung (ETW) nicht verfügbar.",L"Status: FPS via HWiNFO (PresentMon sensors) – own measurement (ETW) not available.");
        switch(perflog::access()){
        case perflog::Access::Granted:return T(L"Status: aktiv – FPS und Frametime werden gemessen.",L"Status: active – FPS and frametime are measured.");
        case perflog::Access::NeedsRelogin:return T(L"Status: Recht ist eingerichtet. Bitte ab- und wieder anmelden, danach ScreenBuddy neu starten.",L"Status: permission is set up. Please sign out and back in, then restart ScreenBuddy.");
        case perflog::Access::Blocked:return T(L"Status: Windows verweigert die Messung (z. B. durch den Anti-Cheat des laufenden Spiels). Läuft HWiNFO, nutzt ScreenBuddy dessen PresentMon-Werte als Ersatz; sonst bleibt n/a. Tipp: ScreenBuddy vor dem Spiel starten.",L"Status: Windows refuses the measurement (e.g. due to the running game's anti-cheat). If HWiNFO runs, ScreenBuddy uses its PresentMon values instead; otherwise n/a. Tip: start ScreenBuddy before the game.");
        default:return T(L"Status: inaktiv – ohne Recht zeigen FPS und Frametime n/a.",L"Status: inactive – without the permission FPS and frametime show n/a.");}
    }
    static Label::Tone status_tone(){if(hwinfo_fps())return Label::Success;return perflog::access()==perflog::Access::Granted?Label::Success:perflog::access()==perflog::Access::NeedsRelogin?Label::Accent:perflog::access()==perflog::Access::Blocked?Label::Danger:Label::Muted;}
    void grant(Host& host){
        if(perflog::access()==perflog::Access::Granted){host.toast(T(L"FPS-Messung ist bereits aktiv.",L"FPS measurement is already active."));return;}
        if(distribution::packaged()){
            if(fps_status_){fps_status_->text=status_text();fps_status_->tone=status_tone();}
            host.toast(status_text());
            host.relayout();return;
        }
        Host* h=&host;
        host.run([this,h]()->std::function<void()>{
            const bool ok=perflog::request_grant();  // one UAC prompt; the helper is this EXE with --grant-perflog
            return [this,h,ok]{
                if(fps_status_){fps_status_->text=status_text();fps_status_->tone=status_tone();}
                h->toast(ok?T(L"Recht eingerichtet. Bitte ab- und wieder anmelden.",L"Permission set up. Please sign out and back in."):T(L"Nicht eingerichtet (Dialog abgebrochen oder fehlgeschlagen).",L"Not set up (prompt cancelled or failed)."),ok?ToastKind::Success:ToastKind::Error);
                h->relayout();
            };
        });
    }
public:
    PageInfo info()const override{return {"game_mode",Group::Sources,Text(L"Game-Mode"),T(L"Spiel erkennen und eigene Ansicht anzeigen",L"Detect a game and show a custom view")};}
    bool active(const ojson& cfg)const override{return flag(cfg,"game_mode","enabled") || flag(cfg,"game_mode","live_page");}
    void build(Host& host,Column& root)override {
        form_=Form(host);auto card=root.add<Card>(Text(L"Game-Mode"));
        const int mode=form_.value("game_mode","enabled")==true?1:form_.value("game_mode","live_page")==true?2:0;
        mode_=card->row<Combo>(T(L"Modus",L"Mode"),
            T(L"Game-Mode: Ansicht nur bei erkanntem Spiel. Dauerhafte Seite: bleibt im Seitenwechsel mit Live-Daten; Ziel-Displays und Intro gelten dort nicht.",
              L"Game-Mode: view only while a game is detected. Permanent page: stays in the page rotation with live data; target displays and intro do not apply."),
            std::vector<Text>{T(L"Aus",L"Off"),T(L"Game-Mode",L"Game-Mode"),T(L"Dauerhafte Seite",L"Permanent page")},mode);
        std::vector<std::string> ids{"primary"};std::vector<Text> labels{T(L"Primäre Ausgabe",L"Primary output")};
        if(host.plugins().layout_displays){
            const auto displays=host.plugins().layout_displays();
            // A re-paired phone gets a new ID but keeps its name: without a hint both entries read
            // "Redmi 8" and the old, never-connecting pairing can stay selected unnoticed.
            for(const auto& d:displays){auto id=d.value("id",std::string());if(id.empty() || std::find(ids.begin(),ids.end(),id)!=ids.end())continue;
                const auto name=d.value("name",id);
                // Shortest ID ending (at least 4 characters) that tells same-named entries apart;
                // endings, because monitor IDs share the "monitor:" prefix.
                std::vector<std::string> twins;for(const auto& o:displays)if(o.value("name",std::string())==name)twins.push_back(o.value("id",std::string()));
                std::wstring label=widen(name);
                if(twins.size()>1){
                    size_t n=std::min<size_t>(4,id.size());
                    const auto tail=[](const std::string& s,size_t k){return s.substr(s.size()-std::min(k,s.size()));};
                    while(n<id.size() && std::count_if(twins.begin(),twins.end(),[&](const auto& o){return tail(o,n)==tail(id,n);})>1)++n;
                    label+=L" (…"+widen(tail(id,n))+L")";
                }
                const bool online=d.value("online",false);
                ids.push_back(id);labels.push_back(online?Text(label+L" · verbunden",label+L" · connected"):Text(label+L" · offline"));}
        }
        // Ziele als Kontrollkästchen: „Alle“ oben und exklusiv, dann Primär, Netzwerk und die einzelnen Geräte
        std::vector<ItemList::Item> targets;
        const auto selected=config::target_displays(host.config());
        const auto on=[&](const std::string& id){return std::find(selected.begin(),selected.end(),id)!=selected.end();};
        targets.push_back({"all",T(L"Alle Displays",L"All displays"),T(L"Jedes angeschlossene Gerät",L"Every connected device"),on("all")});
        targets.push_back({"primary",labels[0],T(L"Erstes Ausgabegerät der Liste unter Anzeige",L"First output device in the list under Display"),on("primary")});
        targets.push_back({"network",T(L"Netzwerk (Companion)",L"Network (Companion)"),T(L"Alle verbundenen Companion-Geräte",L"All connected Companion devices"),on("network")});
        for(size_t i=1;i<ids.size();++i)targets.push_back({ids[i],labels[i],Text(),on(ids[i])});
        for(const auto& id:selected)if(std::none_of(targets.begin(),targets.end(),[&](const auto& t){return t.key==id;}))
            targets.push_back({id,T(L"Unbekanntes Gerät",L"Unknown device"),Text(widen(id)+L" · offline"),true});
        targets_=card->wide_row<ItemList>(T(L"Ziel-Displays",L"Target displays"),
            T(L"Haken = dort erscheint die Game-Mode-Ansicht. „Alle“ gilt für jedes Gerät; jede Einzelwahl hebt „Alle“ auf.",
              L"Checked = the Game-Mode view appears there. “All” covers every device; any single choice clears “All”."),targets);
        targets_->reorder=false;targets_->selected=0;
        targets_->on_change=[this]{
            auto& items=targets_->items;const int i=targets_->selected;if(i<0||i>=int(items.size()))return;
            std::vector<std::string> others;for(int k=0;k<int(items.size());++k)if(k!=i&&items[size_t(k)].enabled)others.push_back(items[size_t(k)].key);
            const auto next=logic::toggle_target(others,items[size_t(i)].key,items[size_t(i)].enabled);
            for(auto& item:items)item.enabled=std::find(next.begin(),next.end(),item.key)!=next.end();
        };
        std::string current;
        ids={""};labels={T(L"Ansicht wählen",L"Choose a view")};for(const auto& view:custom::Store(host.app().cfg_path().parent_path()/L"views").list()){ids.push_back("custom:"+view.id);labels.emplace_back(widen(view.name));}
        current=form_.value("game_mode","view").get<std::string>();if(!current.empty() && std::find(ids.begin(),ids.end(),current)==ids.end()){ids.push_back(current);labels.emplace_back(widen(current)+L" (?)");}
        form_.combo(*card,"game_mode","view",T(L"Eigene Ansicht",L"Custom view"),T(L"Im Editor mit + Game-Mode eine Vorlage anlegen und übernehmen.",L"Create and apply a template using + Game-Mode in the editor."),ids,labels);
        form_.toggle(*card,"game_mode","intro",T(L"Spiellogo-Intro anzeigen",L"Show game logo intro"));
        form_.toggle(*card,"game_mode","reduce_motion",T(L"Animationen reduzieren",L"Reduce animations"));
        form_.text(*card,"game_mode","ping_target",T(L"Ping-Ziel (IPv4)",L"Ping target (IPv4)"));
        auto fps=root.add<Card>(T(L"FPS-Messung",L"FPS measurement"),T(L"Liest Windows-Present-Ereignisse (ETW), ohne Eingriff in Spiele. Braucht einmalig die Gruppe „Leistungsprotokollbenutzer“.",L"Reads Windows present events (ETW) without touching games. Needs membership in the “Performance Log Users” group once."));
        fps_status_=fps->add<Label>(status_text());fps_status_->tone=status_tone();
        fps_button_=fps->add<Button>(distribution::packaged()?T(L"FPS-Berechtigung prüfen",L"Check FPS permission"):T(L"FPS-Messung aktivieren",L"Enable FPS measurement"),Button::Secondary,[this,h=&host]{grant(*h);});
        if(distribution::packaged())fps->add<Note>(T(L"Die Store-Version ändert keine Windows-Gruppen. Fehlt das Recht, bitte einen Administrator um Aufnahme deines Windows-Kontos in „Leistungsprotokollbenutzer“ bitten und danach ab- und wieder anmelden. Bereits vorhandene Rechte und HWiNFO-FPS können weiter genutzt werden.",L"The Store version does not change Windows groups. If permission is missing, ask an administrator to add your Windows account to “Performance Log Users”, then sign out and back in. Existing permissions and HWiNFO FPS remain available."));
        auto paths=root.add<Card>(T(L"Erkennung",L"Detection"));
        auto additional=form_.text(*paths,"game_mode","additional_games",T(L"Zusätzliche Spiele",L"Additional games"),T(L"Absolute EXE-Pfade, ein Pfad pro Zeile.",L"Absolute EXE paths, one path per line."));additional->kind=TextField::Multi;additional->lines=4;additional->limit=32768;
        auto excluded=form_.text(*paths,"game_mode","exclusions",T(L"Ausschlüsse",L"Exclusions"),T(L"EXE-Pfad oder Dateiname, ein Eintrag pro Zeile.",L"EXE path or filename, one entry per line."));excluded->kind=TextField::Multi;excluded->lines=4;excluded->limit=32768;
        root.add<Note>(T(L"Speichern und neu starten. Start nach 3 s, Ende nach 5 s stabiler Erkennung. Fehlende Ansicht: normale Rotation. Ohne FPS-Recht (siehe Karte „FPS-Messung“) oder Quelle n/a. FPS messen DXGI-Aufrufe, keine angezeigten Frames. Keine Spielprozess-Eingriffe.",L"Save and restart. Start after 3 s, end after 5 s stable detection. Missing view: normal rotation. Without the FPS permission (see “FPS measurement” card) or source: n/a. FPS measure DXGI calls, not displayed frames. No game process modification."));
    }
    void collect(Host&,ojson& patch)override{
        form_.collect(patch);
        ojson list=ojson::array();for(const auto& item:targets_->items)if(item.enabled)list.push_back(item.key);
        if(list.empty())list.push_back("primary");
        patch["game_mode"]["target_displays"]=list;
        patch["game_mode"]["enabled"]=mode_->index==1;patch["game_mode"]["live_page"]=mode_->index==2;
    }
};
}
std::unique_ptr<Page> make_game_mode_page(){return std::make_unique<GameModePage>();}
}
