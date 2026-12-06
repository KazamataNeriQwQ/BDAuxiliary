// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "config.h"

#include <cstdio>

#include "log.h"

ModConfig g_cfg;

void config_set(int art, int voice, bool std_missing, bool r18_missing) {
    g_cfg.art.store(art);
    g_cfg.voice.store(voice);
    g_cfg.std_bank.store(std_missing);
    g_cfg.key_fallback.store(std_missing);
    g_cfg.force_std_story.store(std_missing);
    g_cfg.r18_missing.store(r18_missing);
    g_cfg.spine_fallback.store(true);
    bd_log("config: art=%d voice=%d std_missing=%d r18_missing=%d spine=1",
            art, voice, std_missing ? 1 : 0, r18_missing ? 1 : 0);
}

std::string config_to_string() {
    char buf[256];
    snprintf(buf, sizeof(buf), "art=%d voice=%d std=%d r18=%d spine=%d",
             g_cfg.art.load(), g_cfg.voice.load(),
             g_cfg.std_bank.load() ? 1 : 0, g_cfg.r18_missing.load() ? 1 : 0,
             g_cfg.spine_fallback.load() ? 1 : 0);
    return std::string(buf);
}
