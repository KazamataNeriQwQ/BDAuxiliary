// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package moe.browndust2.auxiliary.data;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** Parsed runtime report produced by the module inside the game process. */
public final class HookReport {
    public static final String NONE = "-";

    public final boolean done;
    public final String artOffset;
    public final String voiceOffset;
    public final List<HookEntry> hooks;

    private HookReport(boolean done, String artOffset, String voiceOffset,
                       List<HookEntry> hooks) {
        this.done = done;
        this.artOffset = artOffset;
        this.voiceOffset = voiceOffset;
        this.hooks = Collections.unmodifiableList(hooks);
    }

    public static HookReport fromJson(String json) throws JSONException {
        JSONObject object = new JSONObject(json);
        JSONArray array = object.optJSONArray("hooks");
        List<HookEntry> hooks = new ArrayList<>();
        if (array != null) {
            for (int i = 0; i < array.length(); i++) {
                hooks.add(HookEntry.fromJson(array.getJSONObject(i)));
            }
        }
        return new HookReport(
                object.optBoolean("done"),
                object.optString("art_offset", NONE),
                object.optString("voice_offset", NONE),
                hooks);
    }

    public boolean artReady() {
        return !NONE.equals(artOffset);
    }

    public boolean voiceReady() {
        return !NONE.equals(voiceOffset);
    }

    public int hookInstalled() {
        int installed = 0;
        for (HookEntry hook : hooks) {
            if (hook.installed) installed++;
        }
        return installed;
    }

    public int hookTotal() {
        return hooks.size();
    }

    public int installed() {
        return hookInstalled() + (artReady() ? 1 : 0) + (voiceReady() ? 1 : 0);
    }

    public int total() {
        return hookTotal() + 2;
    }

    /** True when every hook and both CensorshipManager fields are usable. */
    public boolean complete() {
        return done && hookTotal() > 0 && installed() == total();
    }
}
