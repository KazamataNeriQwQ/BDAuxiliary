// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.data;

import android.content.Context;
import android.content.SharedPreferences;

import moe.browndust2.auxiliary.core.Constants;

/** Typed view of the user configuration stored in the settings app. */
public final class SettingsStore {
    private final SharedPreferences prefs;

    public SettingsStore(Context context) {
        this.prefs = context.getSharedPreferences(
                Constants.CONFIG_PREFS, Context.MODE_PRIVATE);
    }

    public SharedPreferences prefs() {
        return prefs;
    }

    public int art() {
        return prefs.getInt("art", 2);
    }

    public int voice() {
        return prefs.getInt("voice", 0);
    }

    public boolean uiFallback() {
        return prefs.getBoolean("ui_fallback",
                prefs.getBoolean("ui_std", true) || prefs.getBoolean("ui_r18", true));
    }

    public boolean hideIcon() {
        return prefs.getBoolean("hide_icon", false);
    }

    public void setHideIcon(boolean hidden) {
        prefs.edit().putBoolean("hide_icon", hidden).apply();
    }

    public boolean stdMissing() {
        return voice() == 1 && uiFallback();
    }

    public boolean r18Missing() {
        return voice() == 0 && uiFallback();
    }

    public void save(int art, int voice, boolean uiFallback) {
        prefs.edit()
                .putInt("art", art)
                .putInt("voice", voice)
                .putBoolean("ui_fallback", uiFallback)
                .putBoolean("std_missing", voice == 1 && uiFallback)
                .putBoolean("r18_missing", voice == 0 && uiFallback)
                .apply();
    }
}
