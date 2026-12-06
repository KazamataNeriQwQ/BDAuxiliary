// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 BDAuxiliary contributors

package io.github.libxposed.service;

/**
 * Java 8 compatible replacement for the record shipped in libxposed-service 102.
 *
 * The original class is a Java record, which D8 cannot dex as a file dependency
 * when the module also targets API 26. Hot reload is disabled for BDAuxiliary, so
 * this class only preserves the public surface used by {@link XposedService}.
 */
public final class HotReloadResult {
    public enum Status {
        SUCCEEDED,
        FAILED,
        UNSUPPORTED,
        IN_PROGRESS,
        PROCESS_DIED
    }

    private final Status status;
    private final String message;

    public HotReloadResult(Status status, String message) {
        this.status = status;
        this.message = message;
    }

    static HotReloadResult from(int code, String message) {
        Status status;
        switch (code) {
            case IXposedService.HOT_RELOAD_SUCCEEDED:
                status = Status.SUCCEEDED;
                break;
            case IXposedService.HOT_RELOAD_FAILED:
                status = Status.FAILED;
                break;
            case IXposedService.HOT_RELOAD_UNSUPPORTED:
                status = Status.UNSUPPORTED;
                break;
            case IXposedService.HOT_RELOAD_IN_PROGRESS:
                status = Status.IN_PROGRESS;
                break;
            case IXposedService.HOT_RELOAD_PROCESS_DIED:
                status = Status.PROCESS_DIED;
                break;
            default:
                throw new XposedService.ServiceException(
                        "Invalid hot reload status code: " + code);
        }
        return new HotReloadResult(status, message);
    }

    public Status status() {
        return status;
    }

    public String message() {
        return message;
    }

    @Override
    public String toString() {
        return "HotReloadResult[status=" + status + ", message=" + message + "]";
    }

    @Override
    public boolean equals(Object other) {
        if (this == other) return true;
        if (!(other instanceof HotReloadResult)) return false;
        HotReloadResult that = (HotReloadResult) other;
        return status == that.status
                && (message == null ? that.message == null : message.equals(that.message));
    }

    @Override
    public int hashCode() {
        return 31 * (status == null ? 0 : status.hashCode())
                + (message == null ? 0 : message.hashCode());
    }
}
