// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

#include <cstring>

namespace {

// Mirrors BrownDustX.ContentVersions: AnimationReferenceAsset / SkeletonGraphic /
// SkeletonAnimation only. It deliberately does not patch SkeletonData.FindAnimation
// or SpineAnimationObject.HasAnimation.
struct SpineRuntime {
    int anim_ref_asset = -1;
    int anim_ref_name = -1;
    int anim_ref_animation = -1;
    int graphic_start = -1;
    int graphic_loop = -1;
    int graphic_skeleton = -1;
    int graphic_state = -1;
    int animation_state = -1;
    int animation_name = -1;
    int animation_loop = -1;
    int animation_skeleton = -1;
    int skeleton_data = -1;
    int animation_core_name = -1;
    int action_spine = -1;

    void* get_skeleton_data = nullptr;
    void* find_animation = nullptr;
    void* set_animation = nullptr;
    void* has_animation = nullptr;
    void* group_motion = nullptr;
};

SpineRuntime g_spine;
void* (*orig_anim_ref_init)(void*) = nullptr;
void (*orig_graphic_init)(void*, bool) = nullptr;
void (*orig_animation_init)(void*, bool, bool) = nullptr;
void* (*orig_group_motion)(void*, void*, void*) = nullptr;

int field_offset_in_hierarchy(const Il2CppApi& api, void* klass, const char* name) {
    while (klass) {
        void* field = api.class_get_field_from_name(klass, name);
        if (field) return static_cast<int>(api.field_get_offset(field));
        klass = api.class_get_parent(klass);
    }
    return -1;
}

int field_offset_of_type(const Il2CppApi& api, void* klass, const char* type_name) {
    if (!klass) return -1;
    void* iter = nullptr;
    while (void* field = api.class_get_fields(klass, &iter)) {
        std::string type = il2cpp::type_name(api, api.field_get_type(field));
        if (type.find(type_name) != std::string::npos) {
            return static_cast<int>(api.field_get_offset(field));
        }
    }
    return -1;
}

bool is_versioned_animation(const std::string& name) {
    return name.size() > 3 &&
           (name.compare(name.size() - 3, 3, "_v2") == 0 ||
            name.compare(name.size() - 3, 3, "_v3") == 0);
}

std::string unversioned_animation(const std::string& name) {
    return is_versioned_animation(name) ? name.substr(0, name.size() - 3) : std::string();
}

void* find_method_ptr_any(const char* ns, const char* cls, const char* name, int argc) {
    if (!g_ctx.il2cpp) return nullptr;
    void* klass = il2cpp::find_class(*g_ctx.il2cpp, ns, cls);
    if (!klass) klass = il2cpp::find_class(*g_ctx.il2cpp, "", cls);
    if (!klass) return nullptr;
    void* method = il2cpp::find_method(klass, *g_ctx.il2cpp, name, argc);
    return method ? il2cpp::method_pointer(*g_ctx.il2cpp, method, *g_ctx.module) : nullptr;
}

void* runtime_find_animation(void* data, void* name) {
    if (!data || !name || !g_spine.find_animation) return nullptr;
    using Fn = void* (*)(void*, void*);
    return reinterpret_cast<Fn>(g_spine.find_animation)(data, name);
}

void set_state_animation(void* state, void* animation, bool loop) {
    if (!state || !animation || !g_spine.set_animation) return;
    using Fn = void* (*)(void*, int, void*, bool);
    reinterpret_cast<Fn>(g_spine.set_animation)(state, 0, animation, loop);
}

void* animation_name_ptr(void* animation) {
    if (!animation || g_spine.animation_core_name < 0) return nullptr;
    return *reinterpret_cast<void**>(reinterpret_cast<char*>(animation) +
                                     g_spine.animation_core_name);
}

void* plain_animation_for(void* skeleton, void* versioned_name) {
    if (!skeleton || !versioned_name || g_spine.skeleton_data < 0) return nullptr;
    std::string name = il2cpp::to_utf8(il2cpp::string_view(versioned_name));
    if (!is_versioned_animation(name)) return nullptr;

    void* data = *reinterpret_cast<void**>(reinterpret_cast<char*>(skeleton) +
                                           g_spine.skeleton_data);
    if (!data || runtime_find_animation(data, versioned_name)) return nullptr;

    std::string plain = unversioned_animation(name);
    if (plain.empty()) return nullptr;
    void* plain_string = g_ctx.il2cpp->string_new(plain.c_str());
    void* animation = runtime_find_animation(data, plain_string);
    if (animation) {
        bd_log("spine fallback: %s -> %s", name.c_str(), plain.c_str());
    }
    return animation;
}

void hook_animation_reference_init(void* self) {
    if (!self || !g_cfg.spine_fallback.load()) {
        if (orig_anim_ref_init) orig_anim_ref_init(self);
        return;
    }
    char* base = reinterpret_cast<char*>(self);
    void* asset = g_spine.anim_ref_asset >= 0
            ? *reinterpret_cast<void**>(base + g_spine.anim_ref_asset) : nullptr;
    void* name = g_spine.anim_ref_name >= 0
            ? *reinterpret_cast<void**>(base + g_spine.anim_ref_name) : nullptr;
    if (asset && name && g_spine.get_skeleton_data && g_spine.find_animation) {
        std::string text = il2cpp::to_utf8(il2cpp::string_view(name));
        std::string plain = unversioned_animation(text);
        if (!plain.empty()) {
            using GetData = void* (*)(void*, bool);
            void* data = reinterpret_cast<GetData>(g_spine.get_skeleton_data)(asset, true);
            if (data && !runtime_find_animation(data, name)) {
                void* plain_string = g_ctx.il2cpp->string_new(plain.c_str());
                void* animation = runtime_find_animation(data, plain_string);
                if (animation && g_spine.anim_ref_animation >= 0) {
                    *reinterpret_cast<void**>(base + g_spine.anim_ref_animation) = animation;
                    bd_log("spine AnimationReferenceAsset fallback: %s -> %s",
                            text.c_str(), plain.c_str());
                    return;
                }
            }
        }
    }
    if (orig_anim_ref_init) orig_anim_ref_init(self);
}

void hook_skeleton_graphic_init(void* self, bool overwrite) {
    if (!self) {
        if (orig_graphic_init) orig_graphic_init(self, overwrite);
        return;
    }
    char* base = reinterpret_cast<char*>(self);
    void* had_skeleton = g_spine.graphic_skeleton >= 0
            ? *reinterpret_cast<void**>(base + g_spine.graphic_skeleton) : nullptr;
    if (orig_graphic_init) orig_graphic_init(self, overwrite);
    if (had_skeleton && !overwrite) return;

    void* skeleton = g_spine.graphic_skeleton >= 0
            ? *reinterpret_cast<void**>(base + g_spine.graphic_skeleton) : nullptr;
    void* name = g_spine.graphic_start >= 0
            ? *reinterpret_cast<void**>(base + g_spine.graphic_start) : nullptr;
    void* animation = plain_animation_for(skeleton, name);
    if (!animation) return;

    void* animation_name = animation_name_ptr(animation);
    if (animation_name) *reinterpret_cast<void**>(base + g_spine.graphic_start) = animation_name;
    bool loop = g_spine.graphic_loop >= 0 && *reinterpret_cast<bool*>(base + g_spine.graphic_loop);
    void* state = g_spine.graphic_state >= 0
            ? *reinterpret_cast<void**>(base + g_spine.graphic_state) : nullptr;
    set_state_animation(state, animation, loop);
}

void hook_skeleton_animation_init(void* self, bool overwrite, bool quiet) {
    if (!self) {
        if (orig_animation_init) orig_animation_init(self, overwrite, quiet);
        return;
    }
    char* base = reinterpret_cast<char*>(self);
    void* had_skeleton = g_spine.animation_skeleton >= 0
            ? *reinterpret_cast<void**>(base + g_spine.animation_skeleton) : nullptr;
    if (orig_animation_init) orig_animation_init(self, overwrite, quiet);
    if (had_skeleton && !overwrite) return;

    void* skeleton = g_spine.animation_skeleton >= 0
            ? *reinterpret_cast<void**>(base + g_spine.animation_skeleton) : nullptr;
    void* name = g_spine.animation_name >= 0
            ? *reinterpret_cast<void**>(base + g_spine.animation_name) : nullptr;
    void* animation = plain_animation_for(skeleton, name);
    if (!animation) return;

    void* animation_name = animation_name_ptr(animation);
    if (animation_name) *reinterpret_cast<void**>(base + g_spine.animation_name) = animation_name;
    bool loop = g_spine.animation_loop >= 0 &&
                *reinterpret_cast<bool*>(base + g_spine.animation_loop);
    void* state = g_spine.animation_state >= 0
            ? *reinterpret_cast<void**>(base + g_spine.animation_state) : nullptr;
    set_state_animation(state, animation, loop);
}

void* hook_group_motion(void* self, void* group, void* name) {
    void* result = orig_group_motion ? orig_group_motion(self, group, name) : nullptr;
    if (!result || !name || !g_cfg.spine_fallback.load() ||
        g_spine.action_spine < 0 || !g_spine.has_animation) {
        return result;
    }
    std::string versioned = il2cpp::to_utf8(il2cpp::string_view(result));
    std::string plain = unversioned_animation(versioned);
    if (plain.empty()) return result;

    void* spine = *reinterpret_cast<void**>(reinterpret_cast<char*>(self) +
                                            g_spine.action_spine);
    if (!spine) return result;

    using HasFn = bool (*)(void*, void*);
    if (reinterpret_cast<HasFn>(g_spine.has_animation)(spine, result)) {
        return result;
    }
    bd_log("spine group motion fallback: %s -> %s", versioned.c_str(), plain.c_str());
    return g_ctx.il2cpp->string_new(plain.c_str());
}

void resolve_spine_runtime() {
    if (!g_ctx.il2cpp || !g_ctx.module) return;
    const Il2CppApi& api = *g_ctx.il2cpp;

    void* anim_ref = il2cpp::find_class(api, "Spine.Unity", "AnimationReferenceAsset");
    if (!anim_ref) anim_ref = il2cpp::find_class(api, "", "AnimationReferenceAsset");
    void* graphic = il2cpp::find_class(api, "Spine.Unity", "SkeletonGraphic");
    if (!graphic) graphic = il2cpp::find_class(api, "", "SkeletonGraphic");
    void* animation = il2cpp::find_class(api, "Spine.Unity", "SkeletonAnimation");
    if (!animation) animation = il2cpp::find_class(api, "", "SkeletonAnimation");
    void* skeleton = il2cpp::find_class(api, "Spine", "Skeleton");
    if (!skeleton) skeleton = il2cpp::find_class(api, "", "Skeleton");
    void* core_animation = il2cpp::find_class(api, "Spine", "Animation");
    if (!core_animation) core_animation = il2cpp::find_class(api, "", "Animation");
    void* animation_state = il2cpp::find_class(api, "Spine", "AnimationState");
    if (!animation_state) animation_state = il2cpp::find_class(api, "", "AnimationState");

    if (anim_ref) {
        g_spine.anim_ref_asset = field_offset_in_hierarchy(api, anim_ref, "skeletonDataAsset");
        g_spine.anim_ref_name = field_offset_in_hierarchy(api, anim_ref, "animationName");
        g_spine.anim_ref_animation = field_offset_in_hierarchy(api, anim_ref, "animation");
    }
    if (graphic) {
        g_spine.graphic_start = field_offset_in_hierarchy(api, graphic, "startingAnimation");
        g_spine.graphic_loop = field_offset_in_hierarchy(api, graphic, "startingLoop");
        g_spine.graphic_skeleton = field_offset_in_hierarchy(api, graphic, "skeleton");
        g_spine.graphic_state = field_offset_in_hierarchy(api, graphic, "state");
    }
    if (animation) {
        g_spine.animation_name = field_offset_in_hierarchy(api, animation, "_animationName");
        g_spine.animation_loop = field_offset_in_hierarchy(api, animation, "loop");
        g_spine.animation_state = field_offset_in_hierarchy(api, animation, "state");
        g_spine.animation_skeleton = field_offset_in_hierarchy(api, animation, "skeleton");
    }
    if (skeleton) g_spine.skeleton_data = field_offset_in_hierarchy(api, skeleton, "data");
    if (core_animation) {
        g_spine.animation_core_name = field_offset_in_hierarchy(api, core_animation, "name");
    }

    g_spine.get_skeleton_data = find_method_ptr_any("Spine.Unity", "SkeletonDataAsset",
                                                    "GetSkeletonData", 1);
    g_spine.find_animation = find_method_ptr_any("Spine", "SkeletonData",
                                                 "FindAnimation", 1);
    g_spine.has_animation = find_method_ptr_any("", "SpineAnimationObject",
                                                "HasAnimation", 1);

    void* action = il2cpp::find_class(api, "", "SpineInteractionActionController");
    if (action) {
        g_spine.action_spine = field_offset_of_type(api, action, "SpineAnimationObject");
        void* iter = nullptr;
        void* fallback = nullptr;
        while (void* method = api.class_get_methods(action, &iter)) {
            if (api.method_get_param_count(method) != 2) continue;
            std::string ret = il2cpp::type_name(api, api.method_get_return_type(method));
            std::string second = il2cpp::type_name(api, api.method_get_param(method, 1));
            if (ret.find("String") == std::string::npos ||
                second.find("String") == std::string::npos) {
                continue;
            }
            std::string first = il2cpp::type_name(api, api.method_get_param(method, 0));
            void* ptr = il2cpp::method_pointer(api, method, *g_ctx.module);
            if (!ptr) continue;
            if (first.find("SpineInteractionGroupData") != std::string::npos) {
                g_spine.group_motion = ptr;
                break;
            }
            if (!fallback) fallback = ptr;
        }
        if (!g_spine.group_motion) g_spine.group_motion = fallback;
    }

    if (animation_state) {
        void* iter = nullptr;
        while (void* method = api.class_get_methods(animation_state, &iter)) {
            if (api.method_get_param_count(method) != 3) continue;
            if (strcmp(api.method_get_name(method), "SetAnimation") != 0) continue;
            std::string second = il2cpp::type_name(api, api.method_get_param(method, 1));
            if (second.find("Animation") != std::string::npos &&
                second.find("String") == std::string::npos) {
                g_spine.set_animation = il2cpp::method_pointer(api, method, *g_ctx.module);
                break;
            }
        }
    }
}

void install_spine_reference_hook() {
    bool anim_ref_ok = g_spine.anim_ref_asset >= 0 && g_spine.anim_ref_name >= 0 &&
                       g_spine.anim_ref_animation >= 0 && g_spine.get_skeleton_data &&
                       g_spine.find_animation;
    if (anim_ref_ok) {
        void* method = find_method_ptr_any("Spine.Unity", "AnimationReferenceAsset",
                                           "Initialize", 0);
        if (method) {
            hook_addr(H_SPINE_ANIM_REF, method,
                      reinterpret_cast<void*>(&hook_animation_reference_init),
                      reinterpret_cast<void**>(&orig_anim_ref_init));
            return;
        }
    }
    bd_log("hooks: AnimationReferenceAsset.Initialize not available");
    record_hook(H_SPINE_ANIM_REF, nullptr, -1);
}

void install_spine_graphic_hook() {
    bool ok = g_spine.graphic_start >= 0 && g_spine.graphic_loop >= 0 &&
              g_spine.graphic_skeleton >= 0 && g_spine.graphic_state >= 0 &&
              g_spine.find_animation && g_spine.set_animation;
    if (ok) {
        void* method = find_method_ptr_any("Spine.Unity", "SkeletonGraphic",
                                           "Initialize", 1);
        if (method) {
            hook_addr(H_SPINE_GRAPHIC, method,
                      reinterpret_cast<void*>(&hook_skeleton_graphic_init),
                      reinterpret_cast<void**>(&orig_graphic_init));
            return;
        }
    }
    bd_log("hooks: SkeletonGraphic.Initialize not available");
    record_hook(H_SPINE_GRAPHIC, nullptr, -1);
}

void install_spine_animation_hook() {
    bool ok = g_spine.animation_name >= 0 && g_spine.animation_loop >= 0 &&
              g_spine.animation_state >= 0 && g_spine.animation_skeleton >= 0 &&
              g_spine.find_animation && g_spine.set_animation;
    if (ok) {
        void* method = find_method_ptr_any("Spine.Unity", "SkeletonAnimation",
                                           "Initialize", 2);
        if (method) {
            hook_addr(H_SPINE_ANIMATION, method,
                      reinterpret_cast<void*>(&hook_skeleton_animation_init),
                      reinterpret_cast<void**>(&orig_animation_init));
            return;
        }
    }
    bd_log("hooks: SkeletonAnimation.Initialize not available");
    record_hook(H_SPINE_ANIMATION, nullptr, -1);
}

void install_spine_group_hook() {
    if (g_spine.action_spine >= 0 && g_spine.group_motion && g_spine.has_animation) {
        hook_addr(H_SPINE_GROUP, g_spine.group_motion,
                  reinterpret_cast<void*>(&hook_group_motion),
                  reinterpret_cast<void**>(&orig_group_motion));
        return;
    }
    bd_log("hooks: SpineInteractionActionController.GroupMotion not available");
    record_hook(H_SPINE_GROUP, nullptr, -1);
}

}  // namespace

void install_spine_fallbacks() {
    resolve_spine_runtime();
    install_spine_reference_hook();
    install_spine_graphic_hook();
    install_spine_animation_hook();
    install_spine_group_hook();
}
