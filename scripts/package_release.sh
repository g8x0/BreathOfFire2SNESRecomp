#!/usr/bin/env bash
# Package a ready-built Breath of Fire II release for Windows:
#   dist/breathoffire2-<VERSION>-windows-x64.zip (+ .sha256)
# The zip holds the player build of the game, the Breath of Fire II Companion (the launcher), the shaders, docs and
# licences. It never holds a ROM, a patch, saves, a sign-in token or anyone's settings: only files named below are
# copied, and scripts/check_release.py refuses the finished folder if anything is missing or does not belong.
#
# Usage: BOF2_ROM=<your USA ROM> scripts/package_release.sh
#   BOF2_ROM is read, never copied: the built game writes its own first-run config.ini, shipped as config.default.ini
#   and used for recomplauncher.json.
#   BUILD_DIR (default build-release) is configured and built here, without Lua and without the test tools.
# Needs: cmake, ninja and clang on PATH; src/gen (tools/regen.sh); tools/shaders/fetch_slang.sh run once; the .NET 8
#   SDK; python; the Companion Launcher checkout the launcher builds from (COMPANION_LAUNCHER_DIR, default
#   ../CompanionLauncher). Test the result with scripts/test_release.py.
set -euo pipefail
trap 'echo "package_release.sh failed at line ${LINENO}: ${BASH_COMMAND}" >&2' ERR

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
VERSION="$(tr -d ' \r\n' < VERSION)"
NAME="breathoffire2-${VERSION}-windows-x64"
BUILD="${BUILD_DIR:-build-release}"
EXE="$BUILD/BreathOfFire2SNESRecomp.exe"
JOBS="${JOBS:-4}"
: "${BOF2_ROM:?set BOF2_ROM to your Breath of Fire II (USA) ROM; it is read, never copied}"
[ -f third_party/librashader/librashader.dll ] && [ -d third_party/slang-shaders/crt ] || { echo "no slang shaders: run tools/shaders/fetch_slang.sh" >&2; exit 1; }

echo "== build (player build: no Lua, no test tools)"
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DSNESRECOMP_BUILD_PROFILE=release \
  -DSNESRECOMP_LIBRASHADER=ON -DSNESRECOMP_ENABLE_LUA=OFF -DBOF2_TEST_TOOLS=OFF > /dev/null
cmake --build "$BUILD" -j "$JOBS" | tail -1
reported="$("$EXE" --version | tr -d '\r')"
[ "$reported" = "Breath of Fire II Recomp $VERSION" ] || { echo "the exe says '$reported', VERSION is $VERSION" >&2; exit 1; }

STAGE="$ROOT/dist/$NAME"
rm -rf "$STAGE" "dist/$NAME.zip" "dist/$NAME.zip.sha256"
mkdir -p "$STAGE/archipelago" "$STAGE/mods/preloaded/packages" "$STAGE/docs/images" "$STAGE/licenses"

echo "== game"
# SDL3.dll is for the launcher's Controller page (CMakeLists.txt, "SDL3.dll for the launcher").
cp "$EXE" "$BUILD/SDL3.dll" "$BUILD/librashader.dll" "$STAGE/"
cp -r "$BUILD/assets" "$STAGE/assets"
[ ! -f "$BUILD/mods/preloaded/state.toml" ] || cp "$BUILD/mods/preloaded/state.toml" "$STAGE/mods/preloaded/"

echo "== default config (the game's own first run, in an empty folder)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
cp "$EXE" "$TMP/"
printf 'quit\n' > "$TMP/q.txt"
( cd "$TMP" && SDL_AUDIODRIVER=dummy SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0001/0x0001 SDL_VIDEODRIVER=dummy ./BreathOfFire2SNESRecomp.exe --no-launcher --rom "$BOF2_ROM" --unpaced --script q.txt > log 2>&1 )
[ -f "$TMP/config.ini" ] || { echo "the game wrote no config.ini" >&2; exit 1; }
cp "$TMP/config.ini" "$STAGE/config.default.ini"

echo "== Breath of Fire II Companion"
dotnet publish launcher/Game.Companion.csproj -c Release -o "$STAGE" --nologo -v quiet -p:DebugType=none -p:PathMap="$(cygpath -w "$ROOT" 2>/dev/null || echo "$ROOT")=/src"
rm -f "$STAGE"/*.pdb
# The Companion Launcher packages name their builder's .pdb files by full path. Only debuggers read that name.
python -I - "$STAGE" <<'PY'
import re, sys
from pathlib import Path
for dll in Path(sys.argv[1]).glob("*.dll"):
    if not dll.name.startswith("Companion."): continue
    data = dll.read_bytes()
    clean = re.sub(rb"[A-Za-z]:[\\/][^\0]{1,400}?[\\/]([^\\/\0]+\.pdb)\0", lambda m: m[1].ljust(len(m[0]), b"\0"), data)
    assert len(clean) == len(data)
    dll.write_bytes(clean)
PY

echo "== archipelago/bof2.apworld (the launcher's Archipelago page installs it into Archipelago)"
python -I tools/apworld/build_apworld.py --out "$STAGE/archipelago/bof2.apworld"

echo "== docs and licences"
cp README.md CHANGELOG.md LICENSE THIRD-PARTY.md "$STAGE/"
cp docs/CONTROLS.md docs/RETROACHIEVEMENTS.md docs/FIXES.md docs/OPTIONS.md docs/LANGUAGES.md docs/WIDESCREEN.md docs/LAG.md docs/MUSIC.md docs/JUKEBOX.md docs/READ_ALOUD.md docs/STATS.md docs/MOUSE.md docs/SMOOTH_MOTION.md docs/PALETTE_PACKS.md docs/BATTLES_AND_MENUS.md docs/GBA.md docs/DEFINITIVE.md docs/FIELD_GUIDE.md docs/RANDOMIZER.md docs/ARCHIPELAGO.md docs/ANDROID.md "$STAGE/docs/"
cp docs/images/*.png "$STAGE/docs/images/"
cp launcher/README.md "$STAGE/docs/COMPANION.md"
L="$STAGE/licenses"; SR=snesrecomp; SC=$SR/external/shared-cores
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
cp "$BUILD"/licenses/*.txt "$L/"     # curl and yyjson, put there by cmake/archipelago.cmake
TOOLCHAIN="$(cd "$(dirname "$(command -v clang)")/.." && pwd)"
cp "$TOOLCHAIN/deps/share/licenses/SDL3/LICENSE.txt" "$L/SDL3-LICENSE.txt"
cp "$TOOLCHAIN/LICENSE.TXT" "$L/llvm-mingw-LICENSE.txt"
cp "${COMPANION_LAUNCHER_DIR:-../CompanionLauncher}/LICENSE" "$L/CompanionLauncher-LICENSE.txt"

echo "== recomplauncher.json"
python -I scripts/make_recomplauncher.py "$STAGE/config.default.ini" "$STAGE/recomplauncher.json"
cp "$STAGE/recomplauncher.json" recomplauncher.json

echo "== check"
python -I scripts/check_release.py "$STAGE"

echo "== zip"
( cd dist && python -I -c "import shutil,sys; shutil.make_archive(sys.argv[1], 'zip', '.', sys.argv[1])" "$NAME" && sha256sum "$NAME.zip" > "$NAME.zip.sha256" )
ls -la "dist/$NAME.zip"; cat "dist/$NAME.zip.sha256"
