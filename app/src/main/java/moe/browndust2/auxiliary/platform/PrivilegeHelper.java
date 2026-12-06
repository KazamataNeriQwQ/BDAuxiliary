// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.platform;

import android.content.Context;
import android.content.pm.PackageManager;
import android.util.Log;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.lang.reflect.Method;
import java.util.concurrent.TimeUnit;

import rikka.shizuku.Shizuku;
import rikka.sui.Sui;

import moe.browndust2.auxiliary.R;

/** Shizuku / root command execution and status reporting for restarting the game. */
public final class PrivilegeHelper {
    private static final String TAG = "BDAux";
    public static final int REQUEST_CODE = 0x4244;
    private static final String SHIZUKU_PACKAGE = "moe.shizuku.privileged.api";

    public static final int KIND_NONE = 0;
    public static final int KIND_SHIZUKU_ADB = 1;
    public static final int KIND_SHIZUKU_ROOT = 2;
    public static final int KIND_ROOT = 3;
    public static final int KIND_SHIZUKU_NEEDS = 4;

    private static final String[][] ROOT_MANAGERS = {
            {"com.rifsxd.ksunext", "KernelSU Next"},
            {"me.weishu.kernelsu", "KernelSU"},
            {"com.topjohnwu.magisk", "Magisk"},
            {"io.github.vvb2060.magisk", "Magisk Alpha"},
            {"me.bmax.apatch", "APatch"}
    };

    private static final String[] SU_CANDIDATES = {
            "su", "/system/bin/su", "/system/xbin/su",
            "/data/adb/ksu/bin/su", "/data/adb/magisk/su"
    };

    private static volatile boolean sInit = false;
    private static volatile long sRootCheckedAt = 0;
    private static volatile boolean sRootOk = false;

    private PrivilegeHelper() {}

    public static synchronized void init(Context context) {
        if (sInit) return;
        try {
            boolean sui = Sui.init(context.getPackageName());
            Log.i(TAG, "Sui.init=" + sui);
        } catch (Throwable t) {
            Log.w(TAG, "Sui.init failed: " + t);
        }
        sInit = true;
    }

    public static boolean shizukuAvailable() {
        try {
            return Shizuku.pingBinder();
        } catch (Throwable t) {
            return false;
        }
    }

    public static boolean shizukuExpected(Context context) {
        return isSui() || isPackageInstalled(context, SHIZUKU_PACKAGE);
    }

    /** Wait briefly for the Shizuku/SUI binder during first app startup. */
    public static boolean waitForShizuku(long timeoutMs) {
        long end = System.currentTimeMillis() + timeoutMs;
        do {
            if (shizukuAvailable()) return true;
            try {
                Thread.sleep(100);
            } catch (InterruptedException e) {
                return shizukuAvailable();
            }
        } while (System.currentTimeMillis() < end);
        return shizukuAvailable();
    }

    public static boolean shizukuGranted() {
        try {
            return Shizuku.checkSelfPermission() == PackageManager.PERMISSION_GRANTED;
        } catch (Throwable t) {
            return false;
        }
    }

    public static int shizukuUid() {
        try {
            return Shizuku.getUid();
        } catch (Throwable t) {
            return -1;
        }
    }

    public static void requestShizuku() {
        try {
            Shizuku.requestPermission(REQUEST_CODE);
        } catch (Throwable t) {
            Log.w(TAG, "requestPermission failed: " + t);
        }
    }

    public static void invalidateRootCache() {
        sRootCheckedAt = 0;
    }

    /** Whether a working su binary is available. Cached briefly to avoid repeated prompts. */
    public static boolean rootAvailable() {
        long now = System.currentTimeMillis();
        if (sRootCheckedAt != 0 && now - sRootCheckedAt < 15000) {
            return sRootOk;
        }
        boolean ok = false;
        for (String su : SU_CANDIDATES) {
            try {
                Process p = new ProcessBuilder(su, "-c", "id")
                        .redirectErrorStream(true)
                        .start();
                if (!p.waitFor(3, TimeUnit.SECONDS)) {
                    p.destroy();
                    continue;
                }
                if (p.exitValue() == 0) {
                    BufferedReader r = new BufferedReader(new InputStreamReader(p.getInputStream()));
                    StringBuilder sb = new StringBuilder();
                    String line;
                    while ((line = r.readLine()) != null) sb.append(line);
                    if (sb.indexOf("uid=0") >= 0) {
                        ok = true;
                        break;
                    }
                }
            } catch (Throwable ignored) {
            }
        }
        sRootOk = ok;
        sRootCheckedAt = now;
        return ok;
    }

    public static Status getStatus(Context context) {
        return getStatus(context, true);
    }

    public static Status getStatus(Context context, boolean checkRoot) {
        boolean sz = shizukuAvailable();
        boolean granted = sz && shizukuGranted();
        int uid = sz ? shizukuUid() : -1;
        boolean root = checkRoot && rootAvailable();
        String[] manager = findRootManager(context);
        String rootName = manager[1];
        String rootPackage = manager[0];

        boolean sui = isSui();
        String szName;
        String szPackage;
        if (sui) {
            szName = "SUI";
            szPackage = null;
        } else if (isPackageInstalled(context, SHIZUKU_PACKAGE)) {
            szName = "Shizuku";
            szPackage = SHIZUKU_PACKAGE;
        } else {
            szName = "Shizuku API";
            szPackage = null;
        }

        if (granted) {
            String mode = uid == 0 ? "root" : uid == 2000 ? "ADB" : ("uid " + uid);
            int kind = uid == 0 ? KIND_SHIZUKU_ROOT : KIND_SHIZUKU_ADB;
            return new Status(kind, true, true, uid, szName, szPackage, mode,
                    root, rootName, rootPackage);
        }
        if (root) {
            return new Status(KIND_ROOT, false, true, 0, rootName, rootPackage, "root",
                    true, rootName, rootPackage);
        }
        if (sz) {
            String mode = uid == 0 ? "root" : uid == 2000 ? "ADB" : ("uid " + uid);
            return new Status(KIND_SHIZUKU_NEEDS, true, false, uid, szName, szPackage,
                    mode, false, rootName, rootPackage);
        }
        return new Status(KIND_NONE, false, false, -1, null, null, null,
                false, rootName, rootPackage);
    }

    private static boolean isSui() {
        try {
            return Sui.isSui();
        } catch (Throwable t) {
            return false;
        }
    }

    private static boolean isPackageInstalled(Context context, String packageName) {
        if (context == null) return false;
        try {
            context.getPackageManager().getPackageInfo(packageName, 0);
            return true;
        } catch (Throwable t) {
            return false;
        }
    }

    private static String[] findRootManager(Context context) {
        if (context != null) {
            PackageManager pm = context.getPackageManager();
            for (String[] manager : ROOT_MANAGERS) {
                try {
                    pm.getPackageInfo(manager[0], 0);
                    return manager;
                } catch (Throwable ignored) {
                }
            }
        }
        return new String[]{"su", "Root"};
    }

    public static String describe(Context context) {
        Status s = getStatus(context, true);
        StringBuilder sb = new StringBuilder();

        String shizukuState;
        if (!s.shizukuRunning) {
            shizukuState = context.getString(R.string.priv_not_running);
        } else {
            String mode = s.uid == 0 ? context.getString(R.string.priv_mode_root)
                    : s.uid == 2000 ? context.getString(R.string.priv_mode_adb)
                    : "uid " + s.uid;
            shizukuState = "Shizuku · " + mode + " · " + (s.granted
                    ? context.getString(R.string.priv_granted_short)
                    : context.getString(R.string.priv_need_permission));
        }
        sb.append(context.getString(R.string.priv_line_shizuku, shizukuState));

        String rootState = s.rootAvailable
                ? s.rootManagerName + " · " + context.getString(R.string.priv_available)
                : context.getString(R.string.priv_unavailable);
        sb.append('\n').append(context.getString(R.string.priv_line_root, rootState));

        String effective;
        if (s.granted) {
            String mode = s.uid == 0 ? context.getString(R.string.priv_mode_root)
                    : s.uid == 2000 ? context.getString(R.string.priv_mode_adb)
                    : "uid " + s.uid;
            effective = "Shizuku · " + mode;
        } else if (s.rootAvailable) {
            effective = s.rootManagerName + " · " + context.getString(R.string.priv_tag_root);
        } else {
            effective = context.getString(R.string.priv_effective_none);
        }
        sb.append('\n').append(context.getString(R.string.priv_line_effective, effective));
        return sb.toString();
    }

    public static Result run(String command) {
        if (shizukuAvailable() && shizukuGranted()) {
            Result r = runShizuku(command);
            if (r.code != -2) return r;
        }
        return runRoot(command);
    }

    public static Result runRoot(String command) {
        for (String su : SU_CANDIDATES) {
            try {
                Process p = new ProcessBuilder(su, "-c", command)
                        .redirectErrorStream(true)
                        .start();
                return read(p, "root:" + su);
            } catch (Throwable ignored) {
            }
        }
        return new Result(-1, "no Shizuku permission and no working su", "none");
    }

    private static Result runShizuku(String command) {
        try {
            Method m = Shizuku.class.getDeclaredMethod("newProcess",
                    String[].class, String[].class, String.class);
            m.setAccessible(true);
            Process p = (Process) m.invoke(null,
                    new String[]{"sh", "-c", command}, null, null);
            if (p == null) return new Result(-2, "Shizuku.newProcess returned null", "shizuku");
            return read(p, "shizuku");
        } catch (Throwable t) {
            Log.w(TAG, "Shizuku run failed: " + t);
            return new Result(-2, String.valueOf(t), "shizuku");
        }
    }

    private static Result read(Process p, String source) {
        StringBuilder out = new StringBuilder();
        try {
            BufferedReader r = new BufferedReader(new InputStreamReader(p.getInputStream()));
            String line;
            while ((line = r.readLine()) != null) {
                out.append(line).append('\n');
                if (out.length() > 8192) break;
            }
            boolean finished = p.waitFor(15, TimeUnit.SECONDS);
            int code = finished ? p.exitValue() : -3;
            return new Result(code, out.toString().trim(), source);
        } catch (Throwable t) {
            try {
                p.destroy();
            } catch (Throwable ignored) {
            }
            return new Result(-1, String.valueOf(t), source);
        }
    }

    public static final class Status {
        public final int kind;
        public final boolean shizukuRunning;
        public final boolean granted;
        public final int uid;
        public final String appName;
        public final String packageName;
        public final String mode;
        public final boolean rootAvailable;
        public final String rootManagerName;
        public final String rootManagerPackage;

        Status(int kind, boolean shizukuRunning, boolean granted, int uid,
               String appName, String packageName, String mode,
               boolean rootAvailable, String rootManagerName, String rootManagerPackage) {
            this.kind = kind;
            this.shizukuRunning = shizukuRunning;
            this.granted = granted;
            this.uid = uid;
            this.appName = appName;
            this.packageName = packageName;
            this.mode = mode;
            this.rootAvailable = rootAvailable;
            this.rootManagerName = rootManagerName;
            this.rootManagerPackage = rootManagerPackage;
        }
    }

    public static final class Result {
        public final int code;
        public final String output;
        public final String source;

        Result(int code, String output, String source) {
            this.code = code;
            this.output = output;
            this.source = source;
        }

        public boolean ok() {
            return code == 0;
        }
    }
}
