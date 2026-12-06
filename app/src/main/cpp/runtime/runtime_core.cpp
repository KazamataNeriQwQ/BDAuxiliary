// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

#include <cstdio>
#include <cstring>

HookContext g_ctx{};

std::mutex g_status_mutex;
HookRecord g_hooks[H_COUNT] = {
        {"LoadVersion", "CensorshipManager", "LoadVersion", nullptr, -1},
        {"GetVoiceVersionPostFix", "CensorshipManager", "GetVoiceVersionPostFix", nullptr, -1},
        {"AnimationReferenceAsset.Initialize", "Spine.Unity.AnimationReferenceAsset", "Initialize", nullptr, -1},
        {"SkeletonGraphic.Initialize", "Spine.Unity.SkeletonGraphic", "Initialize", nullptr, -1},
        {"SkeletonAnimation.Initialize", "Spine.Unity.SkeletonAnimation", "Initialize", nullptr, -1},
        {"SpineInteractionActionController.GroupMotion", "SpineInteractionActionController", "GroupMotion", nullptr, -1},
        {"IsCanPlayVoiceSound", "SpineInteractionUI_VoiceSetting", "IsCanPlayVoiceSound", nullptr, -1},
        {"FMOD.System.getSoundInfo", "FMOD.Studio.System", "getSoundInfo", nullptr, -1},
        {"SoundManager.AddBankSeqBatch", "SoundManager", "AddBankSeqBatch", nullptr, -1},
        {"SoundManager.UnloadBank", "SoundManager", "UnloadBank", nullptr, -1},
        {"cinema_method", "PlayableBehaviour", "TextPlayableBehaviour", nullptr, -1}
};
std::atomic<bool> g_hooks_done{false};

std::mutex g_suffix_mutex;
std::string g_voice_suffix = "_R18";

std::recursive_mutex g_voice_mutex;

void record_hook(int index, void* target, int rc) {
    if (index < 0 || index >= H_COUNT) return;
    std::lock_guard<std::mutex> lock(g_status_mutex);
    g_hooks[index].target = target;
    g_hooks[index].rc = rc;
}

std::string hex_value(long long value) {
    char buf[32];
    snprintf(buf, sizeof(buf), "0x%llx", value);
    return buf;
}

std::string json_escape(const char* s) {
    std::string out;
    if (!s) return out;
    for (const char* p = s; *p; ++p) {
        char c = *p;
        if (c == '"' || c == '\\') {
            out.push_back('\\');
            out.push_back(c);
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out += "\\u00";
            const char* hex = "0123456789abcdef";
            out.push_back(hex[(c >> 4) & 0xF]);
            out.push_back(hex[c & 0xF]);
        } else {
            out.push_back(c);
        }
    }
    return out;
}

// Obfuscated metadata names are arbitrary non-ASCII bytes; only show names
// that are actually readable in the hook report.
bool readable_name(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

int hook_index_by_name(const std::string& name) {
    for (int i = 0; i < H_COUNT; ++i) {
        if (name == g_hooks[i].name) return i;
    }
    return -1;
}

bool text_contains(const Il2CppModule& module, uintptr_t p) {
    return module.text_start && p >= module.text_start && p + 4 <= module.text_end;
}

uint32_t read_signature(const Il2CppModule& module, uintptr_t p) {
    if (!text_contains(module, p)) return 0;
    return *reinterpret_cast<const uint32_t*>(p);
}

std::string get_suffix() {
    std::lock_guard<std::mutex> lock(g_suffix_mutex);
    return g_voice_suffix;
}

void set_suffix(const std::string& s) {
    if (s.empty()) return;
    std::lock_guard<std::mutex> lock(g_suffix_mutex);
    g_voice_suffix = s;
}

bool hook_addr(int index, void* target, void* replace, void** orig) {
    const char* name = (index >= 0 && index < H_COUNT) ? g_hooks[index].name : "?";
    if (!g_ctx.api || !g_ctx.api->hook_func || !target) {
        record_hook(index, target, -1);
        bd_log("hook %s skipped (api=%p target=%p)", name, g_ctx.api, target);
        return false;
    }
    int rc = g_ctx.api->hook_func(target, replace, orig);
    record_hook(index, target, rc);
    bd_log("hook %s target=%p rc=%d orig=%p", name, target, rc, orig ? *orig : nullptr);
    return rc == 0;
}

void* find_method_ptr(const char* ns, const char* cls, const char* name, int argc,
                      void** out_class) {
    if (!g_ctx.il2cpp || !g_ctx.module) return nullptr;
    void* klass = il2cpp::find_class(*g_ctx.il2cpp, ns, cls);
    if (!klass) return nullptr;
    if (out_class) *out_class = klass;
    void* method = il2cpp::find_method(klass, *g_ctx.il2cpp, name, argc);
    if (!method) return nullptr;
    return il2cpp::method_pointer(*g_ctx.il2cpp, method, *g_ctx.module);
}

void* cached_or_resolve_hook(int index, const char* ns, const char* cls, const char* name,
                             int argc, void** out_class) {
    if (!g_ctx.module) return nullptr;
    {
        std::lock_guard<std::mutex> lock(g_cache_mutex);
        CachedHook& hook = g_cache.hooks[index];
        if (hook.valid && hook.rva) {
            uintptr_t p = g_ctx.module->base + hook.rva;
            if (text_contains(*g_ctx.module, p) &&
                (!hook.sig || read_signature(*g_ctx.module, p) == hook.sig)) {
                return reinterpret_cast<void*>(p);
            }
            hook.valid = false;
            hook.rva = 0;
            hook.sig = 0;
            g_cache.dirty = true;
        }
    }
    void* ptr = find_method_ptr(ns, cls, name, argc, out_class);
    if (ptr) store_hook_pointer(index, ptr);
    return ptr;
}

bool class_extends(const Il2CppApi& api, void* klass, const char* base_name, int depth) {
    while (klass && depth-- > 0) {
        const char* n = api.class_get_name(klass);
        if (n && strcmp(n, base_name) == 0) return true;
        klass = api.class_get_parent(klass);
    }
    return false;
}
