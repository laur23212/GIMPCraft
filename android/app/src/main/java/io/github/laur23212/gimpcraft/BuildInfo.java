package io.github.laur23212.gimpcraft;

import android.content.Context;
import android.content.pm.PackageManager;

/** The version of the app, for the settings and for what is new. */
final class BuildInfo {
    private BuildInfo() {}

    static long build(Context context) {
        try {
            return androidx.core.content.pm.PackageInfoCompat.getLongVersionCode(context.getPackageManager().getPackageInfo(context.getPackageName(), 0));
        } catch (PackageManager.NameNotFoundException e) {
            return 0;
        }
    }

    static String version(Context context) {
        try {
            return context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
        } catch (PackageManager.NameNotFoundException e) {
            return "";
        }
    }
}
