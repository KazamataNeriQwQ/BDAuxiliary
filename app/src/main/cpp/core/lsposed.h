// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <cstdint>

// LSPosed Native Hook API (stable since LSPosed 1.0).
// Reference: https://github.com/LSPosed/LSPosed/wiki/Native-Hook
typedef int (*HookFunType)(void* func, void* replace, void** backup);
typedef int (*UnhookFunType)(void* func);

typedef void (*NativeOnModuleLoaded)(const char* name, void* handle);

typedef struct NativeAPIEntries {
    uint32_t version;
    HookFunType hook_func;
    UnhookFunType unhook_func;
} NativeAPIEntries;

typedef NativeOnModuleLoaded (*NativeInit)(const NativeAPIEntries* entries);
