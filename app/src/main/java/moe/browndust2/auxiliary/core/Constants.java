// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.core;

/** Shared identifiers and paths used by both the settings app and the Xposed module. */
public final class Constants {
    public static final String GAME_PACKAGE = "com.neowizgames.game.browndust2";
    public static final String GAME_ACTIVITY =
            GAME_PACKAGE + "/com.unity3d.player.UnityPlayerActivity";

    public static final String CONFIG_PREFS = "bda_config";
    public static final String STATUS_PREFS = "bda_status";
    public static final String CONFIG_AUTHORITY = "moe.browndust2.auxiliary.config";

    public static final String CONFIG_DIR = "/data/user/0/" + GAME_PACKAGE + "/files";
    public static final String CONFIG_FILE = CONFIG_DIR + "/bda_config.json";

    public static final String LAUNCHER_COMPONENT = "moe.browndust2.auxiliary.Launcher";
    public static final String RESTART_CMD =
            "am force-stop " + GAME_PACKAGE + "; am start -n " + GAME_ACTIVITY;

    public static final int STATUS_PORT = 39765;
    public static final int STATUS_SCHEMA = 2;

    public static final String[] LANGUAGE_CODES = {
            "", "en", "zh-CN", "zh-TW", "ja", "ko", "de", "fr", "es", "pt-BR",
            "ru", "it", "tr", "th", "vi", "id"
    };

    private Constants() {}
}
