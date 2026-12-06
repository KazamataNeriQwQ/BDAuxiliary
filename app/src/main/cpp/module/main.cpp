// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include <dlfcn.h>
#include <jni.h>
#include <link.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "config.h"
#include "il2cpp_resolver.h"
#include "log.h"
#include "lsposed.h"
#include "runtime.h"

#include "state.h"

std::atomic<void*> g_censorship_instance{nullptr};

namespace {

JavaVM* g_vm = nullptr;
const NativeAPIEntries* g_api = nullptr;

void* g_il2cpp_handle = nullptr;
Il2CppApi g_il2cpp{};
Il2CppModule g_module{};
CensorshipInfo g_info{};
std::atomic<bool> g_resolver_started{false};
std::atomic<bool> g_hook_installed{false};
std::atomic<bool> g_api_loaded{false};
std::atomic<bool> g_il2cpp_initialized{false};
std::atomic<bool> g_version_changed{false};
std::atomic<bool> g_disabled{false};

void* g_orig_load_version = nullptr;
void* g_orig_il2cpp_init = nullptr;
void* g_orig_il2cpp_init_utf16 = nullptr;

std::string g_files_dir;
std::string g_external_files_dir;
std::string g_version_name;
int g_version_code = 0;

void hook_load_version(void* self) {
    if (!self) return;
    g_censorship_instance.store(self);
    auto orig = reinterpret_cast<void (*)(void*)>(g_orig_load_version);
    if (orig) orig(self);

    int art = *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + g_info.art_offset);
    int voice = *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + g_info.voice_offset);
    int want_art = g_cfg.art.load();
    int want_voice = g_cfg.voice.load();

    bd_log("LoadVersion self=%p server(art=%d voice=%d) want(art=%d voice=%d)",
            self, art, voice, want_art, want_voice);

    if (want_art >= 0) {
        *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + g_info.art_offset) = want_art;
    }
    if (want_voice >= 0) {
        *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + g_info.voice_offset) = want_voice;
    }
    bd_log("LoadVersion applied art=%d voice=%d",
            *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + g_info.art_offset),
            *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + g_info.voice_offset));
}

void install_load_version_hook() {
    if (g_disabled.load()) return;
    if (!g_api || !g_api->hook_func) {
        bd_log("no LSPosed hook_func available");
        return;
    }
    if (!g_info.load_version_ptr) {
        record_load_version(nullptr, -1);
        bd_log("LoadVersion pointer missing");
        return;
    }
    if (g_hook_installed.load()) return;
    int rc = g_api->hook_func(g_info.load_version_ptr,
                              reinterpret_cast<void*>(&hook_load_version),
                              &g_orig_load_version);
    record_load_version(g_info.load_version_ptr, rc);
    if (rc == 0) {
        g_hook_installed = true;
        bd_log("hook LoadVersion OK target=%p orig=%p", g_info.load_version_ptr,
                g_orig_load_version);
    } else {
        bd_log("hook LoadVersion FAILED rc=%d", rc);
    }
}

void* resolver_thread(void*) {
    bd_log("resolver thread started, waiting for il2cpp_init");
    for (int i = 0; i < 900 && !g_disabled.load(); ++i) {
        if (g_il2cpp_initialized.load()) break;
        usleep(100 * 1000);
    }
    if (!g_il2cpp_initialized.load()) {
        bd_log("resolver: il2cpp_init not observed");
        return nullptr;
    }
    bd_log("il2cpp_init observed, resolving");
    if (rva_cache_full()) {
        if (try_cached_core(g_module, g_info)) {
            bd_log("resolver: full RVA cache for this version, skipping metadata search");
            install_load_version_hook();
            HookContext hook_ctx{g_api, &g_il2cpp, &g_module, &g_info};
            install_hooks(hook_ctx);
            save_rva_cache();
            write_runtime_status(g_files_dir);
            if (!g_external_files_dir.empty()) write_runtime_status(g_external_files_dir);
            return nullptr;
        }
    }

    bool name_visible = false;
    for (int i = 0; i < 600 && !g_disabled.load(); ++i) {
        if (!il2cpp::api_ready(g_il2cpp)) {
            usleep(100 * 1000);
            continue;
        }
        if (!name_visible) {
            name_visible = il2cpp::find_class(g_il2cpp, "", "CensorshipManager") != nullptr;
        }
        // If the class name was obfuscated, allow the structural fallback after ~5s.
        if (!name_visible && i < 50) {
            usleep(100 * 1000);
            continue;
        }
        if (name_visible) bd_log("CensorshipManager visible at attempt %d", i);
        CensorshipInfo tmp;
        if (il2cpp::resolve_censorship(g_il2cpp, g_module, tmp)) {
            if (tmp.art_offset > 0) g_info.art_offset = tmp.art_offset;
            if (tmp.voice_offset > 0) g_info.voice_offset = tmp.voice_offset;
            g_info.art_field_name = tmp.art_field_name;
            g_info.voice_field_name = tmp.voice_field_name;
            g_info.klass = tmp.klass;
            g_info.voice_getter = tmp.voice_getter;
            g_info.voice_property = tmp.voice_property;
            g_info.load_version_ptr = tmp.load_version_ptr;
            // Capture the original prologue before the hook rewrites it.
            store_core_cache(g_module, g_info);
            if (!g_hook_installed.load() && g_info.load_version_ptr) {
                install_load_version_hook();
            }
            bd_log("resolved art=0x%x voice=0x%x ptr=%p",
                    g_info.art_offset, g_info.voice_offset, g_info.load_version_ptr);
            if (g_version_changed.exchange(false)) {
                dump_metadata(g_il2cpp, g_module, g_info, g_files_dir,
                              g_external_files_dir, g_version_name);
            }
            HookContext hook_ctx{g_api, &g_il2cpp, &g_module, &g_info};
            install_hooks(hook_ctx);
            save_rva_cache();
            write_runtime_status(g_files_dir);
            if (!g_external_files_dir.empty()) write_runtime_status(g_external_files_dir);
            return nullptr;
        } else {
            bd_log("resolve_censorship incomplete at attempt %d", i);
        }
        // Structural scans are expensive; retry them slowly when the name is hidden.
        usleep((name_visible ? 100 : 2000) * 1000);
    }
    bd_log("resolver thread timed out");
    return nullptr;
}

void start_resolver_thread() {
    static std::atomic<bool> started{false};
    if (started.exchange(true)) return;
    pthread_t th;
    if (pthread_create(&th, nullptr, resolver_thread, nullptr) == 0) {
        pthread_detach(th);
    } else {
        bd_log("pthread_create failed");
    }
}

void* hook_il2cpp_init(const char* name) {
    auto orig = reinterpret_cast<void* (*)(const char*)>(g_orig_il2cpp_init);
    void* r = orig ? orig(name) : nullptr;
    bd_log("il2cpp_init(%s) -> %p", name ? name : "?", r);
    g_il2cpp_initialized.store(true);
    start_resolver_thread();
    return r;
}

void* hook_il2cpp_init_utf16(const uint16_t* name) {
    auto orig = reinterpret_cast<void* (*)(const uint16_t*)>(g_orig_il2cpp_init_utf16);
    void* r = orig ? orig(name) : nullptr;
    bd_log("il2cpp_init_utf16 -> %p", r);
    g_il2cpp_initialized.store(true);
    start_resolver_thread();
    return r;
}

void on_libil2cpp_loaded(void* handle) {
    if (g_disabled.load()) {
        bd_log("safe mode active, skipping il2cpp hooks");
        return;
    }
    if (g_resolver_started.exchange(true)) return;
    bd_log("libil2cpp loaded handle=%p", handle);
    g_il2cpp_handle = handle;
    il2cpp::load_module_info("libil2cpp.so", g_module);
    if (!il2cpp::load_api(handle, g_il2cpp)) {
        bd_log("il2cpp api load failed");
        return;
    }
    g_api_loaded = true;

    if (g_api && g_api->hook_func) {
        void* p_init = dlsym(handle, "il2cpp_init");
        if (p_init) {
            int rc = g_api->hook_func(p_init, reinterpret_cast<void*>(&hook_il2cpp_init),
                                      &g_orig_il2cpp_init);
            bd_log("hook il2cpp_init rc=%d", rc);
        }
        void* p_init16 = dlsym(handle, "il2cpp_init_utf16");
        if (p_init16) {
            int rc = g_api->hook_func(p_init16, reinterpret_cast<void*>(&hook_il2cpp_init_utf16),
                                      &g_orig_il2cpp_init_utf16);
            bd_log("hook il2cpp_init_utf16 rc=%d", rc);
        }
    }
}

void on_module_loaded(const char* name, void* handle) {
    if (!name) return;
    if (strstr(name, "libil2cpp.so")) {
        on_libil2cpp_loaded(handle);
    } else if (strstr(name, "libfmodstudio.so")) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true)) bd_log("dlopen %s handle=%p", name, handle);
        on_fmod_loaded(handle, g_api);
    } else if (strstr(name, "libunity.so")) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true)) bd_log("dlopen %s handle=%p", name, handle);
    }
}

std::string jstring_to_utf8(JNIEnv* env, jstring s) {
    if (!s) return {};
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}

bool is_libil2cpp_loaded() {
    struct Ctx {
        bool found;
    } ctx{false};
    dl_iterate_phdr(
        [](struct dl_phdr_info* info, size_t, void* data) -> int {
            Ctx* c = reinterpret_cast<Ctx*>(data);
            if (!info || !info->dlpi_name) return 0;
            const char* base = strrchr(info->dlpi_name, '/');
            base = base ? base + 1 : info->dlpi_name;
            if (strcmp(base, "libil2cpp.so") == 0) {
                c->found = true;
                return 1;
            }
            return 0;
        },
        &ctx);
    return ctx.found;
}

void* libil2cpp_poll_thread(void*) {
    for (int i = 0; i < 900; ++i) {
        if (is_libil2cpp_loaded()) {
            void* h = dlopen("libil2cpp.so", RTLD_NOW);
            if (h) {
                bd_log("libil2cpp poll found handle=%p", h);
                on_libil2cpp_loaded(h);
                return nullptr;
            }
        }
        usleep(100 * 1000);
    }
    return nullptr;
}

void start_libil2cpp_poll() {
    pthread_t th;
    if (pthread_create(&th, nullptr, libil2cpp_poll_thread, nullptr) == 0) {
        pthread_detach(th);
    }
}

}  // namespace

extern "C" __attribute__((visibility("default"), used))
NativeOnModuleLoaded native_init(const NativeAPIEntries* entries) {
    g_api = entries;
    bd_log("native_init api_version=%u hook_func=%p", entries ? entries->version : 0,
            entries ? reinterpret_cast<void*>(entries->hook_func) : nullptr);
    return on_module_loaded;
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    g_vm = vm;
    bd_log("JNI_OnLoad");
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL
Java_moe_browndust2_auxiliary_module_Native_setup(JNIEnv* env, jclass, jstring files_dir,
                                    jstring external_dir, jstring package_name,
                                    jint version_code, jstring version_name, jint art, jint voice,
                                    jboolean std_missing, jboolean r18_missing) {
    std::string dir = jstring_to_utf8(env, files_dir);
    std::string ext = jstring_to_utf8(env, external_dir);
    std::string pkg = jstring_to_utf8(env, package_name);
    std::string vname = jstring_to_utf8(env, version_name);
    g_files_dir = dir;
    g_external_files_dir = ext;
    g_version_name = vname;
    g_version_code = version_code;
    bd_log_init((dir + "/bda.log").c_str());
    bd_log("Native.setup files=%s external=%s package=%s version=%s(%d) art=%d voice=%d std=%d r18=%d",
            dir.c_str(), ext.c_str(), pkg.c_str(), vname.c_str(), version_code, art, voice,
            std_missing ? 1 : 0, r18_missing ? 1 : 0);

    std::string cache_path = dir + "/bda_rva_" + std::to_string(version_code) + ".txt";
    configure_rva_cache(cache_path, version_code);

    config_set(art, voice, std_missing != 0, r18_missing != 0);

    if (access((dir + "/bda.disable").c_str(), F_OK) == 0) {
        g_disabled.store(true);
        bd_log("SAFE MODE: bda.disable exists, hooks disabled");
        return;
    }

    std::string vfile = dir + "/bda_version.txt";
    int old_version = -1;
    {
        std::ifstream in(vfile);
        if (in) in >> old_version;
    }
    if (old_version != version_code) {
        g_version_changed.store(true);
        std::ofstream out(vfile, std::ios::trunc);
        out << version_code;
        bd_log("game version changed (%d -> %d), metadata will be re-parsed",
                old_version, version_code);
    }
    start_libil2cpp_poll();
}

extern "C" JNIEXPORT jstring JNICALL
Java_moe_browndust2_auxiliary_module_Native_status(JNIEnv* env, jclass) {
    char buf[512];
    snprintf(buf, sizeof(buf),
             "il2cpp=%s hook=%s ptr=%p art=0x%x voice=0x%x cfg(%s) version=%s",
             g_api_loaded ? "yes" : "no", g_hook_installed ? "yes" : "no",
             g_info.load_version_ptr, g_info.art_offset, g_info.voice_offset,
             config_to_string().c_str(), g_version_name.c_str());
    return env->NewStringUTF(buf);
}

extern "C" JNIEXPORT jstring JNICALL
Java_moe_browndust2_auxiliary_module_Native_runtimeStatus(JNIEnv* env, jclass) {
    std::string status = runtime_status_json();
    return env->NewStringUTF(status.c_str());
}
