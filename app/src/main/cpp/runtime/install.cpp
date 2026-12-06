// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

void install_hooks(const HookContext& ctx) {
    {
        std::lock_guard<std::mutex> lock(g_status_mutex);
        g_ctx = ctx;
    }
    if (!g_ctx.api || !g_ctx.il2cpp || !g_ctx.module || !g_ctx.info) {
        g_hooks_done.store(true);
        bd_log("install_hooks: missing context");
        return;
    }
    bd_log("install_hooks: begin");

    void* voice_postfix = cached_or_resolve_hook(H_VOICE_POSTFIX, "", "CensorshipManager",
                                                 "GetVoiceVersionPostFix", 0);
    if (voice_postfix) {
        hook_addr(H_VOICE_POSTFIX, voice_postfix,
                  reinterpret_cast<void*>(&hook_get_voice_postfix),
                  reinterpret_cast<void**>(&orig_get_voice_postfix));
    } else {
        bd_log("hooks: GetVoiceVersionPostFix not found");
        record_hook(H_VOICE_POSTFIX, nullptr, -1);
    }

    install_spine_fallbacks();

    void* can_play = cached_or_resolve_hook(H_CAN_PLAY_VOICE, "",
                                            "SpineInteractionUI_VoiceSetting",
                                            "IsCanPlayVoiceSound", 0);
    if (can_play) {
        hook_addr(H_CAN_PLAY_VOICE, can_play,
                  reinterpret_cast<void*>(&hook_is_can_play_voice),
                  reinterpret_cast<void**>(&orig_is_can_play_voice));
    } else {
        bd_log("hooks: IsCanPlayVoiceSound not found");
        record_hook(H_CAN_PLAY_VOICE, nullptr, -1);
    }

    void* get_sound_info = cached_or_resolve_hook(H_GET_SOUND_INFO, "FMOD.Studio", "System",
                                                  "getSoundInfo", 2);
    if (get_sound_info) {
        hook_addr(H_GET_SOUND_INFO, get_sound_info,
                  reinterpret_cast<void*>(&hook_get_sound_info),
                  reinterpret_cast<void**>(&orig_get_sound_info));
    } else {
        bd_log("hooks: FMOD.Studio.System.getSoundInfo not found");
        record_hook(H_GET_SOUND_INFO, nullptr, -1);
    }

    void* add_bank = cached_or_resolve_hook(H_ADD_BANK, "", "SoundManager",
                                            "AddBankSeqBatch", 1);
    if (add_bank) {
        hook_addr(H_ADD_BANK, add_bank,
                  reinterpret_cast<void*>(&hook_add_bank_seq_batch),
                  reinterpret_cast<void**>(&orig_add_bank_seq_batch));
    } else {
        bd_log("hooks: SoundManager.AddBankSeqBatch not found");
        record_hook(H_ADD_BANK, nullptr, -1);
    }

    void* unload_bank = cached_or_resolve_hook(H_UNLOAD_BANK, "", "SoundManager",
                                               "UnloadBank", 2);
    if (unload_bank) {
        hook_addr(H_UNLOAD_BANK, unload_bank,
                  reinterpret_cast<void*>(&hook_unload_bank),
                  reinterpret_cast<void**>(&orig_unload_bank));
    } else {
        bd_log("hooks: SoundManager.UnloadBank not found");
        record_hook(H_UNLOAD_BANK, nullptr, -1);
    }

    install_cinema_hook();
    g_hooks_done.store(true);
    bd_log("install_hooks: done");
}

void record_load_version(void* target, int rc) {
    record_hook(H_LOAD_VERSION, target, rc);
}
