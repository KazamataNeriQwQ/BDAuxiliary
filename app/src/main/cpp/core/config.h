// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <atomic>
#include <string>

struct ModConfig {
    // 0 Play Store, 1 ONEstore, 2 R18
    std::atomic<int> art{2};
    // 0 Play Store, 1 R18
    std::atomic<int> voice{0};

    // Derived from the UI:
    // std_bank/key_fallback/force_std_story are on when Voice=R18 and "standard missing" is on.
    std::atomic<bool> std_bank{true};
    std::atomic<bool> key_fallback{true};
    std::atomic<bool> force_std_story{true};
    // Only relevant when Voice=Play Store.
    std::atomic<bool> r18_missing{true};
    // Always on.
    std::atomic<bool> spine_fallback{true};
};

extern ModConfig g_cfg;

void config_set(int art, int voice, bool std_missing, bool r18_missing);
std::string config_to_string();
