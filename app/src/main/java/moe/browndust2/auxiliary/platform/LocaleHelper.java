// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.platform;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Build;

import java.util.Locale;

/** Small per-app language override used by every activity. */
public final class LocaleHelper {
    private static final String PREFS = "bda_locale";
    private static final String KEY = "language";

    private LocaleHelper() {}

    public static String getLanguage(Context context) {
        return context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                .getString(KEY, "");
    }

    public static void setLanguage(Context context, String language) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                .edit().putString(KEY, language == null ? "" : language).apply();
    }

    public static Context wrap(Context base) {
        String language = getLanguage(base);
        if (language == null || language.isEmpty()) return base;

        Locale locale;
        if ("zh-CN".equals(language)) {
            locale = Locale.SIMPLIFIED_CHINESE;
        } else if ("zh-TW".equals(language)) {
            locale = Locale.TRADITIONAL_CHINESE;
        } else if ("pt-BR".equals(language)) {
            locale = new Locale("pt", "BR");
        } else {
            locale = new Locale(language);
        }
        Locale.setDefault(locale);

        Configuration config = new Configuration(base.getResources().getConfiguration());
        config.setLocale(locale);
        if (Build.VERSION.SDK_INT >= 17) {
            config.setLayoutDirection(locale);
        }
        return base.createConfigurationContext(config);
    }
}
