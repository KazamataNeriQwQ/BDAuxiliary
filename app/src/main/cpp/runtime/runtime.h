// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <string>

#include "il2cpp_resolver.h"
#include "lsposed.h"

struct HookContext {
    const NativeAPIEntries* api = nullptr;
    Il2CppApi* il2cpp = nullptr;
    Il2CppModule* module = nullptr;
    CensorshipInfo* info = nullptr;
};

// Install managed feature hooks (voice suffix learning, Spine fallback, voice gates).
void install_hooks(const HookContext& ctx);

// Hook FMOD Studio C API once libfmodstudio.so is loaded.
void on_fmod_loaded(void* handle, const NativeAPIEntries* api);

// Runtime metadata snapshot and hook status, generated inside the game process.
void dump_metadata(const Il2CppApi& api, const Il2CppModule& module,
                   const CensorshipInfo& info, const std::string& files_dir,
                   const std::string& external_dir, const std::string& version);
std::string runtime_status_json();
void write_runtime_status(const std::string& dir);
void record_load_version(void* target, int rc);

// Version-keyed RVA cache. Resolution runs once per game version; later launches
// reuse the saved RVAs instead of searching the metadata again.
void configure_rva_cache(const std::string& path, int version_code);
bool rva_cache_full();
bool try_cached_core(const Il2CppModule& module, CensorshipInfo& info);
void store_core_cache(const Il2CppModule& module, const CensorshipInfo& info);
void save_rva_cache();
