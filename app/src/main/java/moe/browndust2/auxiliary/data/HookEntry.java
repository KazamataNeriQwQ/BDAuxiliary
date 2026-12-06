// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.data;

import org.json.JSONObject;

/** One resolved hook target reported by the game process. */
public final class HookEntry {
    public final String name;
    public final String className;
    public final String method;
    public final String rva;
    public final boolean installed;

    private HookEntry(String name, String className, String method, String rva,
                      boolean installed) {
        this.name = name;
        this.className = className;
        this.method = method;
        this.rva = rva;
        this.installed = installed;
    }

    public static HookEntry fromJson(JSONObject hook) {
        return new HookEntry(
                hook.optString("name", "?"),
                hook.optString("class", ""),
                hook.optString("method", ""),
                hook.optString("rva", "-"),
                hook.optBoolean("installed"));
    }

    /** Class-qualified label; a zero-width space after dots keeps long names readable. */
    public String label() {
        if (className.isEmpty() || method.isEmpty()) return name;
        return className.replace(".", ".\u200B") + ".\u200B" + method;
    }
}
