// © 2026 FuchsLabs – FuchsDeck: Bedienzustand je Anzeige.
#include "deck_view.h"

namespace fl::deck {

namespace { thread_local TapOrigin current_origin; }

const TapOrigin& tap_origin() { return current_origin; }
TapScope::TapScope(TapOrigin origin) : previous_(current_origin) { current_origin = std::move(origin); }
TapScope::~TapScope() { current_origin = std::move(previous_); }
bool may_run(const TapOrigin& origin, const std::set<std::string>& allowed) {
    return origin.local || (!origin.device.empty() && allowed.contains(origin.device));
}

std::string Session::folder(const std::string& view, const std::string& deck) const {
    std::lock_guard lock(mutex_);
    const auto it = states_.find({view, deck});
    return it == states_.end() ? std::string() : it->second.folder;
}

bool Session::armed(const std::string& view, const std::string& deck, int slot, double now) const {
    std::lock_guard lock(mutex_);
    const auto it = states_.find({view, deck});
    return it != states_.end() && it->second.armed == slot && now < it->second.armed_until;
}

bool Session::flashing(const std::string& view, const std::string& deck, int slot, double now) const {
    std::lock_guard lock(mutex_);
    const auto it = states_.find({view, deck});
    return it != states_.end() && it->second.flash == slot && now < it->second.flash_until;
}

Press Session::press(const std::string& view, const std::string& deck, const Key& key, double now) {
    std::lock_guard lock(mutex_);
    auto& state = states_[{view, deck}];
    if (key.action.type == Type::folder || key.action.type == Type::back) {
        state = {};
        if (key.action.type == Type::folder) state.folder = key.action.target;
        return Press::changed;
    }
    // Entprellen: ein Doppelsignal darf eine Aktion nicht zweimal auslösen.
    if (state.flash == key.slot && now < state.flash_until) return Press::ignored;
    if (key.confirm && !(state.armed == key.slot && now < state.armed_until)) {
        state.armed = key.slot;
        state.armed_until = now + confirm_seconds;
        return Press::changed;
    }
    // Die Bestätigung braucht einen zweiten, bewussten Tipp.
    if (key.confirm && now < state.armed_until - confirm_seconds + flash_seconds) return Press::ignored;
    state.armed = -1;
    state.flash = key.slot;
    state.flash_until = now + flash_seconds;
    return Press::run;
}

}  // namespace fl::deck
