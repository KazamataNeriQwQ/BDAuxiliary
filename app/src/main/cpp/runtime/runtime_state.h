// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <type_traits>

#include "config.h"
#include "il2cpp_resolver.h"
#include "log.h"
#include "runtime.h"
#include "state.h"

enum HookIndex {
    H_LOAD_VERSION = 0,
    H_VOICE_POSTFIX,
    H_SPINE_ANIM_REF,
    H_SPINE_GRAPHIC,
    H_SPINE_ANIMATION,
    H_SPINE_GROUP,
    H_CAN_PLAY_VOICE,
    H_GET_SOUND_INFO,
    H_ADD_BANK,
    H_UNLOAD_BANK,
    H_CINEMA,
    H_COUNT
};

struct HookRecord {
    const char* name;
    std::string klass;
    std::string method;
    void* target;
    int rc;
};

struct CachedHook {
    uintptr_t rva = 0;
    uint32_t sig = 0;
    bool valid = false;
};

/** Version-keyed RVA cache persisted under the game's private files directory. */
struct RvaCache {
    std::string path;
    int version_code = 0;
    int art_offset = -1;
    int voice_offset = -1;
    std::string art_field_name;
    std::string voice_field_name;
    uintptr_t load_version_rva = 0;
    uint32_t load_version_sig = 0;
    uintptr_t voice_getter_rva = 0;
    uint32_t voice_getter_sig = 0;
    std::string cinema_class;
    std::string cinema_method;
    CachedHook hooks[H_COUNT];
    bool dirty = false;
};

extern HookContext g_ctx;
extern std::mutex g_status_mutex;
extern HookRecord g_hooks[H_COUNT];
extern std::atomic<bool> g_hooks_done;

extern std::mutex g_cache_mutex;
extern RvaCache g_cache;

// ---------------------------------------------------------------- core helpers
void record_hook(int index, void* target, int rc);
std::string hex_value(long long value);
std::string json_escape(const char* s);
bool readable_name(const std::string& s);
int hook_index_by_name(const std::string& name);
bool text_contains(const Il2CppModule& module, uintptr_t p);
uint32_t read_signature(const Il2CppModule& module, uintptr_t p);

bool hook_addr(int index, void* target, void* replace, void** orig);
void* find_method_ptr(const char* ns, const char* cls, const char* name, int argc,
                      void** out_class = nullptr);
void* cached_or_resolve_hook(int index, const char* ns, const char* cls, const char* name,
                             int argc, void** out_class = nullptr);
void store_hook_pointer(int index, void* ptr);
bool class_extends(const Il2CppApi& api, void* klass, const char* base_name, int depth = 16);

// ---------------------------------------------------------------- voice suffix
std::string get_suffix();
void set_suffix(const std::string& s);

// ---------------------------------------------------------------- field override
extern std::recursive_mutex g_voice_mutex;

/** Temporarily replaces CensorshipManager.voice while calling into the game. */
template <typename F>
auto with_voice_field(int value, F fn) {
    using R = decltype(fn());
    void* inst = g_censorship_instance.load();
    int off = g_ctx.info ? g_ctx.info->voice_offset : -1;
    if (!inst || off < 0) return fn();
    std::lock_guard<std::recursive_mutex> lock(g_voice_mutex);
    int* p = reinterpret_cast<int*>(reinterpret_cast<char*>(inst) + off);
    int old = *p;
    *p = value;
    if constexpr (std::is_void_v<R>) {
        fn();
        *p = old;
    } else {
        R result = fn();
        *p = old;
        return result;
    }
}

// ---------------------------------------------------------------- hook entry points
extern void* (*orig_get_voice_postfix)(void*);
extern void* hook_get_voice_postfix(void*);
extern bool (*orig_is_can_play_voice)(void*);
extern bool hook_is_can_play_voice(void*);

extern int (*orig_get_sound_info)(void*, void*, void*);
extern int hook_get_sound_info(void*, void*, void*);
extern void (*orig_add_bank_seq_batch)(void*, void*);
extern void hook_add_bank_seq_batch(void*, void*);
extern void (*orig_unload_bank)(void*, void*, bool);
extern void hook_unload_bank(void*, void*, bool);

void install_spine_fallbacks();
void install_cinema_hook();
