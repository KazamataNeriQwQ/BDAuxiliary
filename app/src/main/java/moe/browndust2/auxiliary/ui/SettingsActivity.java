// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.ui;

import android.content.ComponentName;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.Window;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.LinearLayout;
import android.widget.RadioGroup;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import org.json.JSONObject;

import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

import io.github.libxposed.service.XposedService;
import io.github.libxposed.service.XposedServiceHelper;
import rikka.shizuku.Shizuku;

import moe.browndust2.auxiliary.R;
import moe.browndust2.auxiliary.core.Constants;
import moe.browndust2.auxiliary.core.GameVersion;
import moe.browndust2.auxiliary.data.HookReport;
import moe.browndust2.auxiliary.data.SettingsStore;
import moe.browndust2.auxiliary.data.StatusRepository;
import moe.browndust2.auxiliary.platform.LocaleHelper;
import moe.browndust2.auxiliary.platform.PrivilegeHelper;
import moe.browndust2.auxiliary.platform.WindowInsetsHelper;

public class SettingsActivity extends BaseActivity {
    private static final String LAUNCHER_COMPONENT = Constants.LAUNCHER_COMPONENT;
    private static final String[] LANGUAGE_CODES = Constants.LANGUAGE_CODES;
    private static final String RESTART_CMD = Constants.RESTART_CMD;

    private SettingsStore settings;
    private volatile SharedPreferences remotePrefs;
    private RadioGroup artGroup;
    private RadioGroup voiceGroup;
    private Spinner languageSpinner;
    private Switch switchFallback;
    private Switch switchHideIcon;
    private TextView gameVersionHeader;
    private TextView rvaStatusHeader;
    private LinearLayout privCard;
    private TextView privApp;
    private TextView privDetail;
    private TextView privBadge;
    private boolean binding = false;
    private boolean rvaPolling = false;
    private volatile boolean privilegeRefreshing = false;
    private StatusRepository statusRepository;
    private volatile boolean statusFetching = false;

    private final SharedPreferences.OnSharedPreferenceChangeListener statusListener =
            (prefs, key) -> runOnUiThread(this::updateRvaStatusFromPrefs);

    private final Shizuku.OnRequestPermissionResultListener permissionListener =
            (requestCode, grantResult) -> runOnUiThread(this::refreshPrivilege);
    private final Shizuku.OnBinderReceivedListener binderListener =
            () -> runOnUiThread(this::refreshPrivilege);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_settings);

        Window w = getWindow();
        w.setStatusBarColor(getColor(R.color.bg));
        w.setNavigationBarColor(getColor(R.color.bg));
        if (Build.VERSION.SDK_INT >= 23) {
            int flags = View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
            if (Build.VERSION.SDK_INT >= 26) flags |= View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
            w.getDecorView().setSystemUiVisibility(flags);
        }

        settings = new SettingsStore(this);
        statusRepository = new StatusRepository(this);
        statusRepository.prefs().registerOnSharedPreferenceChangeListener(statusListener);
        artGroup = findViewById(R.id.art_group);
        voiceGroup = findViewById(R.id.voice_group);
        languageSpinner = findViewById(R.id.language_spinner);
        switchFallback = findViewById(R.id.switch_fallback);
        switchHideIcon = findViewById(R.id.switch_hide_icon);
        gameVersionHeader = findViewById(R.id.game_version_header);
        rvaStatusHeader = findViewById(R.id.rva_status_header);
        privCard = findViewById(R.id.priv_card);
        privApp = findViewById(R.id.priv_app);
        privDetail = findViewById(R.id.priv_detail);
        privBadge = findViewById(R.id.priv_badge);

        PrivilegeHelper.init(this);
        boolean hideIcon = settings.hideIcon();
        switchHideIcon.setChecked(hideIcon);
        applyLauncherVisibility(!hideIcon);

        int art = settings.art();
        int voice = settings.voice();
        boolean uiFallback = settings.uiFallback();

        binding = true;
        ((android.widget.RadioButton) findViewById(
                art == 0 ? R.id.art_playstore : art == 1 ? R.id.art_onestore : R.id.art_r18))
                .setChecked(true);
        ((android.widget.RadioButton) findViewById(
                voice == 1 ? R.id.voice_r18 : R.id.voice_playstore)).setChecked(true);
        switchFallback.setChecked(uiFallback);
        ArrayAdapter<CharSequence> languages = ArrayAdapter.createFromResource(
                this, R.array.language_names, android.R.layout.simple_spinner_item);
        languages.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        languageSpinner.setAdapter(languages);
        String language = LocaleHelper.getLanguage(this);
        int languageIndex = 0;
        for (int i = 0; i < LANGUAGE_CODES.length; i++) {
            if (LANGUAGE_CODES[i].equals(language)) {
                languageIndex = i;
                break;
            }
        }
        languageSpinner.setSelection(languageIndex, false);
        binding = false;

        artGroup.setOnCheckedChangeListener((group, id) -> {
            if (binding) return;
            pushConfig();
        });
        voiceGroup.setOnCheckedChangeListener((group, id) -> {
            if (binding) return;
            pushConfig();
        });
        switchFallback.setOnCheckedChangeListener((button, checked) -> {
            if (!binding) pushConfig();
        });
        languageSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(AdapterView<?> parent, android.view.View view,
                                       int position, long id) {
                if (binding || position < 0 || position >= LANGUAGE_CODES.length) return;
                String selected = LANGUAGE_CODES[position];
                if (selected.equals(LocaleHelper.getLanguage(SettingsActivity.this))) return;
                LocaleHelper.setLanguage(SettingsActivity.this, selected);
                recreate();
            }

            @Override
            public void onNothingSelected(AdapterView<?> parent) {
            }
        });
        switchHideIcon.setOnCheckedChangeListener((button, checked) -> {
            if (binding) return;
            settings.setHideIcon(checked);
            applyLauncherVisibility(!checked);
            if (checked) {
                Toast.makeText(this, R.string.icon_hidden, Toast.LENGTH_LONG).show();
            }
        });

        showGameVersion();
        setRvaStatus(R.string.rva_status_checking, 0x33FFFFFF);
        rvaStatusHeader.postDelayed(this::refreshRvaStatus, 3000);
        privCard.setOnClickListener(v -> onAuthorize());
        WindowInsetsHelper.apply(findViewById(android.R.id.content));
        try {
            Shizuku.addRequestPermissionResultListener(permissionListener);
            Shizuku.addBinderReceivedListenerSticky(binderListener);
        } catch (Throwable ignored) {
        }

        try {
            XposedServiceHelper.registerListener(new XposedServiceHelper.OnServiceListener() {
                @Override
                public void onServiceBind(XposedService service) {
                    try {
                        remotePrefs = service.getRemotePreferences(Constants.CONFIG_PREFS);
                        showGameVersion();
                        refreshRvaStatus();
                        pushConfig();
                    } catch (Throwable t) {
                        android.util.Log.w("BDAux", "LSPosed service", t);
                    }
                }

                @Override
                public void onServiceDied(XposedService service) {
                    remotePrefs = null;
                }
            });
        } catch (Throwable t) {
            android.util.Log.w("BDAux", "LSPosed service helper", t);
        }

        findViewById(R.id.restart_and_open).setOnClickListener(v -> onRestartAndOpen());
        findViewById(R.id.open_about).setOnClickListener(v ->
                startActivity(new Intent(this, AboutActivity.class)));
    }

    @Override
    protected void onResume() {
        super.onResume();
        showGameVersion();
        refreshRvaStatus();
        refreshPrivilege();
    }

    @Override
    protected void onDestroy() {
        if (statusRepository != null) {
            statusRepository.prefs().unregisterOnSharedPreferenceChangeListener(statusListener);
        }
        try {
            Shizuku.removeRequestPermissionResultListener(permissionListener);
            Shizuku.removeBinderReceivedListener(binderListener);
        } catch (Throwable ignored) {
        }
        super.onDestroy();
    }

    private void onAuthorize() {
        new Thread(() -> {
            PrivilegeHelper.Status s = PrivilegeHelper.getStatus(this, false);
            if (s.granted) {
                runOnUiThread(() -> Toast.makeText(this, R.string.privilege_granted,
                        Toast.LENGTH_SHORT).show());
                return;
            }
            if (s.shizukuRunning) {
                runOnUiThread(() -> Toast.makeText(this, R.string.privilege_waiting,
                        Toast.LENGTH_LONG).show());
                PrivilegeHelper.requestShizuku();
                return;
            }
            runOnUiThread(() -> Toast.makeText(this, R.string.privilege_requesting,
                    Toast.LENGTH_SHORT).show());
            PrivilegeHelper.Result r = PrivilegeHelper.runRoot("id");
            PrivilegeHelper.invalidateRootCache();
            runOnUiThread(() -> {
                Toast.makeText(this,
                        r.ok() && r.output.contains("uid=0")
                                ? R.string.privilege_granted
                                : R.string.privilege_none,
                        Toast.LENGTH_LONG).show();
                refreshPrivilege();
            });
        }).start();
    }

    private void applyLauncherVisibility(boolean visible) {
        try {
            getPackageManager().setComponentEnabledSetting(
                    new ComponentName(this, LAUNCHER_COMPONENT),
                    visible ? PackageManager.COMPONENT_ENABLED_STATE_ENABLED
                            : PackageManager.COMPONENT_ENABLED_STATE_DISABLED,
                    PackageManager.DONT_KILL_APP);
        } catch (Throwable ignored) {
        }
    }

    private void refreshPrivilege() {
        if (privilegeRefreshing) return;
        privilegeRefreshing = true;
        privBadge.setText(R.string.priv_badge_checking);
        privApp.setText(R.string.privilege_checking);
        privDetail.setText(R.string.privilege_checking);
        applyPrivilegeColors(0xFFF2F3F5, 0xFF5F6368, 0xFF80868B);
        new Thread(() -> {
            try {
                if (!PrivilegeHelper.shizukuAvailable()
                        && PrivilegeHelper.shizukuExpected(this)) {
                    PrivilegeHelper.waitForShizuku(2500);
                }
                boolean szGranted = PrivilegeHelper.shizukuAvailable()
                        && PrivilegeHelper.shizukuGranted();
                PrivilegeHelper.Status s = PrivilegeHelper.getStatus(this, !szGranted);
                runOnUiThread(() -> {
                    bindPrivilege(s);
                    privilegeRefreshing = false;
                });
            } catch (Throwable t) {
                runOnUiThread(() -> privilegeRefreshing = false);
            }
        }).start();
    }

    private void bindPrivilege(PrivilegeHelper.Status s) {
        int bg;
        int title;
        int detail;
        switch (s.kind) {
            case PrivilegeHelper.KIND_SHIZUKU_ROOT:
            case PrivilegeHelper.KIND_ROOT:
                bg = 0xFFE8F5E9;
                title = 0xFF1B5E20;
                detail = 0xFF2E7D32;
                break;
            case PrivilegeHelper.KIND_SHIZUKU_ADB:
                bg = 0xFFE3F2FD;
                title = 0xFF0D47A1;
                detail = 0xFF1565C0;
                break;
            case PrivilegeHelper.KIND_SHIZUKU_NEEDS:
                bg = 0xFFFFF3E0;
                title = 0xFFE65100;
                detail = 0xFFEF6C00;
                break;
            default:
                bg = 0xFFFFEBEE;
                title = 0xFFB71C1C;
                detail = 0xFFC62828;
                break;
        }
        applyPrivilegeColors(bg, title, detail);

        if (s.kind == PrivilegeHelper.KIND_NONE) {
            privApp.setText(R.string.priv_none_app);
            privDetail.setText(R.string.priv_none_detail);
            privBadge.setText(R.string.priv_badge_none);
            return;
        }

        // Shizuku/SUI is running but this app has no permission yet.
        if (!s.granted) {
            privApp.setText(R.string.priv_needs_app);
            privDetail.setText(R.string.priv_needs_detail);
            privBadge.setText(R.string.priv_badge_needs);
            return;
        }

        privApp.setText(s.appName);
        String value = s.packageName == null
                ? "uid " + s.uid
                : getString(R.string.priv_detail_format, s.packageName, s.uid);
        if (s.mode != null) value += " · " + s.mode;
        privDetail.setText(value);
        privBadge.setText(s.granted ? R.string.priv_badge_granted : R.string.priv_badge_needs);
    }

    private void applyPrivilegeColors(int bg, int title, int detail) {
        GradientDrawable shape = new GradientDrawable();
        shape.setCornerRadius(dp(16));
        shape.setColor(bg);
        privCard.setBackground(shape);
        privApp.setTextColor(title);
        privBadge.setTextColor(title);
        privDetail.setTextColor(detail);
    }

    private int dp(int value) {
        return Math.round(getResources().getDisplayMetrics().density * value);
    }

    private void onRestartAndOpen() {
        new Thread(() -> {
            if (PrivilegeHelper.shizukuAvailable() && !PrivilegeHelper.shizukuGranted()
                    && !PrivilegeHelper.rootAvailable()) {
                PrivilegeHelper.requestShizuku();
                runOnUiThread(() -> Toast.makeText(this, R.string.privilege_waiting,
                        Toast.LENGTH_LONG).show());
                return;
            }
            PrivilegeHelper.Result r = PrivilegeHelper.run(RESTART_CMD);
            runOnUiThread(() -> {
                if (r.ok()) {
                    Toast.makeText(this, R.string.restart_done, Toast.LENGTH_LONG).show();
                } else if (r.code == -1) {
                    Toast.makeText(this, R.string.restart_need_privilege,
                            Toast.LENGTH_LONG).show();
                } else {
                    Toast.makeText(this, getString(R.string.restart_failed, r.output),
                            Toast.LENGTH_LONG).show();
                }
            });
        }).start();
    }

    private int selectedArt() {
        int id = artGroup.getCheckedRadioButtonId();
        if (id == R.id.art_playstore) return 0;
        if (id == R.id.art_onestore) return 1;
        return 2;
    }

    private int selectedVoice() {
        return voiceGroup.getCheckedRadioButtonId() == R.id.voice_r18 ? 1 : 0;
    }

    private void pushConfig() {
        if (binding) return;
        int art = selectedArt();
        int voice = selectedVoice();
        boolean uiFallback = switchFallback.isChecked();
        boolean stdMissing = voice == 1 && uiFallback;
        boolean r18Missing = voice == 0 && uiFallback;

        settings.save(art, voice, uiFallback);

        SharedPreferences rp = remotePrefs;
        if (rp != null) {
            try {
                rp.edit()
                        .putInt("art", art)
                        .putInt("voice", voice)
                        .putBoolean("std_missing", stdMissing)
                        .putBoolean("r18_missing", r18Missing)
                        .putBoolean("spine_fallback", true)
                        .commit();
            } catch (Throwable ignored) {
            }
        }

        try {
            JSONObject o = new JSONObject();
            o.put("art", art);
            o.put("voice", voice);
            o.put("std_missing", stdMissing);
            o.put("r18_missing", r18Missing);
            o.put("spine_fallback", true);
            if (remotePrefs == null) {
                writeConfigFile(o.toString());
            }
        } catch (Throwable t) {
            Toast.makeText(this, R.string.root_failed, Toast.LENGTH_LONG).show();
        }
    }

    private static final String[] SU_CANDIDATES = {
            "su", "/system/bin/su", "/system/xbin/su",
            "/data/adb/ksu/bin/su", "/data/adb/magisk/su"
    };

    private String findSu() {
        for (String candidate : SU_CANDIDATES) {
            try {
                Process p = Runtime.getRuntime().exec(new String[]{candidate, "-c", "id"});
                p.getOutputStream().close();
                java.io.BufferedReader r = new java.io.BufferedReader(
                        new java.io.InputStreamReader(p.getInputStream()));
                StringBuilder sb = new StringBuilder();
                String line;
                while ((line = r.readLine()) != null) sb.append(line);
                int code = p.waitFor();
                if (code == 0 && sb.indexOf("uid=0") >= 0) return candidate;
            } catch (Throwable ignored) {
            }
        }
        return null;
    }

    private void writeConfigFile(String json) {
        new Thread(() -> {
            int code = -1;
            String error = "";
            try {
                String su = findSu();
                if (su == null) {
                    throw new RuntimeException("su not available");
                }
                String cmd = "mkdir -p " + Constants.CONFIG_DIR
                        + " && cat > " + Constants.CONFIG_FILE
                        + " && OWNER=$(stat -c %u " + Constants.CONFIG_DIR + ")"
                        + " && chown $OWNER:$OWNER " + Constants.CONFIG_FILE
                        + " && chmod 644 " + Constants.CONFIG_FILE;
                Process p = Runtime.getRuntime().exec(new String[]{su, "-c", cmd});
                OutputStream os = p.getOutputStream();
                os.write(json.getBytes(StandardCharsets.UTF_8));
                os.close();
                code = p.waitFor();
            } catch (Throwable t) {
                error = String.valueOf(t);
            }
            final int result = code;
            final String err = error;
            if (result != 0) {
                runOnUiThread(() -> Toast.makeText(this,
                        getString(R.string.root_failed) + (err.isEmpty() ? "" : " (" + err + ")"),
                        Toast.LENGTH_LONG).show());
            }
        }).start();
    }

    private void refreshRvaStatus() {
        updateRvaStatusFromPrefs();
        if (!hasCompleteStatus()) {
            fetchStatusAsync();
        }
    }

    private void fetchStatusAsync() {
        if (statusFetching) return;
        statusFetching = true;
        new Thread(() -> {
            statusRepository.fetch();
            statusFetching = false;
            runOnUiThread(this::updateRvaStatusFromPrefs);
        }).start();
    }

    private boolean hasCompleteStatus() {
        return statusRepository != null
                && statusRepository.isComplete(installedGameVersionCode());
    }

    private void updateRvaStatusFromPrefs() {
        if (rvaStatusHeader == null || statusRepository == null) return;
        long installed = installedGameVersionCode();
        HookReport report = statusRepository.cachedReport();
        if (report == null || installed < 0
                || statusRepository.hookedVersionCode() != installed) {
            setRvaStatus(R.string.rva_status_not_started, 0x33FFFFFF);
            return;
        }
        if (!report.done) {
            setRvaStatus(R.string.rva_status_resolving, 0x33FFB300);
            startRvaPoll();
            return;
        }
        if (report.complete()) {
            setRvaStatus(R.string.rva_status_ok, 0x332ECC71);
        } else {
            setRvaStatus(R.string.rva_status_partial, 0x33E74C3C);
        }
    }

    private void startRvaPoll() {
        if (rvaPolling) return;
        rvaPolling = true;
        new Thread(() -> {
            for (int i = 0; i < 60; i++) {
                try {
                    Thread.sleep(1000);
                } catch (InterruptedException e) {
                    break;
                }
                if (hasCompleteStatus()) break;
                runOnUiThread(this::refreshRvaStatus);
            }
            rvaPolling = false;
        }).start();
    }

    private long installedGameVersionCode() {
        return GameVersion.installed(this).code;
    }

    private void setRvaStatus(int res, int color) {
        rvaStatusHeader.setText(res);
        GradientDrawable background = new GradientDrawable();
        background.setCornerRadius(dp(20));
        background.setColor(color);
        rvaStatusHeader.setBackground(background);
    }

    private void showGameVersion() {
        String name = null;
        long code = -1;
        SharedPreferences rp = remotePrefs;
        if (rp != null) {
            try {
                name = rp.getString("hooked_version_name", null);
                code = rp.getLong("hooked_version_code", -1);
            } catch (Throwable ignored) {
            }
        }
        if (name == null || name.isEmpty() || code < 0) {
            GameVersion version = GameVersion.installed(this);
            if (!version.installed()) {
                gameVersionHeader.setText(R.string.game_version_not_installed);
                return;
            }
            name = version.name;
        }
        gameVersionHeader.setText(getString(R.string.game_version_format, name));
    }
}
