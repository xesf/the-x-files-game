#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Android APK, built with the SDK's command-line tools only (no Gradle):
# the NDK compiles libxfiles.so per ABI, javac and d8 the Java classes
# (the launcher and the game's activity), aapt2 links the manifest and the icons, apksigner signs.
#
#   platforms/android/build.sh [version]     -> build/android/xfiles.apk
#
# version is vX.Y.Z or X.Y.Z (the default is the latest tag); it sets
# versionName and versionCode (0.4.6 -> 406). Needs ANDROID_HOME (or
# ANDROID_SDK_ROOT, default ~/Library/Android/sdk) with an NDK,
# build-tools, a platform and CMake, and a JDK for apksigner and keytool.
#
# Signing: ANDROID_KEYSTORE, ANDROID_KEYSTORE_PASS and ANDROID_KEY_ALIAS
# name a release key. Without them the SDK's usual debug key is used,
# ~/.android/debug.keystore (made there if missing), so a clean build can
# still update an installed debug APK.
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT=$ROOT/build/android
VERSION=${1:-$(git -C "$ROOT" describe --tags --abbrev=0 2>/dev/null || echo 0.0.0)}
ABIS=${ABIS:-"arm64-v8a armeabi-v7a x86_64"}
MIN_SDK=26
TARGET_SDK=34

SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Library/Android/sdk}}
[ -d "$SDK" ] || { echo "Set ANDROID_HOME to the Android SDK." >&2; exit 1; }
latest() { ls -1 "$1" 2>/dev/null | sort -V | tail -1; }
NDK=${ANDROID_NDK_HOME:-$SDK/ndk/$(latest "$SDK/ndk")}
BT=$SDK/build-tools/$(latest "$SDK/build-tools")
PLATFORM=$(ls -1d "$SDK"/platforms/android-* | sort -V | tail -1)
ANDROID_JAR=$PLATFORM/android.jar
[ -f "$NDK/build/cmake/android.toolchain.cmake" ] || { echo "No NDK found under $SDK/ndk." >&2; exit 1; }
[ -x "$BT/aapt2" ] || { echo "No build-tools found under $SDK/build-tools." >&2; exit 1; }
[ -f "$ANDROID_JAR" ] || { echo "No platform found under $SDK/platforms." >&2; exit 1; }

# The SDK's CMake comes with Ninja; use them when none is on PATH.
SDK_CMAKE=$SDK/cmake/$(latest "$SDK/cmake")/bin
command -v ninja >/dev/null 2>&1 || PATH=$SDK_CMAKE:$PATH
command -v cmake >/dev/null 2>&1 || PATH=$SDK_CMAKE:$PATH

# MAJOR.MINOR.PATCH -> MAJOR*10000 + MINOR*100 + PATCH.
VNAME=${VERSION#v}
VNAME=${VNAME%%-*}
case "$VNAME" in
    *.*.*) ;;
    *) VNAME=0.0.0 ;;
esac
VCODE=$(echo "$VNAME" | awk -F. '{ print $1 * 10000 + $2 * 100 + $3 }')
[ "$VCODE" -gt 0 ] || VCODE=1

rm -rf "$OUT/apk" "$OUT/classes" "$OUT/dex"
mkdir -p "$OUT/apk/lib" "$OUT/classes" "$OUT/dex"

for abi in $ABIS; do
    cmake -S "$HERE" -B "$OUT/$abi" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM="android-$MIN_SDK" \
        -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON \
        -DCMAKE_BUILD_TYPE=Release -Wno-deprecated >/dev/null
    cmake --build "$OUT/$abi"
    mkdir -p "$OUT/apk/lib/$abi"
    cp "$OUT/$abi/libxfiles.so" "$OUT/apk/lib/$abi/"
    "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip "$OUT/apk/lib/$abi/libxfiles.so"
done

javac -Xlint:-options --release 11 -classpath "$ANDROID_JAR" -d "$OUT/classes" \
    $(find "$HERE/java" -name '*.java')
"$BT/d8" --release --min-api "$MIN_SDK" --lib "$ANDROID_JAR" --output "$OUT/dex" \
    $(find "$OUT/classes" -name '*.class')

"$BT/aapt2" compile --dir "$HERE/res" -o "$OUT/res.zip"
"$BT/aapt2" link -o "$OUT/unsigned.apk" -I "$ANDROID_JAR" \
    --manifest "$HERE/AndroidManifest.xml" -R "$OUT/res.zip" \
    --min-sdk-version "$MIN_SDK" --target-sdk-version "$TARGET_SDK" \
    --version-code "$VCODE" --version-name "$VNAME"

# Native libraries go in uncompressed, so they can be mapped in place.
cp "$OUT/dex/classes.dex" "$OUT/apk/"
(cd "$OUT/apk" && zip -q -X "$OUT/unsigned.apk" classes.dex && zip -q -X -0 -r "$OUT/unsigned.apk" lib)
# 16 KB pages (Android 15 devices) need build-tools 35's -P; older ones
# page-align for 4 KB only.
if "$BT/zipalign" 2>&1 | grep -q -- '-P'; then PAGE="-P 16"; else PAGE="-p"; fi
"$BT/zipalign" $PAGE -f 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"

if [ -n "${ANDROID_KEYSTORE:-}" ]; then
    KS=$ANDROID_KEYSTORE
    KS_PASS=${ANDROID_KEYSTORE_PASS:?set ANDROID_KEYSTORE_PASS}
    ALIAS=${ANDROID_KEY_ALIAS:?set ANDROID_KEY_ALIAS}
else
    KS=$HOME/.android/debug.keystore
    KS_PASS=android
    mkdir -p "$HOME/.android"
    ALIAS=androiddebugkey
    [ -f "$KS" ] || keytool -genkeypair -keystore "$KS" -storepass "$KS_PASS" -keypass "$KS_PASS" \
        -alias "$ALIAS" -keyalg RSA -keysize 2048 -validity 10000 \
        -dname "CN=Android Debug,O=Android,C=US" >/dev/null
fi
"$BT/apksigner" sign --ks "$KS" --ks-pass "pass:$KS_PASS" --ks-key-alias "$ALIAS" \
    --out "$OUT/xfiles.apk" "$OUT/aligned.apk"
rm -f "$OUT/unsigned.apk" "$OUT/aligned.apk" "$OUT/xfiles.apk.idsig" "$OUT/res.zip"
echo "Built $OUT/xfiles.apk ($VNAME, versionCode $VCODE)"
