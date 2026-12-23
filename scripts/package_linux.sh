#!/usr/bin/env bash
# Package a ready-built Linux game with the Breath of Fire II Companion:
#   dist/breathoffire2-<VERSION>-linux-x64.zip        the folder (the Companion's updater installs this one)
#   dist/BreathOfFire2-<VERSION>-Linux-x64.AppImage   one file, for desktops and RecompLauncher
# Neither holds a ROM, a patch but Ryusui's translation, music, saves, a sign-in token or anyone's settings: only the files named below go in.
# The launcher inside is the Companion.
#
# Usage: DEFAULT_CONFIG=<config.default.ini> scripts/package_linux.sh [build folder]
#   BOF2_RYUSUI_ZIP: the translation's own download, bof2v1.2b.zip (scripts/add_translation.py).
#   DEFAULT_CONFIG: the game's own first-run config.ini; scripts/package_release.sh leaves one in dist/<windows release>/.
#   For the AppImage: GENSQUASHFS=<gensquashfs of squashfs-tools-ng>, APPIMAGE_RUNTIME=<runtime-x86_64 of
#   github.com/AppImage/type2-runtime, release 20251108>. Without them only the zip is made.
# Needs: build-linux-x64/ built (natively, or with cmake/linux_x64_toolchain.cmake), llvm-strip, the .NET SDK, python + Pillow,
#   and the Companion Launcher checkout beside this one (COMPANION_LAUNCHER_DIR, for its packages and licence).
# Runs on Windows as well: file permissions are written into the archives, not read from the disk.
set -euo pipefail
trap 'echo "package_linux.sh failed at line ${LINENO}: ${BASH_COMMAND}" >&2' ERR
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"; cd "$ROOT"
BUILD="${1:-build-linux-x64}"; VERSION="$(tr -d ' \r\n' < VERSION)"
NAME="breathoffire2-$VERSION-linux-x64"; STAGE="dist/$NAME"; IMAGE="dist/BreathOfFire2-$VERSION-Linux-x64.AppImage"
: "${DEFAULT_CONFIG:?set DEFAULT_CONFIG to config.default.ini}"
: "${BOF2_RYUSUI_ZIP:?set BOF2_RYUSUI_ZIP to bof2v1.2b.zip, the translation that ships (scripts/add_translation.py)}"
grep -q '^SNESRECOMP_BUILD_PROFILE:STRING=release' "$BUILD/CMakeCache.txt" || { echo "$BUILD is a quick test build (-O1): configure it with -DSNESRECOMP_BUILD_PROFILE=release" >&2; exit 1; }
if grep -qE '^(BOF2_TEST_TOOLS|SNESRECOMP_ENABLE_LUA):BOOL=(ON|1|TRUE)' "$BUILD/CMakeCache.txt"; then echo "$BUILD has the test tools or Lua: configure it with -DBOF2_TEST_TOOLS=OFF -DSNESRECOMP_ENABLE_LUA=OFF" >&2; exit 1; fi
[ -f "$BUILD/libSDL3.so.0" ] || { echo "no $BUILD/libSDL3.so.0: the launcher would list no controllers" >&2; exit 1; }

rm -rf "$STAGE"; mkdir -p "$STAGE/mods/preloaded/packages" "$STAGE/docs/images" "$STAGE/licenses" "$STAGE/archipelago"
echo "== game"
"${STRIP:-llvm-strip}" --strip-all -o "$STAGE/BreathOfFire2SNESRecomp" "$BUILD/BreathOfFire2SNESRecomp"
cp "$BUILD/libSDL3.so.0" "$STAGE/"
cp -r "$BUILD/assets" "$STAGE/assets"
# The slang shaders need librashader, which only the Windows build has.
rm -rf "$STAGE"/assets/shaders/*.slangp "$STAGE/assets/shaders/slang-shaders" "$STAGE/assets/shaders/_licenses/librashader-MPL-2.0.md"
[ ! -f "$BUILD/mods/preloaded/state.toml" ] || cp "$BUILD/mods/preloaded/state.toml" "$STAGE/mods/preloaded/"
cp "$DEFAULT_CONFIG" "$STAGE/config.default.ini"
printf '%s\n' "$VERSION" > "$STAGE/VERSION"     # packaging/linux/AppRun compares it

echo "== Breath of Fire II Companion"
# Avalonia's build package would otherwise start a program that reports the build to its makers.
AVALONIA_TELEMETRY_OPTOUT=1 MSBUILDDISABLENODEREUSE=1 DOTNET_CLI_USE_MSBUILD_SERVER=0 dotnet publish launcher/desktop/Game.Companion.Desktop.csproj \
  -c Release -r linux-x64 --self-contained -o "$STAGE" --nologo -v quiet -m:4 -p:PublishSingleFile=true
rm -f "$STAGE"/*.pdb "$STAGE"/*.dbg

echo "== docs, Archipelago world, recomplauncher.json"
cp README.md CHANGELOG.md LICENSE THIRD-PARTY.md "$STAGE/"
cp docs/*.md "$STAGE/docs/"
cp docs/images/*.png "$STAGE/docs/images/"
cp launcher/README.md "$STAGE/docs/COMPANION.md"
python -I tools/apworld/build_apworld.py --out "$STAGE/archipelago/bof2.apworld"
python -I scripts/make_recomplauncher.py "$STAGE/config.default.ini" "$STAGE/recomplauncher.json"

python -I scripts/add_translation.py "$BOF2_RYUSUI_ZIP" "$STAGE"

echo "== licences"     # as in package_android.sh
L="$STAGE/licenses"; SR=snesrecomp; SC=$SR/external/shared-cores
SDL="$(sed -n 's/^SDL3_SOURCE_DIR:STATIC=//p' "$BUILD/CMakeCache.txt" | tr -d '\r')"     # the SDL the game was built with
[ -f "$SDL/LICENSE.txt" ] || { echo "no SDL3 source folder in $BUILD/CMakeCache.txt" >&2; exit 1; }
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
cp "$BUILD"/licenses/*.txt "$L/"     # what the CMake build fetched: curl, yyjson, Mbed TLS
cp "$SDL/LICENSE.txt" "$L/SDL3-LICENSE.txt"
cp launcher/android/licenses/*.txt "$L/"     # Avalonia and the Inter font, the same as in the Android app
PACKS="${NUGET_PACKAGES:-$HOME/.nuget/packages}"
for p in SkiaSharp HarfBuzzSharp; do for f in LICENSE THIRD-PARTY-NOTICES; do
  cp "$(ls -d "$PACKS/${p,,}.nativeassets.linux"/*/"$f.txt" | sort -V | tail -1)" "$L/$p-$f.txt"
done; done
RUNTIME="$(ls -d "$PACKS"/microsoft.netcore.app.runtime.linux-x64/*/ | sort -V | tail -1)"
cp "$RUNTIME/LICENSE.TXT" "$L/dotnet-LICENSE.txt"; cp "$RUNTIME/THIRD-PARTY-NOTICES.TXT" "$L/dotnet-THIRD-PARTY-NOTICES.txt"
cp "${COMPANION_LAUNCHER_DIR:-../CompanionLauncher}/LICENSE" "$L/CompanionLauncher-LICENSE.txt"

echo "== check"
python -I scripts/check_release.py "$STAGE"

echo "== archives"
python -I scripts/pack_linux.py "$STAGE" "dist/$NAME.zip" packaging/linux assets/icons/bof2-launcher.png "$IMAGE" "${GENSQUASHFS:-}" "${APPIMAGE_RUNTIME:-}"
( cd dist && for f in "$NAME.zip" "$(basename "$IMAGE")"; do if [ -f "$f" ]; then sha256sum "$f" > "$f.sha256"; ls -l "$f"; fi; done )
