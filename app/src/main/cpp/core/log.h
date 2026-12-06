// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <cstdarg>

void bd_log_init(const char* path);
void bd_log_close();
void bd_log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
