// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

namespace {

void (*orig_cinema_method)(void*, void*) = nullptr;

void hook_cinema_method(void* self, void* arg) {
    if (!orig_cinema_method) return;
    if (!g_cfg.force_std_story.load() || !g_censorship_instance.load()) {
        orig_cinema_method(self, arg);
        return;
    }
    with_voice_field(0, [&]() { orig_cinema_method(self, arg); });
}

}  // namespace

void install_cinema_hook() {
    if (!g_ctx.il2cpp || !g_ctx.module || !g_ctx.info) return;
    {
        std::lock_guard<std::mutex> lock(g_cache_mutex);
        CachedHook& hook = g_cache.hooks[H_CINEMA];
        if (hook.valid && hook.rva && !g_cache.cinema_class.empty()) {
            uintptr_t p = g_ctx.module->base + hook.rva;
            if (text_contains(*g_ctx.module, p) &&
                (!hook.sig || read_signature(*g_ctx.module, p) == hook.sig)) {
                {
                    std::lock_guard<std::mutex> status_lock(g_status_mutex);
                    if (readable_name(g_cache.cinema_class) &&
                        readable_name(g_cache.cinema_method)) {
                        g_hooks[H_CINEMA].klass = g_cache.cinema_class;
                        g_hooks[H_CINEMA].method = g_cache.cinema_method;
                    }
                }
                hook_addr(H_CINEMA, reinterpret_cast<void*>(p),
                          reinterpret_cast<void*>(&hook_cinema_method),
                          reinterpret_cast<void**>(&orig_cinema_method));
                return;
            }
            hook.valid = false;
            hook.rva = 0;
            hook.sig = 0;
            g_cache.dirty = true;
        }
    }
    void* text_type = il2cpp::find_class(*g_ctx.il2cpp, "gamfs.TimelineEx", "TextPlayableBehaviour");
    if (!text_type) {
        text_type = il2cpp::find_class(*g_ctx.il2cpp, "", "TextPlayableBehaviour");
    }
    if (!text_type) {
        bd_log("cinema: TextPlayableBehaviour not found");
        return;
    }
    void* voice_getter_ptr = nullptr;
    if (g_ctx.info->voice_getter) {
        voice_getter_ptr = il2cpp::method_pointer(*g_ctx.il2cpp, g_ctx.info->voice_getter,
                                                 *g_ctx.module);
    }

    void* best_method = nullptr;
    void* best_ptr = nullptr;
    void* best_class = nullptr;
    void* fallback_method = nullptr;
    void* fallback_ptr = nullptr;
    void* fallback_class = nullptr;

    void* domain = g_ctx.il2cpp->domain_get();
    if (!domain) return;
    size_t assembly_count = 0;
    void** assemblies = g_ctx.il2cpp->domain_get_assemblies(domain, &assembly_count);
    if (!assemblies) return;

    for (size_t i = 0; i < assembly_count && !best_method; ++i) {
        if (!assemblies[i]) continue;
        void* image = g_ctx.il2cpp->assembly_get_image(assemblies[i]);
        if (!image) continue;
        uint32_t class_count = g_ctx.il2cpp->image_get_class_count(image);
        for (uint32_t c = 0; c < class_count && !best_method; ++c) {
            void* klass = g_ctx.il2cpp->image_get_class(image, c);
            if (!klass) continue;
            if (!class_extends(*g_ctx.il2cpp, klass, "PlayableBehaviour")) continue;
            void* iter = nullptr;
            while (void* method = g_ctx.il2cpp->class_get_methods(klass, &iter)) {
                if (g_ctx.il2cpp->method_get_param_count(method) != 1) continue;
                void* param_type = g_ctx.il2cpp->method_get_param(method, 0);
                void* param_class = g_ctx.il2cpp->class_from_type(param_type);
                if (param_class != text_type) continue;
                std::string ret = il2cpp::type_name(
                    *g_ctx.il2cpp, g_ctx.il2cpp->method_get_return_type(method));
                if (ret.find("Void") == std::string::npos) continue;
                void* ptr = il2cpp::method_pointer(*g_ctx.il2cpp, method, *g_ctx.module);
                if (!ptr) continue;
                if (!fallback_method) {
                    fallback_method = method;
                    fallback_ptr = ptr;
                    fallback_class = klass;
                }
                if (voice_getter_ptr &&
                    il2cpp::method_calls(*g_ctx.module, ptr, voice_getter_ptr, 0x2000)) {
                    best_method = method;
                    best_ptr = ptr;
                    best_class = klass;
                    break;
                }
            }
        }
    }

    void* method = best_method ? best_method : fallback_method;
    void* ptr = best_ptr ? best_ptr : fallback_ptr;
    void* klass = best_class ? best_class : fallback_class;
    if (!method || !ptr) {
        bd_log("cinema: no candidate method found");
        return;
    }
    bd_log("cinema method: %s::%s ptr=%p calls_getter=%d",
            il2cpp::class_name(*g_ctx.il2cpp, klass).c_str(),
            g_ctx.il2cpp->method_get_name(method), ptr, best_method ? 1 : 0);
    {
        std::string cinema_class = il2cpp::class_name(*g_ctx.il2cpp, klass);
        const char* cinema_method = g_ctx.il2cpp->method_get_name(method);
        std::string method_name = cinema_method ? cinema_method : "?";
        {
            std::lock_guard<std::mutex> lock(g_status_mutex);
            if (readable_name(cinema_class) && readable_name(method_name)) {
                g_hooks[H_CINEMA].klass = cinema_class;
                g_hooks[H_CINEMA].method = method_name;
            }
        }
        {
            std::lock_guard<std::mutex> lock(g_cache_mutex);
            g_cache.cinema_class = cinema_class;
            g_cache.cinema_method = method_name;
            g_cache.dirty = true;
        }
    }
    store_hook_pointer(H_CINEMA, ptr);
    hook_addr(H_CINEMA, ptr, reinterpret_cast<void*>(&hook_cinema_method),
              reinterpret_cast<void**>(&orig_cinema_method));
}
