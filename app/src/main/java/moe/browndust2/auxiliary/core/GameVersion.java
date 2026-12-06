// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.core;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.os.Build;

/** Installed game version, or an "unknown" value when the game is not installed. */
public final class GameVersion {
    public static final long UNKNOWN_CODE = -1;

    public final String name;
    public final long code;

    private GameVersion(String name, long code) {
        this.name = name;
        this.code = code;
    }

    public boolean installed() {
        return code >= 0;
    }

    public static GameVersion installed(Context context) {
        try {
            PackageInfo info = context.getPackageManager()
                    .getPackageInfo(Constants.GAME_PACKAGE, 0);
            long code = Build.VERSION.SDK_INT >= 28
                    ? info.getLongVersionCode() : info.versionCode;
            return new GameVersion(info.versionName, code);
        } catch (Throwable t) {
            return new GameVersion("", UNKNOWN_CODE);
        }
    }
}
