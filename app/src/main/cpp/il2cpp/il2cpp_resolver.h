// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct Il2CppApi {
    void* (*domain_get)();
    void** (*domain_get_assemblies)(void*, size_t*);
    void* (*assembly_get_image)(void*);
    const char* (*image_get_name)(void*);
    void* (*class_from_name)(void*, const char*, const char*);
    void* (*class_get_method_from_name)(void*, const char*, int);
    void* (*class_get_methods)(void*, void**);
    void* (*class_get_properties)(void*, void**);
    void* (*class_get_fields)(void*, void**);
    void* (*class_get_field_from_name)(void*, const char*);
    const char* (*class_get_name)(void*);
    const char* (*class_get_namespace)(void*);
    void* (*class_get_parent)(void*);
    void* (*class_from_type)(void*);
    void* (*field_get_type)(void*);
    size_t (*field_get_offset)(void*);
    const char* (*field_get_name)(void*);
    void (*field_static_get_value)(void*, void*);
    const char* (*property_get_name)(void*);
    void* (*property_get_get_method)(void*);
    void* (*method_get_return_type)(void*);
    const char* (*method_get_name)(void*);
    uint32_t (*method_get_param_count)(void*);
    void* (*method_get_param)(void*, uint32_t);
    char* (*type_get_name)(void*);
    void* (*string_new)(const char*);
    uint32_t (*image_get_class_count)(void*);
    void* (*image_get_class)(void*, uint32_t);
    bool (*method_is_static)(void*);  // optional
};

struct Il2CppModule {
    uintptr_t base = 0;
    uintptr_t text_start = 0;
    uintptr_t text_end = 0;
};

struct CensorshipInfo {
    void* klass = nullptr;
    void* load_version_method = nullptr;
    void* load_version_ptr = nullptr;
    void* art_field = nullptr;
    void* voice_field = nullptr;
    int art_offset = -1;
    int voice_offset = -1;
    void* voice_property = nullptr;
    void* voice_getter = nullptr;
    void* art_property = nullptr;
    std::string art_field_name;
    std::string voice_field_name;
};

namespace il2cpp {

bool load_api(void* lib_handle, Il2CppApi& out);
bool load_module_info(const char* soname, Il2CppModule& out);
bool api_ready(const Il2CppApi& api);
void* find_class(const Il2CppApi& api, const char* namespaze, const char* name);
void* find_method(void* klass, const Il2CppApi& api, const char* name, int argc);
void* method_pointer(const Il2CppApi& api, void* method_info, const Il2CppModule& module);
bool method_calls(const Il2CppModule& module, void* method_info, void* target, size_t scan_bytes = 0x800);
std::string type_name(const Il2CppApi& api, void* type);
std::string class_name(const Il2CppApi& api, void* klass);
void* enum_field_for_member(const Il2CppApi& api, void* klass, const char* member);
bool resolve_censorship(const Il2CppApi& api, const Il2CppModule& module, CensorshipInfo& out);

struct StringView {
    int32_t length = 0;
    const uint16_t* chars = nullptr;
};

StringView string_view(void* il2cpp_string);
std::string to_utf8(StringView view);
bool ends_with(StringView view, const char* suffix);

}  // namespace il2cpp
