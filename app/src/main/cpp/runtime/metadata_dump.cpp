// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include <cstdio>
#include <string>

#include "il2cpp_resolver.h"
#include "log.h"
#include "runtime.h"

namespace {

void dump_class(FILE* f, const Il2CppApi& api, const Il2CppModule& module,
                const char* namespaze, const char* name) {
    void* klass = il2cpp::find_class(api, namespaze, name);
    if (!klass) {
        fprintf(f, "\n[class] %s.%s : NOT FOUND\n", namespaze ? namespaze : "", name);
        return;
    }
    fprintf(f, "\n[class] %s\n", il2cpp::class_name(api, klass).c_str());

    int fields = 0;
    void* fiter = nullptr;
    while (void* field = api.class_get_fields(klass, &fiter)) {
        void* type = api.field_get_type(field);
        void* type_class = api.class_from_type(type);
        fprintf(f, "  field %s type=%s offset=0x%zx\n",
                api.field_get_name(field),
                type_class ? il2cpp::class_name(api, type_class).c_str() : "?",
                api.field_get_offset(field));
        if (++fields >= 120) break;
    }

    int methods = 0;
    void* miter = nullptr;
    while (void* method = api.class_get_methods(klass, &miter)) {
        void* ptr = il2cpp::method_pointer(api, method, module);
        uintptr_t rva = ptr ? reinterpret_cast<uintptr_t>(ptr) - module.base : 0;
        fprintf(f, "  method %s argc=%u ptr=%p rva=0x%llx\n",
                api.method_get_name(method), api.method_get_param_count(method), ptr,
                static_cast<unsigned long long>(rva));
        if (++methods >= 400) break;
    }
}

void dump_metadata_to(const Il2CppApi& api, const Il2CppModule& module,
                      const CensorshipInfo& info, const std::string& path,
                      const std::string& version) {
    FILE* f = fopen(path.c_str(), "w");
    if (!f) {
        bd_log("metadata dump: cannot open %s", path.c_str());
        return;
    }
    fprintf(f, "BDAuxiliary metadata snapshot\n");
    fprintf(f, "game version: %s\n", version.c_str());
    fprintf(f, "libil2cpp base: %p text: %p..%p\n",
            reinterpret_cast<void*>(module.base),
            reinterpret_cast<void*>(module.text_start),
            reinterpret_cast<void*>(module.text_end));
    fprintf(f, "CensorshipManager: art_offset=0x%x voice_offset=0x%x loadVersion=%p rva=0x%llx\n",
            info.art_offset, info.voice_offset, info.load_version_ptr,
            static_cast<unsigned long long>(
                reinterpret_cast<uintptr_t>(info.load_version_ptr) - module.base));

    dump_class(f, api, module, "", "CensorshipManager");
    dump_class(f, api, module, "", "SoundManager");
    dump_class(f, api, module, "Spine", "SkeletonData");
    dump_class(f, api, module, "", "SpineAnimationObject");
    dump_class(f, api, module, "", "SpineInteractionUI_VoiceSetting");
    dump_class(f, api, module, "FMOD.Studio", "System");
    dump_class(f, api, module, "FMOD.Studio", "Bank");

    fclose(f);
    bd_log("metadata snapshot written: %s", path.c_str());
}

}  // namespace

void dump_metadata(const Il2CppApi& api, const Il2CppModule& module,
                   const CensorshipInfo& info, const std::string& files_dir,
                   const std::string& external_dir, const std::string& version) {
    if (!files_dir.empty()) {
        dump_metadata_to(api, module, info,
                         files_dir + "/bda_metadata_" + version + ".txt", version);
    }
    if (!external_dir.empty()) {
        dump_metadata_to(api, module, info,
                         external_dir + "/bda_metadata_" + version + ".txt", version);
    }
}
