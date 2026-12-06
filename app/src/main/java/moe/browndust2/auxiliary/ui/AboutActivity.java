// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.ui;

import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.widget.LinearLayout;
import android.widget.TextView;

import moe.browndust2.auxiliary.R;
import moe.browndust2.auxiliary.data.HookEntry;
import moe.browndust2.auxiliary.data.HookReport;
import moe.browndust2.auxiliary.data.StatusRepository;
import moe.browndust2.auxiliary.platform.WindowInsetsHelper;

public class AboutActivity extends BaseActivity {
    private LinearLayout resolverCard;
    private TextView resolverState;
    private TextView resolverIcon;
    private TextView resolverDetail;
    private LinearLayout runtimeHookList;
    private StatusRepository statusRepository;
    private volatile boolean statusPolling = false;
    private volatile boolean statusFetching = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_about);

        Window w = getWindow();
        w.setStatusBarColor(getColor(R.color.bg));
        w.setNavigationBarColor(getColor(R.color.bg));
        w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
                | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        WindowInsetsHelper.apply(findViewById(android.R.id.content));

        statusRepository = new StatusRepository(this);
        resolverCard = findViewById(R.id.resolver_card);
        resolverState = findViewById(R.id.resolver_state);
        resolverIcon = findViewById(R.id.resolver_icon);
        resolverDetail = findViewById(R.id.resolver_detail);
        runtimeHookList = findViewById(R.id.runtime_hook_list);
        findViewById(R.id.refresh_runtime).setOnClickListener(v -> refreshRuntimeStatus());
        findViewById(R.id.view_licenses).setOnClickListener(v ->
                startActivity(new Intent(this, LicenseActivity.class)));
        findViewById(R.id.about_back).setOnClickListener(v -> finish());
    }

    @Override
    protected void onResume() {
        super.onResume();
        refreshRuntimeStatus();
    }

    private void refreshRuntimeStatus() {
        HookReport report = renderCachedStatus();
        fetchStatusOnce();
        if (report == null || !report.done) {
            startStatusPolling();
        }
    }

    private HookReport renderCachedStatus() {
        if (statusRepository == null) {
            setResolverWaiting();
            return null;
        }
        String json = statusRepository.cachedJson();
        HookReport report = statusRepository.cachedReport();
        if (report == null) {
            if (json != null) {
                setResolverFailed(json);
            } else {
                setResolverWaiting();
                if (runtimeHookList != null) runtimeHookList.removeAllViews();
            }
            return null;
        }
        renderRuntimeStatus(report);
        return report;
    }

    private void fetchStatusOnce() {
        if (statusFetching) return;
        statusFetching = true;
        new Thread(() -> {
            statusRepository.fetch();
            statusFetching = false;
            runOnUiThread(this::renderCachedStatus);
        }).start();
    }

    private void startStatusPolling() {
        if (statusPolling) return;
        statusPolling = true;
        new Thread(() -> {
            String last = null;
            for (int i = 0; i < 60; i++) {
                try {
                    Thread.sleep(1000);
                } catch (InterruptedException e) {
                    break;
                }
                statusRepository.fetch();
                String cached = statusRepository.cachedJson();
                if (cached == null || cached.equals(last)) continue;
                last = cached;
                HookReport report = statusRepository.cachedReport();
                if (report != null) runOnUiThread(() -> renderRuntimeStatus(report));
                if (report != null && report.done) break;
            }
            statusPolling = false;
        }).start();
    }

    private void renderRuntimeStatus(HookReport report) {
        bindResolver(report.done, report.installed(), report.total(),
                report.artOffset, report.voiceOffset);

        if (runtimeHookList == null) return;
        runtimeHookList.removeAllViews();

        String artValue = report.artReady()
                ? "CensorshipManager+" + report.artOffset : "-";
        String voiceValue = report.voiceReady()
                ? "CensorshipManager+" + report.voiceOffset : "-";
        int chipIndex = 0;
        chipIndex = addChip(getString(R.string.runtime_art_field), artValue,
                report.artReady(), chipIndex);
        chipIndex = addChip(getString(R.string.runtime_voice_field), voiceValue,
                report.voiceReady(), chipIndex);

        for (HookEntry hook : report.hooks) {
            chipIndex = addChip(hook.label(),
                    hook.installed ? hook.rva : "—", hook.installed, chipIndex);
        }
    }

    private void setResolverWaiting() {
        bindResolver(false, 0, 0, "-", "-");
    }

    private void setResolverFailed(String detail) {
        if (resolverCard == null) return;
        applyResolverColors(0xFFFFEBEE, 0xFFB71C1C, 0xFFC62828);
        resolverState.setText(R.string.resolver_failed);
        resolverIcon.setText("□");
        resolverDetail.setText(detail);
        if (runtimeHookList != null) runtimeHookList.removeAllViews();
    }

    private void bindResolver(boolean done, int installed, int total,
                              String artOffset, String voiceOffset) {
        if (resolverCard == null) return;
        boolean complete = done && total > 0 && installed == total;
        if (!done) {
            applyResolverColors(0xFFF2F3F5, 0xFF5F6368, 0xFF80868B);
            resolverState.setText(R.string.resolver_waiting);
            resolverIcon.setText("…");
            resolverDetail.setText(R.string.runtime_status_waiting);
            return;
        }
        if (complete) {
            applyResolverColors(0xFFE8F5E9, 0xFF1B5E20, 0xFF2E7D32);
            resolverState.setText(R.string.resolver_done);
            resolverIcon.setText("✓");
        } else {
            applyResolverColors(0xFFFFF3E0, 0xFFE65100, 0xFFEF6C00);
            resolverState.setText(R.string.resolver_partial);
            resolverIcon.setText("!");
        }
        resolverDetail.setText(getString(R.string.resolver_detail_format, installed, total));
    }

    private void applyResolverColors(int background, int title, int detail) {
        GradientDrawable shape = new GradientDrawable();
        shape.setCornerRadius(dp(16));
        shape.setColor(background);
        resolverCard.setBackground(shape);
        resolverState.setTextColor(title);
        resolverIcon.setTextColor(title);
        resolverDetail.setTextColor(detail);
    }

    private int addChip(String name, String value, boolean ok, int index) {
        if (runtimeHookList == null) return index;

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setPadding(dp(12), dp(10), dp(12), dp(10));
        card.setMinimumHeight(dp(64));

        GradientDrawable background = new GradientDrawable();
        background.setCornerRadius(dp(12));
        background.setColor(0xFFF2F3F5);
        card.setBackground(background);

        TextView nameView = new TextView(this);
        nameView.setText(name);
        nameView.setTextSize(16);
        nameView.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        nameView.setTextColor(getColor(R.color.text_primary));
        nameView.setMaxLines(4);
        card.addView(nameView);

        LinearLayout bottom = new LinearLayout(this);
        bottom.setOrientation(LinearLayout.HORIZONTAL);
        bottom.setGravity(Gravity.CENTER_VERTICAL);

        TextView status = new TextView(this);
        status.setText(ok ? "✓" : "□");
        status.setTextSize(14);
        status.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        status.setTextColor(ok ? Color.rgb(27, 94, 32) : Color.rgb(183, 28, 28));
        status.setGravity(Gravity.CENTER);
        status.setPadding(dp(8), dp(2), dp(8), dp(2));
        GradientDrawable statusBg = new GradientDrawable();
        statusBg.setCornerRadius(dp(8));
        statusBg.setColor(ok ? 0xFFD7F0DB : 0xFFFFD9D9);
        status.setBackground(statusBg);
        bottom.addView(status, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));

        View spacer = new View(this);
        bottom.addView(spacer, new LinearLayout.LayoutParams(
                0, 1, 1));

        TextView rva = new TextView(this);
        rva.setText(ok ? value : "");
        rva.setTextSize(11);
        rva.setTypeface(Typeface.MONOSPACE);
        rva.setTextColor(Color.rgb(95, 99, 104));
        rva.setGravity(Gravity.END);
        rva.setSingleLine(true);
        bottom.addView(rva, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));

        LinearLayout.LayoutParams bottomParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        bottomParams.topMargin = dp(6);
        card.addView(bottom, bottomParams);

        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        params.bottomMargin = dp(8);
        runtimeHookList.addView(card, params);
        return index + 1;
    }

    private int dp(int value) {
        return Math.round(getResources().getDisplayMetrics().density * value);
    }
}
