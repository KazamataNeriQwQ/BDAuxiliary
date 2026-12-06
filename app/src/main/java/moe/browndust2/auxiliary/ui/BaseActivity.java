// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.ui;

import android.app.Activity;
import android.content.Context;

import moe.browndust2.auxiliary.platform.LocaleHelper;

public abstract class BaseActivity extends Activity {
    @Override
    protected void attachBaseContext(Context newBase) {
        super.attachBaseContext(LocaleHelper.wrap(newBase));
    }
}
