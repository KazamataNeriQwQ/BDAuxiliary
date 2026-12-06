// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.module;

/** JNI bridge for libbda.so. */
public final class Native {
    private Native() {}

    public static native void setup(String filesDir, String externalFilesDir, String packageName,
                                    int versionCode, String versionName, int art, int voice,
                                    boolean stdMissing, boolean r18Missing);

    public static native String status();
    public static native String runtimeStatus();
}
