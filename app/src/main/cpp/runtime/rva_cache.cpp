// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

#include <cctype>
#include <cstdlib>
#include <fstream>

std::mutex g_cache_mutex;
RvaCache g_cache;

namespace {

std::string trim_copy(const std::string& s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) b++;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) e--;
    return s.substr(b, e - b);
}

void load_cache_locked() {
    RvaCache parsed;
    parsed.path = g_cache.path;
    parsed.version_code = g_cache.version_code;
    if (parsed.path.empty()) return;

    std::ifstream in(parsed.path);
    if (!in) {
        bd_log("RVA cache: no file for version %d", parsed.version_code);
        return;
    }

    std::string line;
    while (std::getline(in, line)) {
        line = trim_copy(line);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim_copy(line.substr(0, eq));
        std::string val = trim_copy(line.substr(eq + 1));
        unsigned long long number = strtoull(val.c_str(), nullptr, 0);

        if (key == "version") parsed.version_code = static_cast<int>(number);
        else if (key == "art_offset") parsed.art_offset = static_cast<int>(number);
        else if (key == "voice_offset") parsed.voice_offset = static_cast<int>(number);
        else if (key == "art_field_name") parsed.art_field_name = val;
        else if (key == "voice_field_name") parsed.voice_field_name = val;
        else if (key == "load_version_rva") parsed.load_version_rva = static_cast<uintptr_t>(number);
        else if (key == "load_version_sig") parsed.load_version_sig = static_cast<uint32_t>(number);
        else if (key == "voice_getter_rva") parsed.voice_getter_rva = static_cast<uintptr_t>(number);
        else if (key == "voice_getter_sig") parsed.voice_getter_sig = static_cast<uint32_t>(number);
        else if (key == "cinema_class") parsed.cinema_class = val;
        else if (key == "cinema_method") parsed.cinema_method = val;
        else if (key.rfind("hook.", 0) == 0) {
            if (key.size() > 9 && key.compare(key.size() - 4, 4, ".rva") == 0) {
                std::string name = key.substr(5, key.size() - 9);
                int index = hook_index_by_name(name);
                if (index >= 0) {
                    parsed.hooks[index].rva = static_cast<uintptr_t>(number);
                    parsed.hooks[index].valid = number != 0;
                }
            } else if (key.size() > 9 && key.compare(key.size() - 4, 4, ".sig") == 0) {
                std::string name = key.substr(5, key.size() - 9);
                int index = hook_index_by_name(name);
                if (index >= 0) parsed.hooks[index].sig = static_cast<uint32_t>(number);
            }
        }
    }

    if (parsed.version_code != g_cache.version_code) {
        bd_log("RVA cache: version mismatch %d != %d, ignoring",
                parsed.version_code, g_cache.version_code);
        return;
    }
    g_cache = parsed;
    g_cache.dirty = false;
    bd_log("RVA cache loaded: art=%d voice=%d load=0x%llx",
            g_cache.art_offset, g_cache.voice_offset,
            static_cast<unsigned long long>(g_cache.load_version_rva));
}

void save_cache_locked() {
    if (g_cache.path.empty() || !g_cache.dirty) return;
    std::ofstream out(g_cache.path, std::ios::trunc);
    if (!out) {
        bd_log("RVA cache: cannot write %s", g_cache.path.c_str());
        return;
    }
    out << "# BDAuxiliary resolved RVAs; version-specific\n";
    out << "version=" << g_cache.version_code << "\n";
    out << "art_offset=" << g_cache.art_offset << "\n";
    out << "voice_offset=" << g_cache.voice_offset << "\n";
    out << "art_field_name=" << g_cache.art_field_name << "\n";
    out << "voice_field_name=" << g_cache.voice_field_name << "\n";
    out << std::hex;
    if (g_cache.load_version_rva) {
        out << "load_version_rva=0x" << g_cache.load_version_rva << "\n";
        out << "load_version_sig=0x" << g_cache.load_version_sig << "\n";
    }
    if (g_cache.voice_getter_rva) {
        out << "voice_getter_rva=0x" << g_cache.voice_getter_rva << "\n";
        out << "voice_getter_sig=0x" << g_cache.voice_getter_sig << "\n";
    }
    if (!g_cache.cinema_class.empty()) {
        out << "cinema_class=" << g_cache.cinema_class << "\n";
        out << "cinema_method=" << g_cache.cinema_method << "\n";
    }
    for (int i = 0; i < H_COUNT; ++i) {
        if (!g_cache.hooks[i].valid || !g_cache.hooks[i].rva) continue;
        out << "hook." << g_hooks[i].name << ".rva=0x" << g_cache.hooks[i].rva << "\n";
        out << "hook." << g_hooks[i].name << ".sig=0x" << g_cache.hooks[i].sig << "\n";
    }
    out << std::dec;
    out.flush();
    g_cache.dirty = false;
    bd_log("RVA cache written: %s", g_cache.path.c_str());
}

}  // namespace

void store_hook_pointer(int index, void* ptr) {
    if (!ptr || !g_ctx.module || index < 0 || index >= H_COUNT) return;
    std::lock_guard<std::mutex> lock(g_cache_mutex);
    CachedHook& hook = g_cache.hooks[index];
    hook.rva = reinterpret_cast<uintptr_t>(ptr) - g_ctx.module->base;
    hook.sig = read_signature(*g_ctx.module, reinterpret_cast<uintptr_t>(ptr));
    hook.valid = true;
    g_cache.dirty = true;
}

void configure_rva_cache(const std::string& path, int version_code) {
    std::lock_guard<std::mutex> lock(g_cache_mutex);
    g_cache = RvaCache{};
    g_cache.path = path;
    g_cache.version_code = version_code;
    load_cache_locked();
}

void save_rva_cache() {
    std::lock_guard<std::mutex> lock(g_cache_mutex);
    save_cache_locked();
}

bool rva_cache_full() {
    std::lock_guard<std::mutex> lock(g_cache_mutex);
    if (g_cache.load_version_rva == 0 ||
        g_cache.art_offset <= 0 || g_cache.voice_offset <= 0 ||
        g_cache.art_field_name.empty() || g_cache.voice_field_name.empty()) {
        bd_log("cache incomplete: core rva=%llx art=%d voice=%d names=%d/%d",
                static_cast<unsigned long long>(g_cache.load_version_rva),
                g_cache.art_offset, g_cache.voice_offset,
                g_cache.art_field_name.empty() ? 0 : 1,
                g_cache.voice_field_name.empty() ? 0 : 1);
        return false;
    }
    for (int i = 0; i < H_COUNT; ++i) {
        if (!g_cache.hooks[i].valid || !g_cache.hooks[i].rva) {
            bd_log("cache incomplete: hook %s", g_hooks[i].name);
            return false;
        }
    }
    return true;
}

bool try_cached_core(const Il2CppModule& module, CensorshipInfo& info) {
    std::lock_guard<std::mutex> lock(g_cache_mutex);
    if (!module.base || g_cache.load_version_rva == 0) return false;

    uintptr_t ptr = module.base + g_cache.load_version_rva;
    if (!text_contains(module, ptr) ||
        (g_cache.load_version_sig && read_signature(module, ptr) != g_cache.load_version_sig)) {
        bd_log("RVA cache: LoadVersion signature mismatch, will re-resolve");
        g_cache.load_version_rva = 0;
        g_cache.load_version_sig = 0;
        g_cache.dirty = true;
        return false;
    }

    info.klass = nullptr;
    info.art_field = nullptr;
    info.voice_field = nullptr;
    info.art_property = nullptr;
    info.voice_property = nullptr;
    info.art_offset = g_cache.art_offset;
    info.voice_offset = g_cache.voice_offset;
    info.art_field_name = g_cache.art_field_name;
    info.voice_field_name = g_cache.voice_field_name;
    info.load_version_ptr = reinterpret_cast<void*>(ptr);
    info.voice_getter = nullptr;

    if (g_cache.voice_getter_rva) {
        uintptr_t getter = module.base + g_cache.voice_getter_rva;
        if (text_contains(module, getter) &&
            (!g_cache.voice_getter_sig ||
             read_signature(module, getter) == g_cache.voice_getter_sig)) {
            info.voice_getter = reinterpret_cast<void*>(getter);
        }
    }

    bd_log("RVA cache hit: art=0x%x voice=0x%x load=0x%llx",
            info.art_offset, info.voice_offset,
            static_cast<unsigned long long>(g_cache.load_version_rva));
    return true;
}

void store_core_cache(const Il2CppModule& module, const CensorshipInfo& info) {
    std::lock_guard<std::mutex> lock(g_cache_mutex);
    if (module.base && info.load_version_ptr) {
        uintptr_t ptr = reinterpret_cast<uintptr_t>(info.load_version_ptr);
        if (text_contains(module, ptr)) {
            g_cache.load_version_rva = ptr - module.base;
            g_cache.load_version_sig = read_signature(module, ptr);
            CachedHook& load_version = g_cache.hooks[H_LOAD_VERSION];
            load_version.rva = g_cache.load_version_rva;
            load_version.sig = g_cache.load_version_sig;
            load_version.valid = true;
        }
    }
    g_cache.art_offset = info.art_offset;
    g_cache.voice_offset = info.voice_offset;
    g_cache.art_field_name = info.art_field_name;
    g_cache.voice_field_name = info.voice_field_name;
    if (module.base && info.voice_getter) {
        uintptr_t ptr = reinterpret_cast<uintptr_t>(info.voice_getter);
        if (text_contains(module, ptr)) {
            g_cache.voice_getter_rva = ptr - module.base;
            g_cache.voice_getter_sig = read_signature(module, ptr);
        }
    }
    g_cache.dirty = true;
}
