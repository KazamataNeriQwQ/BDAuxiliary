// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.service;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;

import moe.browndust2.auxiliary.core.Constants;

/**
 * Reads the runtime RVA report from the module process over a loopback socket.
 * The module process serves the latest report; the settings app caches it locally.
 */
public final class StatusClient {
    public static final String PREFS = Constants.STATUS_PREFS;
    public static final int PORT = Constants.STATUS_PORT;
    public static final int STATUS_SCHEMA = Constants.STATUS_SCHEMA;
    private static final String HOST = "127.0.0.1";

    private StatusClient() {}

    public static String fetch() throws IOException {
        Socket socket = new Socket();
        try {
            socket.connect(new InetSocketAddress(InetAddress.getByName(HOST), PORT), 800);
            socket.setSoTimeout(1500);
            InputStream in = socket.getInputStream();
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n);
            return out.toString(StandardCharsets.UTF_8.name());
        } finally {
            try {
                socket.close();
            } catch (Throwable ignored) {
            }
        }
    }

    public static boolean fetchAndStore(Context context) {
        try {
            String json = fetch();
            if (json == null || json.isEmpty()) return false;
            JSONObject object = new JSONObject(json);
            SharedPreferences prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
            prefs.edit()
                    .putString("runtime_status", json)
                    .putLong("hooked_version_code", object.optLong("version_code", -1))
                    .putString("hooked_version_name", object.optString("version_name", ""))
                    .putInt("runtime_schema", object.optInt("schema", 0))
                    .putLong("updated_at", System.currentTimeMillis())
                    .apply();
            return true;
        } catch (Throwable t) {
            return false;
        }
    }
}
