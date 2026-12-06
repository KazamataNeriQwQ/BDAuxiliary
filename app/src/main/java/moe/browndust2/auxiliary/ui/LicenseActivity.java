// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.ui;

import android.app.Activity;
import android.os.Bundle;
import android.view.Window;
import android.widget.TextView;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

import moe.browndust2.auxiliary.R;
import moe.browndust2.auxiliary.platform.WindowInsetsHelper;

public class LicenseActivity extends BaseActivity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_license);

        Window w = getWindow();
        w.setStatusBarColor(getColor(R.color.bg));
        w.setNavigationBarColor(getColor(R.color.bg));
        w.getDecorView().setSystemUiVisibility(android.view.View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
                | android.view.View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        WindowInsetsHelper.apply(findViewById(android.R.id.content));

        TextView text = findViewById(R.id.license_text);
        findViewById(R.id.license_back).setOnClickListener(v -> finish());

        new Thread(() -> {
            String content;
            try (InputStream in = getAssets().open("licenses/LICENSES.txt")) {
                ByteArrayOutputStream out = new ByteArrayOutputStream();
                byte[] buf = new byte[8192];
                int n;
                while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                content = out.toString(StandardCharsets.UTF_8.name());
            } catch (Throwable t) {
                content = getString(R.string.license_error) + "\n" + t;
            }
            final String value = content;
            runOnUiThread(() -> text.setText(value));
        }).start();
    }
}
