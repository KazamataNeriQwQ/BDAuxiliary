// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.module;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;

import org.json.JSONObject;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.lang.reflect.Method;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;

import io.github.libxposed.api.XposedInterface;
import io.github.libxposed.api.XposedModule;
import io.github.libxposed.api.XposedModuleInterface;

import moe.browndust2.auxiliary.core.Constants;
import moe.browndust2.auxiliary.core.GameVersion;
import moe.browndust2.auxiliary.service.StatusClient;

public class ModuleMain extends XposedModule {
    private static final String TAG = "BDAux";
    private static final String TARGET_PACKAGE = Constants.GAME_PACKAGE;
    private static final String TARGET_PROCESS = Constants.GAME_PACKAGE;

    private static volatile boolean sNativeLoaded = false;
    private static volatile boolean sHookInstalled = false;
    private static volatile boolean sStatusServerStarted = false;

    @Override
    public void onModuleLoaded(XposedModuleInterface.ModuleLoadedParam param) {
        log(Log.INFO, TAG, "module loaded process=" + param.getProcessName()
                + " api=" + getApiVersion() + " framework=" + getFrameworkName());
    }

    @Override
    public void onPackageReady(XposedModuleInterface.PackageReadyParam param) {
        try {
            if (!TARGET_PACKAGE.equals(param.getPackageName())) return;
            String process = Build.VERSION.SDK_INT >= 28 ? android.app.Application.getProcessName() : null;
            if (process != null && !TARGET_PROCESS.equals(process)) {
                log(Log.INFO, TAG, "skip process " + process);
                return;
            }
            installActivityHook(param.getClassLoader());
        } catch (Throwable t) {
            log(Log.ERROR, TAG, "onPackageReady failed", t);
        }
    }

    private void installActivityHook(final ClassLoader cl) {
        if (sHookInstalled) return;
        try {
            Class<?> cls = Class.forName("com.unity3d.player.UnityPlayerActivity", false, cl);
            final Method onCreate = cls.getDeclaredMethod("onCreate", Bundle.class);
            onCreate.setAccessible(true);
            hook(onCreate)
                    .setId("bda_unity_oncreate")
                    .setExceptionMode(XposedInterface.ExceptionMode.DEFAULT)
                    .intercept(chain -> {
                        Activity activity = null;
                        try {
                            Object self = chain.getThisObject();
                            if (self instanceof Activity) {
                                activity = (Activity) self;
                                prepare(activity);
                            }
                        } catch (Throwable t) {
                            log(Log.ERROR, TAG, "prepare failed", t);
                        }
                        return chain.proceed();
                    });
            sHookInstalled = true;
            log(Log.INFO, TAG, "hooked UnityPlayerActivity.onCreate");
        } catch (Throwable t) {
            log(Log.ERROR, TAG, "installActivityHook failed", t);
        }
    }

    private void prepare(Activity activity) {
        try {
            ensureNativeLoaded(activity);
            SharedPreferences remote = null;
            try {
                remote = getRemotePreferences(Constants.CONFIG_PREFS);
            } catch (Throwable t) {
                log(Log.WARN, TAG, "remote prefs unavailable: " + t);
            }
            ConfigReader.Config cfg = ConfigReader.read(activity, remote);
            GameVersion version = GameVersion.installed(activity);
            int versionCode = (int) Math.max(version.code, 0);
            String versionName = version.name == null ? "" : version.name;
            File external = activity.getExternalFilesDir(null);
            Native.setup(activity.getFilesDir().getAbsolutePath(),
                    external != null ? external.getAbsolutePath() : "",
                    activity.getPackageName(), versionCode, versionName,
                    cfg.art, cfg.voice, cfg.stdMissing, cfg.r18Missing);
            startStatusServer(versionCode, versionName);
            log(Log.INFO, TAG, "setup ok: version=" + versionName + " (" + versionCode
                    + ") art=" + cfg.art + " voice=" + cfg.voice
                    + " std=" + cfg.stdMissing + " r18=" + cfg.r18Missing
                    + " source=" + cfg.source + " status=" + Native.status());
        } catch (Throwable t) {
            log(Log.ERROR, TAG, "prepare native failed", t);
        }
    }

    private void startStatusServer(final int versionCode, final String versionName) {
        if (sStatusServerStarted) return;
        sStatusServerStarted = true;
        Thread t = new Thread(() -> {
            ServerSocket server = null;
            try {
                server = new ServerSocket();
                server.setReuseAddress(true);
                server.bind(new InetSocketAddress(InetAddress.getByName("127.0.0.1"),
                        StatusClient.PORT), 8);
                while (true) {
                    Socket socket = server.accept();
                    try {
                        String status = Native.runtimeStatus();
                        JSONObject object = new JSONObject(status);
                        object.put("version_code", versionCode);
                        object.put("version_name", versionName);
                        OutputStream out = socket.getOutputStream();
                        out.write(object.toString().getBytes(StandardCharsets.UTF_8));
                        out.flush();
                    } catch (Throwable e) {
                        log(Log.WARN, TAG, "status server request failed: " + e);
                    } finally {
                        try {
                            socket.close();
                        } catch (Throwable ignored) {
                        }
                    }
                }
            } catch (Throwable e) {
                log(Log.ERROR, TAG, "status server failed", e);
            } finally {
                if (server != null) {
                    try {
                        server.close();
                    } catch (Throwable ignored) {
                    }
                }
            }
        }, "BDA-StatusServer");
        t.setDaemon(true);
        t.start();
    }

    private synchronized void ensureNativeLoaded(Context context) throws Throwable {
        if (sNativeLoaded) return;
        try {
            System.loadLibrary("bda");
            sNativeLoaded = true;
            log(Log.INFO, TAG, "System.loadLibrary(bda) ok");
            return;
        } catch (Throwable t) {
            log(Log.WARN, TAG, "loadLibrary failed: " + t);
        }
        File dir = new File(context.getCodeCacheDir(), "bda");
        if (!dir.exists() && !dir.mkdirs()) throw new RuntimeException("cannot create " + dir);
        File out = new File(dir, "libbda.so");
        try (InputStream in = getClass().getClassLoader()
                .getResourceAsStream("lib/arm64-v8a/libbda.so")) {
            if (in == null) throw new RuntimeException("libbda.so resource not found");
            try (FileOutputStream fos = new FileOutputStream(out)) {
                byte[] buf = new byte[64 * 1024];
                int n;
                while ((n = in.read(buf)) > 0) fos.write(buf, 0, n);
            }
        }
        out.setReadable(true, false);
        out.setExecutable(true, false);
        System.load(out.getAbsolutePath());
        sNativeLoaded = true;
        log(Log.INFO, TAG, "System.load(" + out + ") ok");
    }
}
