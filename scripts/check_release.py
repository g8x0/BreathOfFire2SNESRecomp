"""check_release.py FOLDER: refuse a release folder that misses a file or holds one that must not ship.

Used by package_release.sh and package_linux.sh on the staged folder (a Linux one is known by its game file) and by
test_release.py on the unzipped one. Exit 1 with every problem
listed. Checks: the files every release needs (SDL3.dll among them), forbidden kinds of file, personal paths and the
builder's user name in any file, no patch but Ryusui's (add_translation.py), programs included, test tools in the exe, and the version the exe reports.
"""
import getpass
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))     # python -I leaves it out
import add_translation

ROOT = Path(__file__).resolve().parents[1]
GAME = "BreathOfFire2SNESRecomp.exe"
COMPANION = "Breath of Fire II Companion"
NEEDED = [
    GAME, "SDL3.dll", "librashader.dll", "config.default.ini", "recomplauncher.json",
    COMPANION + ".exe", COMPANION + ".dll", COMPANION + ".runtimeconfig.json", COMPANION + ".deps.json",
    "README.md", "docs/images/logo.png", "CHANGELOG.md", "LICENSE", "THIRD-PARTY.md", "docs/CONTROLS.md", "docs/RETROACHIEVEMENTS.md", "docs/COMPANION.md",
    "docs/RANDOMIZER.md", "docs/ARCHIPELAGO.md", "docs/ANDROID.md", "archipelago/bof2.apworld", "licenses/curl-LICENSE.txt", "licenses/yyjson-LICENSE.txt",
    "licenses/snesrecomp-LICENSE.md", "licenses/snesrecomp-THIRD_PARTY_ATTRIBUTION.md", "licenses/rcheevos-LICENSE.txt",
    "licenses/SDL3-LICENSE.txt", "licenses/zlib-LICENSE.txt", "licenses/llvm-mingw-LICENSE.txt",
    "licenses/CompanionLauncher-LICENSE.txt", "assets/shaders/_licenses/librashader-MPL-2.0.md",
    "assets/shaders/slang-shaders/README.md", "assets/shaders/crt-soft.glslp", "assets/shaders/crt-royale.slangp",
]
# A Linux folder: one launcher file with .NET inside, SDL for its Controller page, no slang shaders.
WINDOWS_ONLY = re.compile(r"\.(dll|exe)$|\.exe|runtimeconfig|deps\.json|librashader|llvm-mingw|slang")
LINUX_GAME = GAME.removesuffix(".exe")
NEEDED_LINUX = [n for n in NEEDED if not WINDOWS_ONLY.search(n)] + [
    LINUX_GAME, COMPANION, "libSDL3.so.0", "VERSION", "docs/LINUX.md", "licenses/mbedtls-LICENSE.txt", "licenses/Avalonia-LICENSE.txt",
    "licenses/Inter-OFL.txt", "licenses/SkiaSharp-LICENSE.txt", "licenses/HarfBuzzSharp-LICENSE.txt", "licenses/dotnet-LICENSE.txt",
]
FORBIDDEN_NAMES = re.compile(
    r"\.(sfc|smc|swc|fig|ips|bps|ups|srm|sav|state|spc|gba|pcm|msu|token|pdb|log|lua|7z|c|obj|o|a|lib|pdf)$"
    r"|^(on\.txt|config\.ini|keybinds\.ini|input\.ini|rom\.cfg|last_run_report\.json)$|testtools|tcrf|recomp.ui\.(dll|exe)", re.I)
FORBIDDEN_DIRS = {"saves", "logs", "music", "diagnostics", "reports", "gen", "playtest", "research", "i18n", "recomp-ui", ".git"}
FORBIDDEN_TOP = {"src", "tools", "recomp", "scripts", "third_party"}      # crt-royale has a src folder of its own
# Of a player build: neither the Lua bridge nor the test tools may be in it.
TEST_ONLY = [b"SNESRECOMP_LUA_PORT", b"BOF2_HASH_LOG", b"BOF2_SIGNIN_TYPE", b"BOF2_RA_HOST", b"BOF2_RANDO", b"BOF2_AP"]
ROM_SIZE = 3145728


def personal(data, user):
    """Paths of a person's folder, and the builder's user name, in 8-bit or UTF-16 text. GitHub's build machines are
    nobody (librashader.dll has their path)."""
    found = set()
    for text in (data, data.replace(b"\0", b"")):
        found.update(re.findall(rb"(?i)(?:[a-z]:[\\/]+|/[a-z]/)users[\\/]+[\w.-]+", text))
        if user and re.search(rb"(?i)(?<![a-z])" + re.escape(user) + rb"(?![a-z])", text):
            found.add(user)
    return sorted(f.decode("latin-1") for f in found if not f.lower().endswith((b"runneradmin", b"runner")))


def problems(folder):
    user = getpass.getuser().encode()
    user = user if len(user) > 3 and user.lower() not in (b"runner", b"root", b"user", b"admin") else b""
    linux = (folder / LINUX_GAME).is_file()
    for name in NEEDED_LINUX if linux else NEEDED:
        if not (folder / name).is_file() or not (folder / name).stat().st_size:
            yield f"missing: {name}"
    for path in sorted(folder.rglob("*")):
        rel = path.relative_to(folder)
        if path.is_dir():
            if path.name.lower() in FORBIDDEN_DIRS or rel.as_posix().lower() in FORBIDDEN_TOP: yield f"must not ship: {rel.as_posix()}/"
            continue
        if rel.parts[0] == "languages": continue     # add_translation.problems, by contents
        if FORBIDDEN_NAMES.search(path.name): yield f"must not ship: {rel.as_posix()}"
        if path.stat().st_size in (ROM_SIZE, ROM_SIZE + 512): yield f"the size of the ROM: {rel.as_posix()}"
        for text in personal(path.read_bytes(), user): yield f"personal path or name in {rel.as_posix()}: {text}"
    yield from add_translation.problems(folder)
    exe = folder / (LINUX_GAME if linux else GAME)
    if exe.is_file():
        data = exe.read_bytes()
        for word in TEST_ONLY:
            if word in data: yield f"a test build: {exe.name} contains {word.decode()}"
        version = (ROOT / "VERSION").read_text().strip()
        if linux:     # this may be a Windows PC: read, not run
            for name in (LINUX_GAME, "libSDL3.so.0"):     # see the end of cmake/linux_x64_toolchain.cmake
                if any(b"lib" + lib + b".so\0" in (folder / name).read_bytes() for lib in (b"X11", b"pulse", b"asound", b"wayland-client")):
                    yield f"{name} asks for libraries only developers have (libX11.so instead of libX11.so.6)"
            if f"Breath of Fire II Recomp {version}\0".encode() not in data: yield f"{exe.name} is not version {version}"
            return
        said = subprocess.run([str(exe), "--version"], capture_output=True, text=True, timeout=30).stdout.strip()
        if said != f"Breath of Fire II Recomp {version}": yield f"{GAME} reports '{said}', VERSION is {version}"


def main():
    found = list(problems(Path(sys.argv[1]).resolve()))
    for line in found: print("REFUSED", line)
    if found: raise SystemExit(1)
    print("release folder ok: nothing missing, nothing private")


if __name__ == "__main__":
    main()
