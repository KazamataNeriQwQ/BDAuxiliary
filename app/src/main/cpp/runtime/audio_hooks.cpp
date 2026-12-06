// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>

namespace {

static bool ends_with_str(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() &&
           s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static bool looks_like_voice(const std::string& path) {
    std::string l = lower(path);
    return l.find("voice") != std::string::npos || l.find("localize") != std::string::npos;
}

static std::string strip_all(std::string s, const std::string& suffix) {
    if (suffix.empty()) return s;
    size_t p;
    while ((p = s.find(suffix)) != std::string::npos) {
        s.erase(p, suffix.size());
    }
    return s;
}

// ---------------------------------------------------------------- FMOD key fallback
}  // namespace

int (*orig_get_sound_info)(void*, void*, void*) = nullptr;

int hook_get_sound_info(void* self, void* key, void* info) {
    if (!orig_get_sound_info) return -1;
    int result = orig_get_sound_info(self, key, info);
    if (result == 0 || !key) return result;
    std::string k = il2cpp::to_utf8(il2cpp::string_view(key));
    std::string suffix = get_suffix();
    if (suffix.empty()) return result;

    if (g_cfg.key_fallback.load() && ends_with_str(k, suffix)) {
        std::string plain = k.substr(0, k.size() - suffix.size());
        void* ps = g_ctx.il2cpp->string_new(plain.c_str());
        int r2 = orig_get_sound_info(self, ps, info);
        if (r2 == 0) {
            bd_log("sound key fallback: %s -> %s", k.c_str(), plain.c_str());
            return r2;
        }
    } else if (g_cfg.r18_missing.load() && looks_like_voice(k)) {
        std::string r18 = k + suffix;
        void* ps = g_ctx.il2cpp->string_new(r18.c_str());
        int r2 = orig_get_sound_info(self, ps, info);
        if (r2 == 0) {
            bd_log("sound key r18 fallback: %s -> %s", k.c_str(), r18.c_str());
            return r2;
        }
    }
    return result;
}

// ---------------------------------------------------------------- bank pairing
void (*orig_add_bank_seq_batch)(void*, void*) = nullptr;
std::mutex g_bank_mutex;
std::unordered_map<std::string, std::string> g_extra_path_by_main;
std::atomic<int> g_paired_log_count{0};

void hook_add_bank_seq_batch(void* self, void* path) {
    if (!orig_add_bank_seq_batch) return;
    if (!path) {
        orig_add_bank_seq_batch(self, path);
        return;
    }
    std::string name = il2cpp::to_utf8(il2cpp::string_view(path));
    std::string suffix = get_suffix();
    std::string extra_path;

    if (!suffix.empty() && g_cfg.std_bank.load() &&
        name.find(suffix) != std::string::npos) {
        // Match the PC plugin: remove every occurrence of the voice suffix.
        extra_path = strip_all(name, suffix);
    }

    orig_add_bank_seq_batch(self, path);
    if (!extra_path.empty() && extra_path != name) {
        void* ps = g_ctx.il2cpp->string_new(extra_path.c_str());
        orig_add_bank_seq_batch(self, ps);
        {
            std::lock_guard<std::mutex> lock(g_bank_mutex);
            g_extra_path_by_main[name] = extra_path;
        }
        if (g_paired_log_count.fetch_add(1) < 20) {
            bd_log("bank paired add: %s -> %s", name.c_str(), extra_path.c_str());
        }
    }
}

void (*orig_unload_bank)(void*, void*, bool) = nullptr;

void hook_unload_bank(void* self, void* path, bool unload_sample_data) {
    if (!orig_unload_bank) return;
    std::string p = path ? il2cpp::to_utf8(il2cpp::string_view(path)) : "";
    std::string extra;
    {
        std::lock_guard<std::mutex> lock(g_bank_mutex);
        auto it = g_extra_path_by_main.find(p);
        if (it != g_extra_path_by_main.end()) {
            extra = it->second;
            g_extra_path_by_main.erase(it);
        }
    }
    orig_unload_bank(self, path, unload_sample_data);
    if (!extra.empty()) {
        void* es = g_ctx.il2cpp->string_new(extra.c_str());
        bd_log("bank unload paired: %s", extra.c_str());
        orig_unload_bank(self, es, unload_sample_data);
    }
}

void on_fmod_loaded(void* handle, const NativeAPIEntries* api) {
    (void)handle;
    if (g_ctx.api == nullptr) g_ctx.api = api;
    bd_log("runtime: libfmodstudio loaded (managed hooks are installed after il2cpp init)");
}
