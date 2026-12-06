// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.data;

import android.content.Context;
import android.content.SharedPreferences;

import moe.browndust2.auxiliary.core.Constants;
import moe.browndust2.auxiliary.service.StatusClient;

/**
 * Single entry point for the status cache written by the module and fetched over
 * the loopback socket. Keeps feature code away from raw preference keys.
 */
public final class StatusRepository {
    private final Context context;
    private final SharedPreferences prefs;

    public StatusRepository(Context context) {
        this.context = context.getApplicationContext();
        this.prefs = this.context.getSharedPreferences(
                Constants.STATUS_PREFS, Context.MODE_PRIVATE);
    }

    public SharedPreferences prefs() {
        return prefs;
    }

    public boolean fetch() {
        return StatusClient.fetchAndStore(context);
    }

    public String cachedJson() {
        if (prefs.getInt("runtime_schema", 0) != Constants.STATUS_SCHEMA) return null;
        String json = prefs.getString("runtime_status", null);
        return json == null || json.isEmpty() ? null : json;
    }

    public HookReport cachedReport() {
        String json = cachedJson();
        if (json == null) return null;
        try {
            return HookReport.fromJson(json);
        } catch (Throwable t) {
            return null;
        }
    }

    public long hookedVersionCode() {
        return prefs.getLong("hooked_version_code", -1);
    }

    public String hookedVersionName() {
        return prefs.getString("hooked_version_name", "");
    }

    /** Cache belongs to the given installed game version. */
    public boolean matchesVersion(long installedVersionCode) {
        return cachedJson() != null && hookedVersionCode() == installedVersionCode;
    }

    public boolean isComplete(long installedVersionCode) {
        HookReport report = cachedReport();
        return report != null && report.complete()
                && hookedVersionCode() == installedVersionCode;
    }
}
