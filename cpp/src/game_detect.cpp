// © 2026 FuchsLabs – no process memory access, hooks or injection.
#include "game_detect.h"
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <map>
#include <mutex>
#include <unordered_map>
#include <cmath>
#include "util.h"
namespace fl::game {
namespace {
using Json=nlohmann::json;
// Bounded Valve KeyValues parser: quoted/unquoted strings, comments and nested objects.
class Vdf {
    std::string_view s; size_t p=0, count=0;
    std::optional<std::string> token() {
        for(;;) {
            while(p<s.size() && isspace(static_cast<unsigned char>(s[p]))) ++p;
            if(p+1<s.size() && s.substr(p,2)=="//") {while(p<s.size() && s[p]!='\n')++p;} else break;
        }
        if(p==s.size())return std::nullopt;
        char c=s[p++];if(c=='{' || c=='}')return std::string(1,c);
        std::string out;
        if(c=='"') {
            bool closed=false;
            while(p<s.size()) {c=s[p++];if(c=='"'){closed=true;break;}if(c=='\\' && p<s.size() && (s[p]=='\\' || s[p]=='"')) c=s[p++];out+=c;}
            if(!closed)throw 1;
        } else {out+=c;while(p<s.size() && !isspace(static_cast<unsigned char>(s[p])) && s[p]!='{' && s[p]!='}')out+=s[p++];}
        if(out.size()>32768)throw 1;return out;
    }
    Json object(int depth,bool nested) {
        if(depth>16)throw 1;Json out=Json::object();
        for(;;) {auto k=token();if(!k){if(nested)throw 1;return out;}if(*k=="}"){if(!nested)throw 1;return out;}if(k->empty() || *k=="{" || ++count>20000)throw 1;
            auto v=token();if(!v || *v=="}")throw 1;out[*k]=*v=="{"?object(depth+1,true):Json(*v);}
    }
public:
    explicit Vdf(std::string_view text):s(text) {}
    Json parse(){if(s.size()>2*1024*1024)throw 1;return object(0,false);}
};
std::string read(const std::filesystem::path& p) {
    std::error_code ec;auto n=std::filesystem::file_size(p,ec);if(ec || n>2*1024*1024)return {};
    std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});
}
std::string norm(const std::filesystem::path& p){return casefold(narrow(p.lexically_normal().wstring()));}
bool digits(const std::string& s){return !s.empty() && s.size()<16 && std::all_of(s.begin(),s.end(),[](char c){return c>='0' && c<='9';});}
std::vector<std::string> lines(const std::string& s){std::vector<std::string> out;for(auto& x:split(s,"\n"))if(!trim(x).empty())out.push_back(trim(x));return out;}
std::vector<Process> processes() {
    // Der Pfad je PID wird gemerkt (PID + Programmname müssen gleich bleiben): sonst würde jede Abfrage alle
    // Prozesse erneut öffnen. Prozesse ohne lesbaren Pfad (Systemprozesse, geschützte Spiele) werden nach 10 s erneut versucht.
    struct Known{std::wstring exe;std::filesystem::path path;ULONGLONG at;};
    static std::mutex mutex;static std::unordered_map<DWORD,Known> known;
    std::lock_guard lock(mutex);
    std::vector<Process> out;HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(h==INVALID_HANDLE_VALUE)return out;
    const ULONGLONG now=GetTickCount64();
    std::unordered_map<DWORD,Known> next;next.reserve(known.size()+16);
    PROCESSENTRY32W e{sizeof e};if(Process32FirstW(h,&e))do {
        Process entry{e.th32ProcessID,{},narrow(e.szExeFile)};
        auto it=known.find(e.th32ProcessID);
        if(it!=known.end() && it->second.exe==e.szExeFile && (!it->second.path.empty() || now-it->second.at<10000)) {
            entry.path=it->second.path;next.emplace(e.th32ProcessID,std::move(it->second));
        } else {
            HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID);
            if(p){wchar_t path[32768];DWORD n=32768;if(QueryFullProcessImageNameW(p,0,path,&n))entry.path=std::wstring(path,n);CloseHandle(p);}
            next[e.th32ProcessID]=Known{e.szExeFile,entry.path,now};
        }
        out.push_back(std::move(entry));
    }while(Process32NextW(h,&e));CloseHandle(h);
    known.swap(next);return out;
}
std::filesystem::path steam_root(){wchar_t path[32768]{};DWORD n=sizeof path;return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath",RRF_RT_REG_SZ,nullptr,path,&n)==ERROR_SUCCESS?std::filesystem::path(path):std::filesystem::path();}
DWORD running_app(){DWORD id=0,n=sizeof id;RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"RunningAppID",RRF_RT_REG_DWORD,nullptr,&id,&n);return id;}
class WindowsRegistry final : public Registry {
public:
    std::vector<std::wstring> subkeys(const std::wstring& key) const override {
        std::vector<std::wstring> out;HKEY h=nullptr;
        if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,key.c_str(),0,KEY_ENUMERATE_SUB_KEYS|KEY_WOW64_64KEY,&h)!=ERROR_SUCCESS)return out;
        for(DWORD i=0;i<10000;++i){wchar_t name[256];DWORD n=256;auto rc=RegEnumKeyExW(h,i,name,&n,nullptr,nullptr,nullptr,nullptr);
            if(rc==ERROR_NO_MORE_ITEMS)break;if(rc==ERROR_SUCCESS)out.emplace_back(name,n);}
        RegCloseKey(h);return out;
    }
    std::wstring value(const std::wstring& key,const wchar_t* name) const override {
        wchar_t text[32768]{};DWORD n=sizeof text;
        if(RegGetValueW(HKEY_LOCAL_MACHINE,key.c_str(),name,RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ|RRF_SUBKEY_WOW6464KEY,nullptr,text,&n)!=ERROR_SUCCESS)return {};
        return text;
    }
};
const WindowsRegistry windows_registry;
std::filesystem::path install_path(std::wstring text) {
    text=widen(trim(narrow(text)));
    if(text.size()>1 && text.front()==L'"' && text.back()==L'"')text=text.substr(1,text.size()-2);
    auto p=std::filesystem::path(text).lexically_normal();
    // A drive root must never turn every process on that volume into a game.
    if(!p.is_absolute() || p.relative_path().empty())return {};
    while(p.has_relative_path() && p.filename().empty())p=p.parent_path();
    return p;
}
}
namespace {
// Wie beneath(), aber mit bereits normalisierten Pfaden (norm()): spart bei vielen Prozessen/Spielen die Wiederholung.
bool beneath_norm(const std::string& c,std::string r){while(!r.empty() && (r.back()=='\\' || r.back()=='/'))r.pop_back();return !r.empty() && c.size()>r.size() && c.compare(0,r.size(),r)==0 && (c[r.size()]=='\\' || c[r.size()]=='/');}
}
bool beneath(const std::filesystem::path& child,const std::filesystem::path& root){return beneath_norm(norm(child),norm(root));}
bool default_excluded(const std::filesystem::path& executable) {
    auto name=casefold(narrow(executable.filename().wstring()));
    static const std::vector<std::string> defaults={"explorer.exe","chrome.exe","msedge.exe","firefox.exe","vlc.exe","wmplayer.exe","steam.exe","epicgameslauncher.exe","applicationframehost.exe",
        "battle.net.exe","eadesktop.exe","eabackgroundservice.exe","origin.exe","ubisoftconnect.exe","upc.exe","galaxyclient.exe","galaxyclientservice.exe","rockstargameslauncher.exe","agent.exe","beservice.exe"};
    return std::find(defaults.begin(),defaults.end(),name)!=defaults.end() || name.find("launcher")!=std::string::npos ||
        name.starts_with("easyanticheat") || name.starts_with("eaanticheat.gameservice") ||
        name.find("anticheat")!=std::string::npos || name.starts_with("blizzarderror") ||
        (name.find("crashhandler")!=std::string::npos || name.find("crashreport")!=std::string::npos || name.starts_with("crashpad") || name.starts_with("crashsender")) || name.find("installer")!=std::string::npos ||
        (name.starts_with("unins") || name.find("_uninstall")!=std::string::npos) || name.find("setup")!=std::string::npos ||
        name.find("helper")!=std::string::npos || name=="install.exe" || name=="vc_redist.x64.exe" || name=="vc_redist.x86.exe";
}
bool matches_game(const Game& g,const std::filesystem::path& executable,bool foreground_fullscreen,const std::string& app) {
    if(default_excluded(executable))return false;
    bool exact=!g.executable.empty() && norm(g.executable)==norm(executable);
    bool known=!g.install.empty() && beneath(executable,g.install);
    // Only the user-supplied EXE list bypasses the window gate. Steam keeps its RunningAppID shortcut.
    return (exact && g.id.starts_with("exe:")) || (known && (foreground_fullscreen || (!g.steam_id.empty() && g.steam_id==app && app!="0")));
}
namespace {
// Gleiche Regel wie matches_game mit vorab normalisierten Pfaden (executable_norm, exe_norm, install_norm) und ohne die
// Standard-Ausschlussprüfung, die der Aufrufer für diesen Prozess schon gemacht hat.
bool matches_prepared(const Game& g,const std::string& executable_norm,const std::string& exe_norm,const std::string& install_norm,bool foreground_fullscreen,const std::string& app) {
    bool exact=!g.executable.empty() && exe_norm==executable_norm;
    bool known=!g.install.empty() && beneath_norm(executable_norm,install_norm);
    return (exact && g.id.starts_with("exe:")) || (known && (foreground_fullscreen || (!g.steam_id.empty() && g.steam_id==app && app!="0")));
}
}
void cache_executables(Game& game) {
    game.cached_executables.clear();
    auto add=[&](const std::filesystem::path& path){
        if(casefold(narrow(path.extension().wstring()))==".exe" && !default_excluded(path))game.cached_executables.push_back(path);
    };
    if(game.id.starts_with("exe:")){add(game.executable);return;}
    if(game.install.empty())return;
    // Do not follow directory junctions/symlinks, including a reparse-point install root.
    auto attributes=GetFileAttributesW(game.install.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT))return;
    std::error_code ec;
    size_t visited=0;
    for(std::filesystem::recursive_directory_iterator it(game.install,std::filesystem::directory_options::skip_permission_denied,ec),end;
        !ec && it!=end && visited++<2000;it.increment(ec)) {
        auto attr=GetFileAttributesW(it->path().c_str());
        if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_REPARSE_POINT)){it.disable_recursion_pending();continue;}
        if(it.depth()>=3)it.disable_recursion_pending();
        if(it->is_regular_file(ec))add(it->path());
    }
}
std::optional<Game> select_game(const std::vector<Game>& library,const std::vector<Process>& ps,
    ProcessWindow window,const std::string& app,const std::optional<Game>& active,const std::vector<std::string>& exclusions) {
    auto basename=[](const Process& p){return casefold(p.name.empty()?narrow(p.path.filename().wstring()):p.name);};
    // Ausschlüsse und Bibliothekspfade einmal normalisieren statt für jeden der Hunderte Prozesse erneut.
    std::vector<std::string> exclusion_paths,exclusion_names;
    for(const auto& x:exclusions){exclusion_paths.push_back(norm(widen(x)));exclusion_names.push_back(casefold(x));}
    std::vector<std::string> library_exe(library.size()),library_install(library.size());
    for(size_t i=0;i<library.size();++i){
        if(!library[i].executable.empty())library_exe[i]=norm(library[i].executable);
        if(!library[i].install.empty())library_install[i]=norm(library[i].install);
    }
    auto excluded_path=[&](const std::filesystem::path& path){
        if(exclusion_paths.empty())return false;
        const auto n=norm(path);for(const auto& x:exclusion_paths)if(x==n)return true;return false;
    };
    auto excluded=[&](const Process& p){
        auto name=basename(p);if(default_excluded(widen(name)) || (!p.path.empty() && (default_excluded(p.path) || excluded_path(p.path))))return true;
        for(const auto& x:exclusion_names)if(x==name)return true;
        // A full-path exclusion also applies when that cached path supplies the basename evidence.
        if(p.path.empty())for(const auto& g:library)for(const auto& path:g.cached_executables)
            if(casefold(narrow(path.filename().wstring()))==name && excluded_path(path))return true;
        return false;
    };
    // Retain a confirmed PID + basename through Alt-Tab and changing path availability.
    if(active)for(const auto& p:ps)if(p.pid==active->pid && !excluded(p)) {
        auto name=active->process_name.empty()?casefold(narrow(active->executable.filename().wstring())):casefold(active->process_name);
        bool same_path=p.path.empty() || (!active->executable.empty() && norm(p.path)==norm(active->executable));
        if(!same_path && active->executable.empty())for(const auto& g:library)if(g.id==active->id)
            same_path=matches_game(g,p.path,true,"0");
        if(!name.empty() && name==basename(p) && same_path)return active;
    }
    // Prefer path evidence across all processes before considering basename evidence.
    for(const auto& p:ps)if(!p.path.empty() && !excluded(p)) {
        const auto path_norm=norm(p.path);const bool front=p.pid==window.foreground_pid && window.fullscreen;
        for(size_t i=0;i<library.size();++i)
            if(matches_prepared(library[i],path_norm,library_exe[i],library_install[i],front,app)){
                auto g=library[i];g.pid=p.pid;g.executable=p.path;g.process_name=basename(p);return g;
            }
    }
    for(const auto& p:ps)if(p.path.empty() && p.pid==window.foreground_pid && window.fullscreen && !excluded(p)) {
        std::optional<Game> candidate;bool ambiguous=false;
        for(const auto& g:library)if(std::any_of(g.cached_executables.begin(),g.cached_executables.end(),[&](const auto& path){return casefold(narrow(path.filename().wstring()))==basename(p);})) {
            if(candidate && candidate->id!=g.id) {
                bool same_install=!candidate->install.empty() && !g.install.empty() && norm(candidate->install)==norm(g.install);
                bool same_exe=false;
                for(const auto& a:candidate->cached_executables)if(casefold(narrow(a.filename().wstring()))==basename(p))
                    for(const auto& b:g.cached_executables)if(norm(a)==norm(b))same_exe=true;
                if(!same_install && !same_exe){ambiguous=true;break;}
            }
            if(!candidate || (!g.steam_id.empty() && candidate->steam_id.empty()))candidate=g;
        }
        if(candidate && !ambiguous){candidate->pid=p.pid;candidate->process_name=basename(p);candidate->executable.clear();return candidate;}
    }
    return {};
}
std::vector<Game> registry_games(const Registry& registry,const DirectoryExists& exists) {
    std::vector<Game> out;
    struct Uninstall {std::wstring name,publisher;std::filesystem::path install;};
    std::vector<Uninstall> uninstalls;
    const std::vector<std::wstring> bases={L"SOFTWARE\\WOW6432Node\\",L"SOFTWARE\\"};
    for(const auto& base:bases)for(const auto& id:registry.subkeys(base+L"Microsoft\\Windows\\CurrentVersion\\Uninstall")) {
        auto key=base+L"Microsoft\\Windows\\CurrentVersion\\Uninstall\\"+id;
        auto path=install_path(registry.value(key,L"InstallLocation"));if(path.empty())continue;
        uninstalls.push_back({registry.value(key,L"DisplayName"),registry.value(key,L"Publisher"),path});
    }
    auto add=[&](const std::string& source,std::wstring name,const std::filesystem::path& path,std::wstring exe=L"") {
        if(path.empty())return;
        if(name.empty())name=path.filename().wstring();
        auto label=casefold(trim(narrow(name)));
        if(label=="ea app" || label=="ea desktop" || label=="origin" || label=="gog galaxy" || label=="ubisoft connect" || label=="battle.net")return;
        if(default_excluded(std::filesystem::path(name).filename().wstring()+L".exe"))return;
        if(name.empty())return;
        Game g;g.id=source+":"+norm(path);g.name=narrow(name);g.install=path;
        if(!exe.empty()){g.executable=(path/std::filesystem::path(exe)).lexically_normal();
            if(!beneath(g.executable,path) || casefold(narrow(g.executable.extension().wstring()))!=".exe")g.executable.clear();}
        if(std::none_of(out.begin(),out.end(),[&](const Game& old){return norm(old.install)==norm(path);}))out.push_back(g);
    };
    for(const auto& base:bases) {
        for(const auto& id:registry.subkeys(base+L"GOG.com\\Games")) {
            auto key=base+L"GOG.com\\Games\\"+id;
            add("gog",registry.value(key,L"gameName"),install_path(registry.value(key,L"path")),registry.value(key,L"exe"));
        }
        for(const auto& id:registry.subkeys(base+L"Ubisoft\\Launcher\\Installs")) {
            auto key=base+L"Ubisoft\\Launcher\\Installs\\"+id;auto path=install_path(registry.value(key,L"InstallDir"));std::wstring name;
            for(const auto& u:uninstalls)if(norm(u.install)==norm(path) && !u.name.empty()){name=u.name;break;}
            add("ubisoft",name,path);
        }
        for(const auto& branch:{L"EA Games",L"Electronic Arts",L"Rockstar Games"})for(const auto& id:registry.subkeys(base+branch)) {
            auto key=base+branch+L"\\"+id;bool rockstar=std::wstring_view(branch)==L"Rockstar Games";
            add(rockstar?"rockstar":"ea",id,install_path(registry.value(key,rockstar?L"InstallFolder":L"Install Dir")));
        }
    }
    std::vector<std::filesystem::path> battle_roots;
    for(const auto& u:uninstalls) {
        auto publisher=casefold(trim(narrow(u.publisher)));auto name=casefold(narrow(u.name));
        if(publisher=="electronic arts" || publisher=="electronic arts, inc." || publisher=="electronic arts inc." || publisher=="ea")add("ea",u.name,u.install);
        if(publisher=="blizzard entertainment" || publisher=="blizzard entertainment, inc." || publisher=="blizzard entertainment inc.") {
            if(name.find("battle.net")!=std::string::npos)battle_roots.push_back(u.install);
            else add("blizzard",u.name,u.install);
        }
    }
    for(const auto& base:bases)for(const auto& branch:{L"Blizzard Entertainment\\Battle.net",L"Battle.net"}) {
        auto path=install_path(registry.value(base+branch,L"InstallPath"));if(!path.empty())battle_roots.push_back(path);
    }
    // Bounded, named game directories only; never treat the launcher directory as a game.
    for(const auto& root:battle_roots)for(const auto& name:{L"World of Warcraft",L"Diablo III",L"Diablo IV",L"StarCraft",L"StarCraft II",L"Hearthstone",L"Heroes of the Storm",L"Overwatch",L"Warcraft III",L"Warcraft III Reforged"})
        for(const auto& parent:{root,root.parent_path()}){auto path=parent/name;if(exists(path))add("blizzard",name,path);}
    return out;
}
std::optional<Game> parse_acf(std::string_view text,const std::filesystem::path& steamapps) {
    try {auto j=Vdf(text).parse().at("AppState");Game g;g.steam_id=j.at("appid").get<std::string>();g.name=j.at("name").get<std::string>();auto dir=j.at("installdir").get<std::string>();
        if(!digits(g.steam_id) || g.name.empty() || dir.empty())return {};g.install=(steamapps/L"common"/widen(dir)).lexically_normal();if(!beneath(g.install,steamapps/L"common"))return {};g.id="steam:"+g.steam_id;return g;
    }catch(...){return {};}
}
std::optional<Game> parse_epic(std::string_view text){try {
    if(text.size()>2*1024*1024)return {};auto j=Json::parse(text);Game g;g.id="epic:"+j.at("AppName").get<std::string>();g.name=j.at("DisplayName").get<std::string>();g.install=widen(j.at("InstallLocation").get<std::string>());
    if(g.id=="epic:" || g.name.empty() || !g.install.is_absolute())return {};
    if(j.contains("LaunchExecutable")) {g.executable=(g.install/widen(j.at("LaunchExecutable").get<std::string>())).lexically_normal();if(!beneath(g.executable,g.install))return {};}
    return g;
}catch(...){return {};}}
std::vector<std::filesystem::path> parse_libraries(std::string_view text){std::vector<std::filesystem::path> out;try {auto j=Vdf(text).parse().at("libraryfolders");for(auto& [k,v]:j.items())if(digits(k)) {auto p=std::filesystem::path(widen(v.is_string()?v.get<std::string>():v.at("path").get<std::string>()));if(p.is_absolute())out.push_back(p);}}catch(...){out.clear();}return out;}
bool Detector::update(std::optional<Game> candidate,double now){
    if(!std::isfinite(now) || now<last_)return false;last_=now;auto before=active();
    switch(state_) {
    case State::idle: if(candidate){game_=candidate;since_=now;state_=State::starting;}break;
    case State::starting:
        if(!candidate){game_.reset();state_=State::idle;}
        else if(!game_ || !(*game_==*candidate)){game_=candidate;since_=now;}
        else if(now-since_>=3){state_=State::running;started_=now;}
        break;
    case State::running: if(!candidate || !(*candidate==*game_)){state_=State::ending;since_=now;}break;
    case State::ending:
        if(candidate && *candidate==*game_)state_=State::running;
        else if(now-since_>=5){game_.reset();state_=State::idle;if(candidate){game_=candidate;since_=now;state_=State::starting;}}
        break;
    }
    return before!=active();
}
Discovery::Discovery(std::string additional,std::string exclusions,const Registry* registry):additional_(lines(additional)),excluded_(lines(exclusions)),registry_(registry?registry:&windows_registry){}
void Discovery::refresh(){
    library_.clear();auto root=steam_root();if(!root.empty()) {
        auto libs=parse_libraries(read(root/L"steamapps"/L"libraryfolders.vdf"));libs.push_back(root);
        for(const auto& lib:libs){std::error_code ec;size_t n=0;for(std::filesystem::directory_iterator it(lib/L"steamapps",ec),end;!ec && it!=end && n++<10000;it.increment(ec))if(it->path().extension()==L".acf")if(auto g=parse_acf(read(it->path()),lib/L"steamapps"))library_.push_back(*g);}
    }
    wchar_t data[32768]{};DWORD n=GetEnvironmentVariableW(L"ProgramData",data,32768);if(n && n<32768){std::error_code ec;size_t count=0;for(std::filesystem::directory_iterator it(std::filesystem::path(data)/L"Epic/EpicGamesLauncher/Data/Manifests",ec),end;!ec && it!=end && count++<10000;it.increment(ec))if(it->path().extension()==L".item")if(auto g=parse_epic(read(it->path())))library_.push_back(*g);}
    auto extra=registry_games(*registry_,[](const std::filesystem::path& path){std::error_code ec;return std::filesystem::is_directory(path,ec);});
    library_.insert(library_.end(),extra.begin(),extra.end());
    // Xbox roots are local fixed drives; enumerate game directories once per refresh.
    for(wchar_t drive=L'A';drive<=L'Z';++drive){std::wstring root{drive,L':',L'\\'};
        if(GetDriveTypeW(root.c_str())!=DRIVE_FIXED)continue;
        std::error_code ec;size_t count=0;
        for(std::filesystem::directory_iterator it(std::filesystem::path(root)/L"XboxGames",std::filesystem::directory_options::skip_permission_denied,ec),end;
            !ec && it!=end && count++<2000;it.increment(ec))if(it->is_directory(ec)){
                Game g;g.install=it->path();g.id="xbox:"+norm(g.install);g.name=narrow(g.install.filename().wstring());library_.push_back(g);
            }
    }
    for(const auto& path:additional_){Game g;g.executable=widen(path);if(!g.executable.is_absolute())continue;g.id="exe:"+norm(g.executable);g.name=narrow(g.executable.stem().wstring());library_.push_back(g);}
    cached_count_=0;cached_names_.clear();
    for(auto& g:library_){cache_executables(g);cached_count_+=g.cached_executables.size();
        for(const auto& c:g.cached_executables)cached_names_.insert(casefold(narrow(c.filename().wstring())));}
}
std::optional<Game> Discovery::poll(const std::optional<Game>& active,double now){
    if(now>=refresh_at_){refresh();refresh_at_=now+60;}
    DWORD fg=0;auto hwnd=GetForegroundWindow();GetWindowThreadProcessId(hwnd,&fg);RECT wr{};MONITORINFO mi{sizeof mi};bool full=false;
    if(hwnd && !IsIconic(hwnd) && GetWindowRect(hwnd,&wr) && GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONULL),&mi))full=wr.left<=mi.rcMonitor.left && wr.top<=mi.rcMonitor.top && wr.right>=mi.rcMonitor.right && wr.bottom>=mi.rcMonitor.bottom;
    QUERY_USER_NOTIFICATION_STATE state{};if(SUCCEEDED(SHQueryUserNotificationState(&state)) && state==QUNS_RUNNING_D3D_FULL_SCREEN)full=true;
    auto ps=processes();auto app=std::to_string(running_app());
    auto result=select_game(library_,ps,{fg,full},app,active,excluded_);
    // Rate-limited diagnostics: only when the observable state changes.
    std::string fgname;bool path_ok=false;for(const auto& p:ps)if(p.pid==fg){fgname=p.name;path_ok=!p.path.empty();}
    const size_t cached=cached_count_;const bool lib_hit=cached_names_.count(casefold(fgname))>0;
    char buf[256];snprintf(buf,sizeof buf,"fg=%lu %s path=%d full=%d rect=%ld,%ld,%ld,%ld lib=%zu cache=%zu hit=%d app=%s sel=%s",
        (unsigned long)fg,fgname.c_str(),(int)path_ok,(int)full,wr.left,wr.top,wr.right,wr.bottom,library_.size(),cached,(int)lib_hit,app.c_str(),result?result->name.c_str():"-");
    if(diag_!=buf){diag_=buf;LOGI("game","Erkennung: %s",buf);}
    return result;
}
}
