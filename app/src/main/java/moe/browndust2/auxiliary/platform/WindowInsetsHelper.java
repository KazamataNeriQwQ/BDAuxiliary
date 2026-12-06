// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.platform;

import android.view.View;

/** Applies status/navigation bar insets while the app is edge-to-edge on Android 15+. */
public final class WindowInsetsHelper {
    private WindowInsetsHelper() {}

    @SuppressWarnings("deprecation")
    public static void apply(View root) {
        root.setOnApplyWindowInsetsListener((view, insets) -> {
            int top = insets.getSystemWindowInsetTop();
            int bottom = insets.getSystemWindowInsetBottom();
            view.setPadding(view.getPaddingLeft(), top, view.getPaddingRight(), bottom);
            return insets;
        });
        root.requestApplyInsets();
    }
}
