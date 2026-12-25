#!/bin/sh
# phone.sh — Installs the app on the virtual phone, runs PhoneTest and gets its pictures
# used_by: .github/workflows/android.yml
app=io.github.laur23212.gimpcraft
adb wait-for-device
adb install -r android/app/build/outputs/apk/debug/app-debug.apk && adb install -r android/app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk || exit 1
adb shell settings put global hide_error_dialogs 1
adb logcat -c
adb shell am instrument -w $app.test/androidx.test.runner.AndroidJUnitRunner | tee result.txt
mkdir -p phone && adb pull /sdcard/Android/data/$app/files/shots phone/ || true
adb logcat -d > phone/log.txt
grep -E "PhoneTest|GIMPCraft:|chromium.*(CONSOLE|ERROR)|FATAL" phone/log.txt | tail -40
grep -q "^OK (" result.txt
