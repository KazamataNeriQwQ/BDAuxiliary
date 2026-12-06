// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

#pragma once

#include <atomic>

// Set by the LoadVersion hook; used by managed hooks for temporary field overrides.
extern std::atomic<void*> g_censorship_instance;
