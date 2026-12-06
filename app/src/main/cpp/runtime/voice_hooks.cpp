// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

// ---------------------------------------------------------------- voice suffix learning
void* (*orig_get_voice_postfix)(void*) = nullptr;

void* hook_get_voice_postfix(void* self) {
    void* r = orig_get_voice_postfix ? orig_get_voice_postfix(self) : nullptr;
    if (r) {
        std::string s = il2cpp::to_utf8(il2cpp::string_view(r));
        if (!s.empty() && s != get_suffix()) {
            set_suffix(s);
            bd_log("voice suffix learned: '%s'", s.c_str());
        }
    }
    return r;
}

// ---------------------------------------------------------------- Fated Guest JP gate
bool (*orig_is_can_play_voice)(void*) = nullptr;

bool hook_is_can_play_voice(void* self) {
    if (!orig_is_can_play_voice) return false;
    if (!g_cfg.r18_missing.load() || !g_censorship_instance.load()) {
        return orig_is_can_play_voice(self);
    }
    return with_voice_field(1, [&]() { return orig_is_can_play_voice(self); });
}
