// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.module;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.util.Log;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;

import moe.browndust2.auxiliary.core.Constants;

/** Reads the settings written by BDAuxiliary's settings page. */
final class ConfigReader {
    private static final String TAG = "BDAux";
    private static final Uri URI = Uri.parse("content://" + Constants.CONFIG_AUTHORITY + "/config");
    private static final String FILE = "bda_config.json";

    static final class Config {
        int art = 2;          // 0 Play Store, 1 ONEstore, 2 R18
        int voice = 0;        // 0 Play Store, 1 R18
        boolean stdMissing = true;
        boolean r18Missing = true;
        String source = "default";
    }

    private ConfigReader() {}

    static Config read(Context context, SharedPreferences remote) {
        // The provider reads the settings app's own preferences and is writable by the UI
        // without relying on LSPosed remote-preferences write access.
        Config cfg = readProvider(context);
        if (cfg != null) {
            cfg.source = "provider";
        } else {
            cfg = readRemote(remote);
            if (cfg != null) {
                cfg.source = "remote";
            } else {
                cfg = readFile(context);
                if (cfg != null) {
                    cfg.source = "file";
                } else {
                    cfg = new Config();
                    Log.w(TAG, "config not found, using defaults: art=2 voice=0");
                }
            }
        }
        // Only the fallback for the selected voice version is meaningful.
        if (cfg.voice == 1) {
            cfg.r18Missing = false;
        } else {
            cfg.stdMissing = false;
        }
        return cfg;
    }

    private static Config readRemote(SharedPreferences remote) {
        if (remote == null) return null;
        try {
            if (!remote.contains("art") && !remote.contains("voice")) return null;
            Config cfg = new Config();
            cfg.art = remote.getInt("art", 2);
            cfg.voice = remote.getInt("voice", 0);
            cfg.stdMissing = remote.getBoolean("std_missing", true);
            cfg.r18Missing = remote.getBoolean("r18_missing", true);
            Log.i(TAG, "config via remote prefs: art=" + cfg.art + " voice=" + cfg.voice
                    + " std=" + cfg.stdMissing + " r18=" + cfg.r18Missing);
            return cfg;
        } catch (Throwable t) {
            Log.w(TAG, "remote prefs unavailable: " + t);
            return null;
        }
    }

    private static Config readProvider(Context context) {
        try (Cursor c = context.getContentResolver().query(URI, null, null, null, null)) {
            if (c == null || !c.moveToFirst()) return null;
            Config cfg = new Config();
            cfg.art = c.getInt(c.getColumnIndexOrThrow("art"));
            cfg.voice = c.getInt(c.getColumnIndexOrThrow("voice"));
            cfg.stdMissing = c.getInt(c.getColumnIndexOrThrow("std_missing")) != 0;
            cfg.r18Missing = c.getInt(c.getColumnIndexOrThrow("r18_missing")) != 0;
            Log.i(TAG, "config via provider: art=" + cfg.art + " voice=" + cfg.voice
                    + " std=" + cfg.stdMissing + " r18=" + cfg.r18Missing);
            return cfg;
        } catch (Throwable t) {
            Log.w(TAG, "provider config unavailable: " + t);
            return null;
        }
    }

    private static Config readFile(Context context) {
        File f = new File(context.getFilesDir(), FILE);
        if (!f.isFile()) return null;
        try (FileInputStream in = new FileInputStream(f)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            JSONObject o = new JSONObject(new String(out.toByteArray(), "UTF-8"));
            Config cfg = new Config();
            cfg.art = o.optInt("art", 2);
            cfg.voice = o.optInt("voice", 0);
            cfg.stdMissing = o.optBoolean("std_missing", true);
            cfg.r18Missing = o.optBoolean("r18_missing", true);
            Log.i(TAG, "config via file: art=" + cfg.art + " voice=" + cfg.voice
                    + " std=" + cfg.stdMissing + " r18=" + cfg.r18Missing);
            return cfg;
        } catch (Throwable t) {
            Log.w(TAG, "file config unavailable: " + t);
            return null;
        }
    }
}
