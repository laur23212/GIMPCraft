package io.github.laur23212.gimpcraft;

import android.content.Context;
import android.content.pm.PackageManager;

/** The version of the app, for the settings. */
final class BuildInfo {
    private BuildInfo() {}

    static String version(Context context) {
        try {
            return context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
        } catch (PackageManager.NameNotFoundException e) {
            return "";
        }
    }
}
