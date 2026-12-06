// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "il2cpp_resolver.h"

#include <dlfcn.h>
#include <link.h>

#include <cstring>
#include <string>
#include <vector>

#include "log.h"

namespace {

template <typename T>
bool sym(void* handle, const char* name, T& out) {
    out = reinterpret_cast<T>(dlsym(handle, name));
    if (!out) {
        bd_log("missing symbol %s", name);
        return false;
    }
    return true;
}

std::string prop_backing_name(const char* prop) {
    std::string s = "<";
    s += prop ? prop : "";
    s += ">k__BackingField";
    return s;
}

}  // namespace

namespace il2cpp {

bool load_api(void* handle, Il2CppApi& api) {
    memset(&api, 0, sizeof(api));
    bool ok = true;
    ok &= sym(handle, "il2cpp_domain_get", api.domain_get);
    ok &= sym(handle, "il2cpp_domain_get_assemblies", api.domain_get_assemblies);
    ok &= sym(handle, "il2cpp_assembly_get_image", api.assembly_get_image);
    ok &= sym(handle, "il2cpp_image_get_name", api.image_get_name);
    ok &= sym(handle, "il2cpp_class_from_name", api.class_from_name);
    ok &= sym(handle, "il2cpp_class_get_method_from_name", api.class_get_method_from_name);
    ok &= sym(handle, "il2cpp_class_get_methods", api.class_get_methods);
    ok &= sym(handle, "il2cpp_class_get_properties", api.class_get_properties);
    ok &= sym(handle, "il2cpp_class_get_fields", api.class_get_fields);
    ok &= sym(handle, "il2cpp_class_get_field_from_name", api.class_get_field_from_name);
    ok &= sym(handle, "il2cpp_class_get_name", api.class_get_name);
    ok &= sym(handle, "il2cpp_class_get_namespace", api.class_get_namespace);
    ok &= sym(handle, "il2cpp_class_get_parent", api.class_get_parent);
    ok &= sym(handle, "il2cpp_class_from_type", api.class_from_type);
    ok &= sym(handle, "il2cpp_field_get_type", api.field_get_type);
    ok &= sym(handle, "il2cpp_field_get_offset", api.field_get_offset);
    ok &= sym(handle, "il2cpp_field_get_name", api.field_get_name);
    ok &= sym(handle, "il2cpp_field_static_get_value", api.field_static_get_value);
    ok &= sym(handle, "il2cpp_property_get_name", api.property_get_name);
    ok &= sym(handle, "il2cpp_property_get_get_method", api.property_get_get_method);
    ok &= sym(handle, "il2cpp_method_get_return_type", api.method_get_return_type);
    ok &= sym(handle, "il2cpp_method_get_name", api.method_get_name);
    ok &= sym(handle, "il2cpp_method_get_param_count", api.method_get_param_count);
    ok &= sym(handle, "il2cpp_method_get_param", api.method_get_param);
    ok &= sym(handle, "il2cpp_type_get_name", api.type_get_name);
    ok &= sym(handle, "il2cpp_string_new", api.string_new);
    ok &= sym(handle, "il2cpp_image_get_class_count", api.image_get_class_count);
    ok &= sym(handle, "il2cpp_image_get_class", api.image_get_class);
    api.method_is_static = reinterpret_cast<bool (*)(void*)>(
            dlsym(handle, "il2cpp_method_is_static"));
    if (!api.method_is_static) {
        bd_log("optional symbol il2cpp_method_is_static missing");
    }
    return ok;
}

bool load_module_info(const char* soname, Il2CppModule& out) {
    struct Ctx {
        const char* wanted;
        Il2CppModule* out;
        bool found;
    } ctx{soname, &out, false};

    dl_iterate_phdr(
        [](struct dl_phdr_info* info, size_t, void* data) -> int {
            Ctx* c = reinterpret_cast<Ctx*>(data);
            if (!info || !info->dlpi_name) return 0;
            const char* base = strrchr(info->dlpi_name, '/');
            base = base ? base + 1 : info->dlpi_name;
            if (strcmp(base, c->wanted) != 0) return 0;
            Il2CppModule m;
            m.base = info->dlpi_addr;
            for (int i = 0; i < info->dlpi_phnum; ++i) {
                const ElfW(Phdr)& ph = info->dlpi_phdr[i];
                if (ph.p_type != PT_LOAD) continue;
                if (ph.p_flags & PF_X) {
                    uintptr_t s = m.base + ph.p_vaddr;
                    uintptr_t e = s + ph.p_memsz;
                    if (!m.text_start || s < m.text_start) m.text_start = s;
                    if (e > m.text_end) m.text_end = e;
                }
            }
            *c->out = m;
            c->found = true;
            return 1;
        },
        &ctx);

    if (ctx.found) {
        bd_log("module %s base=%p text=%p..%p", soname,
                reinterpret_cast<void*>(out.base),
                reinterpret_cast<void*>(out.text_start),
                reinterpret_cast<void*>(out.text_end));
    }
    return ctx.found;
}

bool api_ready(const Il2CppApi& api) {
    if (!api.domain_get) return false;
    return api.domain_get() != nullptr;
}

void* find_class(const Il2CppApi& api, const char* namespaze, const char* name) {
    if (!api.domain_get || !api.domain_get_assemblies) return nullptr;
    void* domain = api.domain_get();
    if (!domain) return nullptr;
    size_t count = 0;
    void** assemblies = api.domain_get_assemblies(domain, &count);
    if (!assemblies) return nullptr;
    for (size_t i = 0; i < count; ++i) {
        if (!assemblies[i]) continue;
        void* image = api.assembly_get_image(assemblies[i]);
        if (!image) continue;
        void* klass = api.class_from_name(image, namespaze ? namespaze : "", name);
        if (klass) return klass;
    }
    return nullptr;
}

void* find_method(void* klass, const Il2CppApi& api, const char* name, int argc) {
    if (!klass || !api.class_get_method_from_name) return nullptr;
    return api.class_get_method_from_name(klass, name, argc);
}

void* method_pointer(const Il2CppApi& api, void* method_info, const Il2CppModule& module) {
    (void)api;
    if (!method_info) return nullptr;
    void* p = *reinterpret_cast<void**>(method_info);
    uintptr_t addr = reinterpret_cast<uintptr_t>(p);
    if (addr < module.text_start || addr >= module.text_end) {
        bd_log("method pointer %p outside text range", p);
        return nullptr;
    }
    return p;
}

bool method_calls(const Il2CppModule& module, void* method_info, void* target, size_t scan_bytes) {
    if (!method_info || !target) return false;
    uintptr_t pc = reinterpret_cast<uintptr_t>(method_info);
    uintptr_t end = pc + scan_bytes;
    if (end > module.text_end) end = module.text_end;
    for (uintptr_t p = pc; p + 4 <= end; p += 4) {
        uint32_t insn = *reinterpret_cast<uint32_t*>(p);
        if ((insn & 0xFC000000u) != 0x94000000u) continue;
        int64_t imm = static_cast<int64_t>(insn & 0x03FFFFFFu) << 2;
        if (imm & (1ll << 27)) imm |= ~((1ll << 28) - 1);
        uintptr_t dst = p + static_cast<uintptr_t>(imm);
        if (dst == reinterpret_cast<uintptr_t>(target)) return true;
    }
    return false;
}

std::string type_name(const Il2CppApi& api, void* type) {
    if (!type || !api.type_get_name) return {};
    char* n = api.type_get_name(type);
    return n ? std::string(n) : std::string();
}

std::string class_name(const Il2CppApi& api, void* klass) {
    if (!klass) return {};
    const char* ns = api.class_get_namespace(klass);
    const char* n = api.class_get_name(klass);
    std::string s;
    if (ns && *ns) {
        s += ns;
        s += ".";
    }
    s += n ? n : "<null>";
    return s;
}

void* enum_field_for_member(const Il2CppApi& api, void* klass, const char* member) {
    if (!klass) return nullptr;
    void* f = api.class_get_field_from_name(klass, member);
    if (f) return f;
    void* iter = nullptr;
    while (void* cur = api.class_get_fields(klass, &iter)) {
        const char* n = api.field_get_name(cur);
        if (n && strcmp(n, member) == 0) return cur;
    }
    return nullptr;
}

// ARM64 scan: does this method store 32-bit values at both field offsets?
bool scan_method_stores(const Il2CppModule& module, void* ptr, int art_off, int voice_off) {
    if (!ptr || art_off <= 0 || voice_off <= 0) return false;
    uintptr_t p = reinterpret_cast<uintptr_t>(ptr);
    uintptr_t end = p + 0x1000;
    if (end > module.text_end) end = module.text_end;
    bool art = false;
    bool voice = false;
    bool saw_store = false;
    for (; p + 4 <= end; p += 4) {
        uint32_t insn = *reinterpret_cast<const uint32_t*>(p);

        // STR <Wt>, [<Xn|SP>{, #<imm>}]
        if ((insn & 0xFFC00000u) == 0xB9000000u) {
            int imm = static_cast<int>((insn >> 10) & 0xFFFu);
            if (imm == art_off) art = saw_store = true;
            if (imm == voice_off) voice = saw_store = true;
        }

        // STP <Wt>, <Wt2>, [<Xn|SP>{, #<imm>}]
        if ((insn & 0xFFC00000u) == 0x29000000u) {
            int imm = static_cast<int>((insn >> 15) & 0x7Fu) * 4;
            if (imm == art_off && voice_off == art_off + 4) art = voice = saw_store = true;
            if (imm == voice_off && art_off == voice_off + 4) art = voice = saw_store = true;
        }

        if (art && voice) return true;

        // Stop at the first RET once we have seen a relevant store.
        if (insn == 0xD65F03C0u && saw_store) break;
    }
    return art && voice;
}

void* find_method_setting_offsets(const Il2CppApi& api, const Il2CppModule& module,
                                  void* klass, int art_off, int voice_off,
                                  void** out_ptr) {
    void* best = nullptr;
    void* best_ptr = nullptr;
    void* iter = nullptr;
    while (void* method = api.class_get_methods(klass, &iter)) {
        if (!method) continue;
        if (api.method_get_param_count(method) != 0) continue;
        if (api.method_is_static && api.method_is_static(method)) continue;
        void* ptr = method_pointer(api, method, module);
        if (!ptr || !scan_method_stores(module, ptr, art_off, voice_off)) continue;
        const char* name = api.method_get_name(method);
        if (name && (strcmp(name, ".ctor") == 0 || strcmp(name, ".cctor") == 0)) continue;
        if (name && strstr(name, "LoadVersion")) {
            if (out_ptr) *out_ptr = ptr;
            return method;
        }
        if (!best) {
            best = method;
            best_ptr = ptr;
        }
    }
    if (best && out_ptr) *out_ptr = best_ptr;
    return best;
}

bool resolve_censorship(const Il2CppApi& api, const Il2CppModule& module, CensorshipInfo& out) {
    out = CensorshipInfo{};
    void* klass = find_class(api, "", "CensorshipManager");
    if (!klass) {
        bd_log("CensorshipManager not found");
        return false;
    }
    out.klass = klass;
    bd_log("CensorshipManager klass=%p (%s)", klass, class_name(api, klass).c_str());

    // Find the two enum-typed properties: V3 => art, R18 => voice.
    void* iter = nullptr;
    while (void* prop = api.class_get_properties(klass, &iter)) {
        const char* pname = api.property_get_name(prop);
        void* getter = api.property_get_get_method(prop);
        if (!getter) continue;
        void* ret_type = api.method_get_return_type(getter);
        void* ret_class = api.class_from_type(ret_type);
        if (!ret_class) continue;

        bool is_art = enum_field_for_member(api, ret_class, "V3") != nullptr;
        bool is_voice = enum_field_for_member(api, ret_class, "R18") != nullptr;
        if (!is_art && !is_voice) continue;

        std::string backing = prop_backing_name(pname);
        void* field = api.class_get_field_from_name(klass, backing.c_str());
        if (!field) {
            // fallback: find a field of this enum type
            void* fiter = nullptr;
            while (void* f = api.class_get_fields(klass, &fiter)) {
                void* ft = api.field_get_type(f);
                void* fk = api.class_from_type(ft);
                if (fk == ret_class) {
                    field = f;
                    break;
                }
            }
        }
        if (!field) {
            bd_log("property %s: backing field not found", pname ? pname : "?");
            continue;
        }
        int off = static_cast<int>(api.field_get_offset(field));
        if (is_art) {
            out.art_property = prop;
            out.art_field = field;
            out.art_offset = off;
            out.art_field_name = api.field_get_name(field) ? api.field_get_name(field) : "";
            bd_log("art property=%s field=%s offset=0x%x", pname ? pname : "?",
                    api.field_get_name(field), off);
        } else {
            out.voice_property = prop;
            out.voice_getter = getter;
            out.voice_field = field;
            out.voice_offset = off;
            out.voice_field_name = api.field_get_name(field) ? api.field_get_name(field) : "";
            bd_log("voice property=%s field=%s offset=0x%x", pname ? pname : "?",
                    api.field_get_name(field), off);
        }
    }

    // Fallback: scan fields directly if properties were not enough.
    if (out.art_offset < 0 || out.voice_offset < 0) {
        void* fiter = nullptr;
        while (void* f = api.class_get_fields(klass, &fiter)) {
            void* ft = api.field_get_type(f);
            void* fk = api.class_from_type(ft);
            if (!fk) continue;
            bool is_art = enum_field_for_member(api, fk, "V3") != nullptr;
            bool is_voice = enum_field_for_member(api, fk, "R18") != nullptr;
            if (!is_art && !is_voice) continue;
            int off = static_cast<int>(api.field_get_offset(f));
            if (is_art && out.art_offset < 0) {
                out.art_field = f;
                out.art_offset = off;
                out.art_field_name = api.field_get_name(f) ? api.field_get_name(f) : "";
                bd_log("art field(fallback)=%s offset=0x%x", api.field_get_name(f), off);
            } else if (is_voice && out.voice_offset < 0) {
                out.voice_field = f;
                out.voice_offset = off;
                out.voice_field_name = api.field_get_name(f) ? api.field_get_name(f) : "";
                bd_log("voice field(fallback)=%s offset=0x%x", api.field_get_name(f), off);
            }
        }
    }

    if (!out.load_version_method) {
        out.load_version_method = api.class_get_method_from_name(klass, "LoadVersion", 0);
    }
    if (!out.load_version_method && out.art_offset > 0 && out.voice_offset > 0) {
        void* ptr = nullptr;
        out.load_version_method = find_method_setting_offsets(api, module, klass,
                                                               out.art_offset, out.voice_offset,
                                                               &ptr);
        if (out.load_version_method) {
            out.load_version_ptr = ptr;
            bd_log("LoadVersion method found structurally: %s ptr=%p",
                    api.method_get_name(out.load_version_method), ptr);
        }
    }
    if (out.load_version_method && !out.load_version_ptr) {
        out.load_version_ptr = method_pointer(api, out.load_version_method, module);
    }
    if (out.load_version_method) {
        bd_log("LoadVersion MethodInfo=%p name=%s ptr=%p (base+0x%llx)",
                out.load_version_method, api.method_get_name(out.load_version_method),
                out.load_version_ptr,
                static_cast<unsigned long long>(
                    reinterpret_cast<uintptr_t>(out.load_version_ptr) - module.base));
    } else {
        bd_log("LoadVersion method not found");
    }

    bool ok = out.load_version_ptr && out.art_offset > 0 && out.voice_offset > 0;
    bd_log("resolve_censorship: %s (art=0x%x voice=0x%x ptr=%p)", ok ? "OK" : "INCOMPLETE",
            out.art_offset, out.voice_offset, out.load_version_ptr);
    return ok;
}

StringView string_view(void* il2cpp_string) {
    struct Layout {
        void* klass;
        void* monitor;
        int32_t length;
        uint16_t chars[1];
    };
    if (!il2cpp_string) return {};
    auto* s = reinterpret_cast<Layout*>(il2cpp_string);
    StringView v;
    v.length = s->length;
    v.chars = s->chars;
    return v;
}

std::string to_utf8(StringView view) {
    std::string out;
    out.reserve(static_cast<size_t>(view.length) + 1);
    for (int32_t i = 0; i < view.length; ++i) {
        uint32_t c = view.chars[i];
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (c >> 12)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

bool ends_with(StringView view, const char* suffix) {
    if (!suffix) return false;
    size_t n = strlen(suffix);
    if (static_cast<size_t>(view.length) < n) return false;
    const uint16_t* tail = view.chars + (view.length - static_cast<int32_t>(n));
    for (size_t i = 0; i < n; ++i) {
        if (tail[i] != static_cast<uint8_t>(suffix[i])) return false;
    }
    return true;
}

}  // namespace il2cpp
