// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.service;

import android.content.Intent;
import android.service.quicksettings.TileService;

import moe.browndust2.auxiliary.ui.SettingsActivity;

/** Quick Settings tile: opens the settings page when the desktop icon is hidden. */
public class BdaTileService extends TileService {
    @Override
    public void onClick() {
        super.onClick();
        Intent intent = new Intent(this, SettingsActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        startActivityAndCollapse(intent);
    }
}
