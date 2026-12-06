// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "runtime_state.h"

#include <fstream>

std::string runtime_status_json() {
    std::lock_guard<std::mutex> lock(g_status_mutex);
    std::string out = "{";
    out += "\"schema\":2";
    out += ",\"done\":";
    out += g_hooks_done.load() ? "true" : "false";

    int art = g_ctx.info ? g_ctx.info->art_offset : -1;
    int voice = g_ctx.info ? g_ctx.info->voice_offset : -1;
    out += ",\"art_offset\":\"";
    out += art < 0 ? "-" : hex_value(art);
    out += "\",\"voice_offset\":\"";
    out += voice < 0 ? "-" : hex_value(voice);
    out += "\",\"art_field\":\"";
    out += json_escape(g_ctx.info ? g_ctx.info->art_field_name.c_str() : "");
    out += "\",\"voice_field\":\"";
    out += json_escape(g_ctx.info ? g_ctx.info->voice_field_name.c_str() : "");
    out += "\"";

    uintptr_t instance = reinterpret_cast<uintptr_t>(g_censorship_instance.load());
    out += ",\"censorship_instance\":\"";
    out += instance ? hex_value(static_cast<long long>(instance)) : "-";
    out += "\",\"art_total\":\"";
    out += (instance && art > 0)
            ? hex_value(static_cast<long long>(instance + static_cast<uintptr_t>(art))) : "-";
    out += "\",\"voice_total\":\"";
    out += (instance && voice > 0)
            ? hex_value(static_cast<long long>(instance + static_cast<uintptr_t>(voice))) : "-";
    out += "\"";

    uintptr_t base = g_ctx.module ? g_ctx.module->base : 0;
    out += ",\"hooks\":[";
    for (int i = 0; i < H_COUNT; ++i) {
        const HookRecord& h = g_hooks[i];
        if (i) out += ',';
        out += "{\"name\":\"";
        out += json_escape(h.name);
        out += "\",\"class\":\"";
        out += json_escape(h.klass.c_str());
        out += "\",\"method\":\"";
        out += json_escape(h.method.c_str());
        out += "\",\"installed\":";
        out += h.rc == 0 ? "true" : "false";
        out += ",\"rc\":";
        out += std::to_string(h.rc);
        if (h.target && base) {
            out += ",\"rva\":\"";
            out += hex_value(static_cast<long long>(
                    reinterpret_cast<uintptr_t>(h.target) - base));
            out += "\"";
        }
        out += '}';
    }
    out += "]}";
    return out;
}

void write_runtime_status(const std::string& dir) {
    if (dir.empty()) return;
    std::string path = dir + "/bda_hook_status.json";
    std::ofstream out(path, std::ios::trunc);
    if (!out) {
        bd_log("hook status: cannot write %s", path.c_str());
        return;
    }
    out << runtime_status_json();
    out.flush();
    bd_log("hook status written: %s", path.c_str());
}
