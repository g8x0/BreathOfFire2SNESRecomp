#!/usr/bin/env bash
# Starts a finished Linux release without a ROM: check_start.sh <folder with the .AppImage and the .zip> <version> <pictures folder>
# .github/workflows/linux.yml runs it on several distributions. It cannot play the game: the ROM is the player's own and is
# never uploaded. It checks what a new system usually breaks: libraries, the launcher's window, the AppImage, SDL.
set -uo pipefail
in="$(cd "$1" && pwd)"; version="$2"; mkdir -p "$3"; out="$(cd "$3" && pwd)"
work="$(mktemp -d)"; fails=0
ok() { echo "ok    $*"; }
bad() { echo "FAIL  $*"; fails=$((fails + 1)); }
image="$in/BreathOfFire2-$version-Linux-x64.AppImage"; zip="$in/breathoffire2-$version-linux-x64.zip"
. /etc/os-release; echo "== $PRETTY_NAME, $(ldd --version 2>&1 | head -1)"

for f in "$image" "$zip"; do ( cd "$in" && sha256sum -c "$(basename "$f").sha256" >/dev/null ) && ok "checksum of $(basename "$f")" || bad "checksum of $(basename "$f")"; done
unset APPIMAGE APPDIR
export HOME="$work/home" SDL_AUDIODRIVER=dummy; mkdir -p "$HOME"
unset XDG_DATA_HOME

# As RecompLauncher uses it: unpacked, from a plain folder, APPIMAGE not set.
cp "$image" "$work/game.AppImage"; chmod +x "$work/game.AppImage"
( cd "$work" && ./game.AppImage --appimage-extract >/dev/null ) && ok "the AppImage unpacks" || bad "the AppImage does not unpack"
root="$work/squashfs-root"; [ -d "$root" ] || root="$work/AppDir"
said="$(cd / && "$root/AppRun" --version)"
[ "$said" = "Breath of Fire II Recomp $version" ] && ok "RecompLauncher's way: the game says '$said'" || bad "the game says '$said'"
said="$(cd / && "$work/game.AppImage" --appimage-extract-and-run --version)"
[ "$said" = "Breath of Fire II Recomp $version" ] && ok "--appimage-extract-and-run starts the game" || bad "--appimage-extract-and-run says '$said'"

mkdir "$work/My Games"; ( cd "$work/My Games" && unzip -q "$zip" ); folder="$work/My Games/breathoffire2-$version-linux-x64"
[ -x "$folder/BreathOfFire2SNESRecomp" ] && [ -x "$folder/Breath of Fire II Companion" ] && ok "the zip's programs can be started" || bad "the zip's programs are not executable"
for f in BreathOfFire2SNESRecomp libSDL3.so.0; do
  missing="$(ldd "$folder/$f" | grep 'not found')"; [ -z "$missing" ] && ok "$f finds its libraries" || bad "$f: $missing"
done

# A file that is not the ROM is refused with a message, not a crash.
head -c 3145728 /dev/zero > "$work/not the rom.sfc"
said="$(timeout 60 "$folder/BreathOfFire2SNESRecomp" --render-ui-sounds "$work/sounds" --rom "$work/not the rom.sfc" 2>&1)"; code=$?
[ $code = 2 ] && grep -q 'not the Breath of Fire II (USA) ROM' <<< "$said" && ok "a wrong ROM is refused in words" || bad "a wrong ROM: exit $code, '$said'"

# SDL as the game has it: a window with OpenGL, sound and controllers.
if command -v python3 >/dev/null; then
  LIBGL_ALWAYS_SOFTWARE=1 python3 - "$folder/libSDL3.so.0" <<'PY' && ok "SDL opens a window with OpenGL" || bad "SDL opens no OpenGL window"
import ctypes, sys
sdl = ctypes.CDLL(sys.argv[1])
for name in ("SDL_GetError", "SDL_GetCurrentVideoDriver"): getattr(sdl, name).restype = ctypes.c_char_p
sdl.SDL_CreateWindow.restype = sdl.SDL_GL_CreateContext.restype = sdl.SDL_GL_GetProcAddress.restype = ctypes.c_void_p
sdl.SDL_CreateWindow.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_int, ctypes.c_uint64]
sdl.SDL_GL_CreateContext.argtypes = [ctypes.c_void_p]
sdl.SDL_Init.restype = ctypes.c_bool
def need(value):
    if not value: sys.exit("      SDL: " + sdl.SDL_GetError().decode())
    return value
need(sdl.SDL_Init(0x10 | 0x20 | 0x2000))
window = need(sdl.SDL_CreateWindow(b"test", 640, 480, 2))
need(sdl.SDL_GL_CreateContext(window))
get = ctypes.CFUNCTYPE(ctypes.c_char_p, ctypes.c_uint)(need(sdl.SDL_GL_GetProcAddress(b"glGetString")))
print("     ", sdl.SDL_GetCurrentVideoDriver().decode(), "-", get(0x1F02).decode())
PY
fi

# The launcher: its window opens and stays, from the zip and from the AppImage's own first start.
show() {   # name, program
  LIBGL_ALWAYS_SOFTWARE=1 "$2" > "$work/$1.log" 2>&1 & local pid=$!
  for _ in $(seq 40); do sleep 1; ids="$(xdotool search --onlyvisible --name 'Breath of Fire' 2>/dev/null)"; [ -n "$ids" ] && break; kill -0 $pid 2>/dev/null || break; done
  sleep 6
  import -window root "$out/$ID-$1.png" 2>/dev/null || magick import -window root "$out/$ID-$1.png"
  if kill -0 $pid 2>/dev/null && [ -n "$ids" ]; then ok "the launcher opens ($1)"; else bad "the launcher does not open ($1)"; sed 's/^/      /' "$work/$1.log" | head -40; fi
  pkill -P $pid 2>/dev/null; kill $pid 2>/dev/null; wait $pid 2>/dev/null; pkill -f 'Breath of Fire II Companion' 2>/dev/null; sleep 1
}
show zip "$folder/Breath of Fire II Companion"
# With APPIMAGE set, as the AppImage does it, and saves that 0.4.0 left beside it.
mkdir -p "$work/Downloads/saves"; printf 'SAN!BOF2' > "$work/Downloads/saves/save.srm"
export APPIMAGE="$work/Downloads/game.AppImage"
show appimage "$root/AppRun"
unset APPIMAGE
home="$HOME/.local/share/breath-of-fire-2-recomp"
[ "$(cat "$home/saves/save.srm" 2>/dev/null)" = 'SAN!BOF2' ] && [ -f "$work/Downloads/saves/save.srm" ] && ok "saves beside the AppImage come along" || bad "the saves beside the AppImage did not come along"
[ "$(cat "$home/VERSION" 2>/dev/null)" = "$version" ] && [ -x "$home/BreathOfFire2SNESRecomp" ] && ok "the AppImage put the game in the player's data folder" || bad "no game in $home"
echo "== $fails failed"; [ $fails = 0 ]
