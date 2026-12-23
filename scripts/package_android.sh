#!/usr/bin/env bash
# Build the Android app around an already built game library:
#   dist/breathoffire2-<VERSION>-android-<arm64|x64>.apk (+ .sha256)
# It never holds a ROM, a patch but Ryusui's translation, music, saves, a sign-in token or anyone's settings: only the files named below go in.
# The launcher inside is the Companion.
#
# Usage: DEFAULT_CONFIG=<config.default.ini> scripts/package_android.sh [arm64|x64] [build folder]
#   BOF2_ROM: the USA ROM, for launcher/tests/phone. Never packed.
#   BOF2_RYUSUI_ZIP: the translation's own download, bof2v1.2b.zip (scripts/add_translation.py).
#   DEFAULT_CONFIG: the game's own first-run config.ini; scripts/package_release.sh leaves one in dist/<windows release>/.
#   Signing: BOF2_KEYSTORE, BOF2_KEY_ALIAS, BOF2_KEYSTORE_PASS_FILE (the password on two lines, the same twice: apksigner
#   reads one line per password). Without them the APK gets this machine's debug key: fine for testing, never for a
#   release, since Android only updates an app signed with the same key.
# Needs: build-android-<arch>/libmain.so, the Android SDK + NDK, JDK 21, the .NET 10 SDK with the android workload, python,
#   and the Companion Launcher checkout beside this one (COMPANION_LAUNCHER_DIR, for its licence).
set -euo pipefail
trap 'echo "package_android.sh failed at line ${LINENO}: ${BASH_COMMAND}" >&2' ERR
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; cd "$ROOT"
ARCH="${1:-arm64}"; BUILD="${2:-build-android-$ARCH}"
case "$ARCH" in arm64) ABI=arm64-v8a; RID=android-arm64;; x64) ABI=x86_64; RID=android-x64;; *) echo "arm64 or x64" >&2; exit 1;; esac
: "${DEFAULT_CONFIG:?set DEFAULT_CONFIG to config.default.ini}"
: "${BOF2_RYUSUI_ZIP:?set BOF2_RYUSUI_ZIP to bof2v1.2b.zip, the translation that ships (scripts/add_translation.py)}"
SDK="${ANDROID_HOME:-$LOCALAPPDATA/Android/Sdk}"; NDK="${ANDROID_NDK_HOME:-$(ls -d "$SDK"/ndk/* | sort -V | tail -1)}"
STRIP="$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip* | head -1)"
VERSION="$(tr -d ' \r\n' < VERSION)"; APP=launcher/android; NAME="breathoffire2-$VERSION-android-$ARCH"

grep -q '^SNESRECOMP_BUILD_PROFILE:STRING=release' "$BUILD/CMakeCache.txt" || { echo "$BUILD is a quick test build (-O1): configure it with -DSNESRECOMP_BUILD_PROFILE=release" >&2; exit 1; }
if grep -qE '^(BOF2_TEST_TOOLS|SNESRECOMP_ENABLE_LUA):BOOL=(ON|1|TRUE)' "$BUILD/CMakeCache.txt"; then echo "$BUILD has the test tools or Lua: configure it with -DBOF2_TEST_TOOLS=OFF -DSNESRECOMP_ENABLE_LUA=OFF" >&2; exit 1; fi
grep -aqF "$VERSION" "$BUILD/libmain.so" || { echo "$BUILD/libmain.so is not version $VERSION: build it first (cmake -S . -B $BUILD && cmake --build $BUILD)" >&2; exit 1; }
mkdir -p "$APP/native/$ABI" dist
"$STRIP" --strip-unneeded -o "$APP/native/$ABI/libmain.so" "$BUILD/libmain.so"

echo "== phone test"
# The launcher as a phone player uses it, down to choosing the ROM. 0.3.0 and 0.3.1 went out without this and closed there.
if [ -n "${BOF2_ROM:-}" ]; then ( cd launcher/tests/phone && dotnet run -c Release | tee /dev/stderr | grep -q '"passed":true' )
else echo "NOT RUN: set BOF2_ROM to the USA ROM"; fi

echo "== data files"
P="$APP/package"; L="$P/licenses"; SR=snesrecomp; SC=$SR/external/shared-cores
SDL="$(sed -n 's/^SDL3_SOURCE_DIR:STATIC=//p' "$BUILD/CMakeCache.txt" | tr -d '\r')"     # the SDL the library was built with
[ -f "$SDL/LICENSE.txt" ] || { echo "no SDL3 source folder in $BUILD/CMakeCache.txt" >&2; exit 1; }
rm -rf "$P"; mkdir -p "$L"
cp "$DEFAULT_CONFIG" "$P/config.default.ini"
cp LICENSE README.md THIRD-PARTY.md "$P/"
python -I scripts/add_translation.py "$BOF2_RYUSUI_ZIP" "$P"
# The picture filters. Android's packer drops folders that begin with _ (the filters' parts), so they travel as u_...;
# MainActivity gives them their names back.
mkdir -p "$P/assets"; cp -r $SR/runner/assets/shaders "$P/assets/shaders"
for f in "$P"/assets/shaders/_*; do mv "$f" "$P/assets/shaders/u$(basename "$f")"; done
# As in package_release.sh, without what only the Windows build has.
cp $SR/LICENSE "$L/snesrecomp-LICENSE.md"
cp $SR/THIRD_PARTY_ATTRIBUTION.md "$L/snesrecomp-THIRD_PARTY_ATTRIBUTION.md"
cp $SR/third_party/rcheevos/LICENSE "$L/rcheevos-LICENSE.txt"
for f in APACHE-2.0 MIT POLYFORM-NONCOMMERCIAL-1.0.0; do cp $SR/third_party/psxrecomp_color_lut/LICENSE-$f.txt "$L/screen-colours-$f.txt"; done
for core in audio diagnostics input mod persistence presentation; do
  for f in $SC/recomp-$core-core/LICENSE $SC/recomp-$core-core/LICENSE-SCOPE.md $SC/recomp-$core-core/LICENSES/*; do
    base="$(basename "$f")"; case "$base" in *.txt|*.md) ;; *) base="$base.txt" ;; esac
    cp "$f" "$L/recomp-$core-core-$base"
  done
done
cp $SC/recomp-persistence-core/third_party/zlib/LICENSE "$L/zlib-LICENSE.txt"
cp "$BUILD"/licenses/*.txt "$L/"     # what the CMake build fetched: curl, yyjson and so on
cp "$SDL/LICENSE.txt" "$L/SDL3-LICENSE.txt"
# The launcher's own parts. AndroidX and Kotlin are Apache 2.0, as Mbed TLS (its text is there already).
cp "$APP"/licenses/*.txt "$L/"
PACKS="${NUGET_PACKAGES:-$HOME/.nuget/packages}"; DOTNET="$(dirname "$(readlink -f "$(command -v dotnet)")")/packs"
for p in SkiaSharp HarfBuzzSharp; do for f in LICENSE THIRD-PARTY-NOTICES; do
  cp "$(ls -d "$PACKS/${p,,}.nativeassets.android"/*/"$f.txt" | sort -V | tail -1)" "$L/$p-$f.txt"
done; done
for f in LICENSE THIRD-PARTY-NOTICES; do cp "$(ls "$DOTNET"/Microsoft.Android.Runtime.Mono.*.android-$ARCH/*/$f.TXT | sort -V | tail -1)" "$L/dotnet-android-$f.txt"; done
cp "${COMPANION_LAUNCHER_DIR:-../CompanionLauncher}/LICENSE" "$L/CompanionLauncher-LICENSE.txt"
if grep -raliE '(^|[^a-z])[a-z]:[\\/]+users[\\/]|/[a-z]/users/' "$P" "$APP/native/$ABI/libmain.so"; then echo "refusing: a personal path in the files above" >&2; exit 1; fi

echo "== app"
SIGN=()
if [ -n "${BOF2_KEYSTORE:-}" ]; then
  SIGN=(-p:AndroidKeyStore=true "-p:AndroidSigningKeyStore=$BOF2_KEYSTORE" "-p:AndroidSigningKeyAlias=${BOF2_KEY_ALIAS:?}"
        "-p:AndroidSigningStorePass=file:${BOF2_KEYSTORE_PASS_FILE:?}" "-p:AndroidSigningKeyPass=file:$BOF2_KEYSTORE_PASS_FILE")
fi
rm -rf "$APP/bin/Release/net10.0-android/$RID/publish"
# Avalonia's build package would otherwise start a program that reports the build to its makers.
AVALONIA_TELEMETRY_OPTOUT=1 MSBUILDDISABLENODEREUSE=1 DOTNET_CLI_USE_MSBUILD_SERVER=0 dotnet publish "$APP/Game.Companion.Android.csproj" -c Release -r "$RID" --nologo -v minimal -m:4 \
  "-p:AndroidSdkDirectory=$SDK" ${JAVA_HOME:+"-p:JavaSdkDirectory=$JAVA_HOME"} "-p:SdlJava=$SDL/android-project/app/src/main/java" "${SIGN[@]}" ${EXTRA_MSBUILD:-}
APK="$(ls -t "$APP"/bin/Release/net10.0-android/"$RID"/publish/*-Signed.apk | head -1)"
rm -f "dist/$NAME.apk" "dist/$NAME.apk.sha256"

LIST="$(unzip -l "$APK")"
if grep -iE '\.(sfc|smc|swc|fig|ips|bps|ups|srm|sav|state|pcm|msu|gba|spc|token|keystore|lua)$|/config\.ini$|keybinds\.ini|rom\.cfg|recomp.ui' <<< "$(grep -v '/licenses/\|assets/game/languages/Breath of Fire 2 Retranslation (v1.2b).ips$' <<< "$LIST")"; then echo "refusing: private files in the APK" >&2; exit 1; fi
for need in "lib/$ABI/libmain.so" assets/game/assets/shaders/crt-soft.glslp assets/game/assets/shaders/u_passes/ assets/game/assets/shaders/u_lut/ assets/game/assets/shaders/u_licenses/ assets/game/config.default.ini assets/game/LICENSE assets/game/licenses/SDL3-LICENSE.txt "assets/game/languages/Breath of Fire 2 Retranslation (v1.2b).ips" assets/game/languages/Readme.txt; do
  grep -qF "$need" <<< "$LIST" || { echo "refusing: no $need in the APK" >&2; exit 1; }
done
cp "$APK" "dist/$NAME.apk"
( cd dist && sha256sum "$NAME.apk" > "$NAME.apk.sha256" ); ls -l "dist/$NAME.apk"
