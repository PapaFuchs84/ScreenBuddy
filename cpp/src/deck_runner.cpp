// © 2026 FuchsLabs – FuchsDeck: Windows-Aktionen. Protokolle nennen nie Texte, Pfade oder Argumente.
#include "deck_runner.h"
#include "util.h"

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cwctype>
#include <map>

namespace fl::deck {
namespace {

constexpr size_t queue_limit = 4;

bool send_inputs(std::vector<INPUT>& inputs) {
    return !inputs.empty() &&
           SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT)) == inputs.size();
}

INPUT key_input(WORD vk, bool up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    if (up) in.ki.dwFlags |= KEYEVENTF_KEYUP;
    // Navigations-, Medien- und Windows-Tasten sind „erweitert“.
    if ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_LWIN ||
        (vk >= VK_VOLUME_MUTE && vk <= VK_MEDIA_PLAY_PAUSE))
        in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    return in;
}

bool press(const std::vector<uint16_t>& keys) {
    std::vector<INPUT> inputs;
    for (const auto vk : keys) inputs.push_back(key_input(vk, false));
    for (auto it = keys.rbegin(); it != keys.rend(); ++it) inputs.push_back(key_input(*it, true));
    return send_inputs(inputs);
}

bool shell_open(const std::wstring& file, const std::wstring& args, const std::wstring& directory) {
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask = SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"open";
    info.lpFile = file.c_str();
    info.lpParameters = args.empty() ? nullptr : args.c_str();
    info.lpDirectory = directory.empty() ? nullptr : directory.c_str();
    info.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&info) != FALSE;
}

bool desktop_locked() {
    HDESK desktop = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!desktop) return true;
    wchar_t name[64]{};
    DWORD needed = 0;
    const bool ok = GetUserObjectInformationW(desktop, UOI_NAME, name, sizeof(name), &needed) != FALSE;
    CloseDesktop(desktop);
    return !ok || _wcsicmp(name, L"Default") != 0;
}

// Lautstärkeregler des Standardgeräts (Wiedergabe oder Mikrofon); nullptr, wenn keines da ist.
Microsoft::WRL::ComPtr<IAudioEndpointVolume> endpoint(bool microphone) {
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    Microsoft::WRL::ComPtr<IMMDevice> device;
    Microsoft::WRL::ComPtr<IAudioEndpointVolume> volume;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(microphone ? eCapture : eRender, microphone ? eCommunications : eConsole, &device)))
        device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(volume.GetAddressOf()));
    return volume;
}

bool toggle_microphone() {
    const auto volume = endpoint(true);
    BOOL muted = FALSE;
    return volume && SUCCEEDED(volume->GetMute(&muted)) && SUCCEEDED(volume->SetMute(!muted, nullptr));
}

}  // namespace

std::vector<uint16_t> parse_hotkey(std::string_view combo) {
    static const std::map<std::string, uint16_t, std::less<>> named{
        {"ctrl", VK_CONTROL}, {"strg", VK_CONTROL}, {"alt", VK_MENU}, {"shift", VK_SHIFT}, {"win", VK_LWIN},
        {"enter", VK_RETURN}, {"esc", VK_ESCAPE}, {"tab", VK_TAB}, {"space", VK_SPACE}, {"backspace", VK_BACK},
        {"delete", VK_DELETE}, {"insert", VK_INSERT}, {"home", VK_HOME}, {"end", VK_END},
        {"pageup", VK_PRIOR}, {"pagedown", VK_NEXT}, {"up", VK_UP}, {"down", VK_DOWN},
        {"left", VK_LEFT}, {"right", VK_RIGHT}, {"print", VK_SNAPSHOT}, {"pause", VK_PAUSE}};
    std::vector<uint16_t> keys;
    std::string part;
    auto flush = [&] {
        uint16_t vk = 0;
        if (const auto it = named.find(part); it != named.end()) vk = it->second;
        else if (part.size() == 1 && ((part[0] >= 'a' && part[0] <= 'z') || (part[0] >= '0' && part[0] <= '9')))
            vk = static_cast<uint16_t>(part[0] >= 'a' ? part[0] - 'a' + 'A' : part[0]);
        else if (part.size() >= 2 && part.size() <= 3 && part[0] == 'f' &&
                 part.find_first_not_of("0123456789", 1) == std::string::npos) {
            const int n = std::stoi(part.substr(1));
            if (n >= 1 && n <= 24) vk = static_cast<uint16_t>(VK_F1 + n - 1);
        }
        part.clear();
        if (!vk || std::find(keys.begin(), keys.end(), vk) != keys.end()) return false;
        keys.push_back(vk);
        return true;
    };
    for (const char c : combo) {
        if (c == ' ') continue;
        if (c == '+') { if (!flush()) return {}; }
        else part += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    }
    if (!flush() || keys.size() > 5) return {};
    return keys;
}

Platform windows_platform() {
    Platform p;
    p.locked = desktop_locked;
    p.program = [](const std::string& path, const std::string& args) {
        const auto file = widen(path);
        const auto slash = file.find_last_of(L"\\/");
        return shell_open(file, widen(args), slash == std::wstring::npos ? std::wstring() : file.substr(0, slash));
    };
    p.url = [](const std::string& url) { return shell_open(widen(url), {}, {}); };
    p.hotkey = press;
    p.text = [](const std::string& text) {
        std::vector<INPUT> inputs;
        for (const wchar_t unit : widen(text)) {
            if (unit == L'\r') continue;
            if (unit == L'\n') {
                inputs.push_back(key_input(VK_RETURN, false));
                inputs.push_back(key_input(VK_RETURN, true));
                continue;
            }
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wScan = unit;
            in.ki.dwFlags = KEYEVENTF_UNICODE;
            inputs.push_back(in);
            in.ki.dwFlags |= KEYEVENTF_KEYUP;
            inputs.push_back(in);
        }
        return send_inputs(inputs);
    };
    p.media = [](const std::string& name) {
        static const std::map<std::string, uint16_t> keys{
            {"play_pause", VK_MEDIA_PLAY_PAUSE}, {"next", VK_MEDIA_NEXT_TRACK}, {"previous", VK_MEDIA_PREV_TRACK},
            {"volume_up", VK_VOLUME_UP}, {"volume_down", VK_VOLUME_DOWN}, {"mute", VK_VOLUME_MUTE}};
        if (name == "mic_mute") return toggle_microphone();
        const auto it = keys.find(name);
        return it != keys.end() && press({it->second});
    };
    return p;
}

Runner::Runner(Platform platform) : platform_(std::move(platform)),
    thread_([this](std::stop_token stop) { loop(stop); }) {}

Runner::~Runner() = default;

bool Runner::run(const Key& key) {
    if (platform_.locked && platform_.locked()) {
        LOGI("deck", "Taste ignoriert: PC gesperrt");
        return false;
    }
    {
        std::lock_guard lock(mutex_);
        if (queue_.size() >= queue_limit) return false;
        queue_.push_back(key.action.type == Type::macro ? key.steps : std::vector<Step>{key.action});
    }
    wake_.notify_all();
    return true;
}

void Runner::loop(std::stop_token stop) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    while (!stop.stop_requested()) {
        std::vector<Step> steps;
        {
            std::unique_lock lock(mutex_);
            if (!wake_.wait(lock, stop, [this] { return !queue_.empty(); })) break;
            steps = std::move(queue_.front());
            queue_.pop_front();
        }
        for (const auto& step : steps) {
            if (stop.stop_requested() || (platform_.locked && platform_.locked())) break;
            if (!execute(step, stop)) {
                LOGW("deck", "Deck-Aktion fehlgeschlagen");
                break;
            }
        }
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

bool Runner::execute(const Step& step, std::stop_token stop) {
    switch (step.type) {
        case Type::program: return platform_.program && platform_.program(step.target, step.args);
        case Type::url: return platform_.url && platform_.url(step.target);
        case Type::hotkey: {
            const auto keys = parse_hotkey(step.target);
            return !keys.empty() && platform_.hotkey && platform_.hotkey(keys);
        }
        case Type::text: return platform_.text && platform_.text(step.target);
        case Type::media: return platform_.media && platform_.media(step.target);
        case Type::home_assistant:
            if (!platform_.home_assistant) return false;
            platform_.home_assistant(step.target);
            return true;
        case Type::wait: {
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, stop, std::chrono::milliseconds(step.wait_ms), [] { return false; });
            return true;
        }
        default: return false;
    }
}

bool program_running(const std::string& path) {
    // Ein Prozess-Schnappschuss je Sekunde reicht für alle Tasten.
    static std::mutex mutex;
    static std::vector<std::wstring> names;
    static ULONGLONG at = 0;
    auto file = widen(path.substr(path.find_last_of("\\/") + 1));
    std::transform(file.begin(), file.end(), file.begin(), ::towlower);
    std::lock_guard lock(mutex);
    if (!at || GetTickCount64() - at > 1000) {
        at = GetTickCount64();
        names.clear();
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W entry{sizeof(entry)};
            for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
                std::wstring name = entry.szExeFile;
                std::transform(name.begin(), name.end(), name.begin(), ::towlower);
                names.push_back(std::move(name));
            }
            CloseHandle(snapshot);
        }
    }
    return std::find(names.begin(), names.end(), file) != names.end();
}

bool system_muted(bool microphone) {
    // Beim Zeichnen höchstens alle 0,5 s neu fragen.
    static std::mutex mutex;
    static ULONGLONG at[2]{};
    static bool state[2]{};
    std::lock_guard lock(mutex);
    const int i = microphone ? 1 : 0;
    if (!at[i] || GetTickCount64() - at[i] > 500) {
        at[i] = GetTickCount64();
        const auto volume = endpoint(microphone);
        BOOL muted = FALSE;
        state[i] = volume && SUCCEEDED(volume->GetMute(&muted)) && muted;
    }
    return state[i];
}

}  // namespace fl::deck
