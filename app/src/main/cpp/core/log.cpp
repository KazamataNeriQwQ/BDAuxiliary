// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#include "log.h"

#include <android/log.h>
#include <sys/stat.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>

namespace {
constexpr const char* kTag = "BDAux";
std::mutex g_mutex;
FILE* g_file = nullptr;
std::string g_path;

void ensure_dir(const char* path) {
    if (!path) return;
    std::string p(path);
    auto slash = p.find_last_of('/');
    if (slash == std::string::npos) return;
    p.resize(slash);
    // mkdir -p
    for (size_t i = 1; i <= p.size(); ++i) {
        if (i == p.size() || p[i] == '/') {
            std::string sub = p.substr(0, i);
            mkdir(sub.c_str(), 0770);
        }
    }
}
}  // namespace

void bd_log_init(const char* path) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) {
        fclose(g_file);
        g_file = nullptr;
    }
    g_path = path ? path : "";
    if (g_path.empty()) return;
    ensure_dir(g_path.c_str());
    g_file = fopen(g_path.c_str(), "a");
}

void bd_log_close() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) {
        fclose(g_file);
        g_file = nullptr;
    }
}

void bd_log(const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    __android_log_print(ANDROID_LOG_INFO, kTag, "%s", buf);

    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) {
        time_t now = time(nullptr);
        struct tm tmv;
        localtime_r(&now, &tmv);
        char ts[32];
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tmv);
        fprintf(g_file, "%s %s\n", ts, buf);
        fflush(g_file);
    }
}
