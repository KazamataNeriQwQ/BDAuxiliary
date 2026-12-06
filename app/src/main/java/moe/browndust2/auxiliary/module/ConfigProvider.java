// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.module;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;

import moe.browndust2.auxiliary.core.Constants;

/**
 * Read-only provider used by the module inside the game process.
 *
 * The settings Activity writes the same SharedPreferences file; the provider exposes the
 * effective configuration without requiring root or a LSPosed service.
 */
public class ConfigProvider extends ContentProvider {
    public static final String AUTHORITY = Constants.CONFIG_AUTHORITY;
    public static final Uri CONTENT_URI = Uri.parse("content://" + AUTHORITY + "/config");
    public static final String PREFS = Constants.CONFIG_PREFS;

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs,
                        String sortOrder) {
        SharedPreferences p = getContext().getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        MatrixCursor cursor = new MatrixCursor(new String[]{
                "art", "voice", "std_missing", "r18_missing", "spine_fallback"
        });
        cursor.addRow(new Object[]{
                p.getInt("art", 2),
                p.getInt("voice", 0),
                p.getBoolean("std_missing", true) ? 1 : 0,
                p.getBoolean("r18_missing", true) ? 1 : 0,
                1
        });
        return cursor;
    }

    @Override
    public String getType(Uri uri) {
        return "vnd.android.cursor.item/vnd.moe.browndust2.auxiliary.config";
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        throw new UnsupportedOperationException("read-only");
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        throw new UnsupportedOperationException("read-only");
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        throw new UnsupportedOperationException("read-only");
    }
}
