"""add_translation.py ZIP FOLDER: put Ryusui's English translation in FOLDER/languages for a release.

ZIP is the translation's own download, bof2v1.2b.zip. Its readme says: "This patch is not to be distributed without this
readme attached; otherwise, distribute it however you like." So both files go in together, unchanged. They are not in this
repository. No other patch may ship: check_release.py knows these two by their contents.
"""
import hashlib
import sys
import zipfile
from pathlib import Path

FILES = {
    "Breath of Fire 2 Retranslation (v1.2b).ips": "3e1420fcf3c194bf949d384cad8c188f7e8e6a5ad2bf9882052b5acc5df82c66",
    "Readme.txt": "4215f0a2e2e990ae7dfdfb4e09b8d691c80cc6ea76a161f26a8ac6ae87211e8e",
}


def problems(folder):
    """What is wrong with FOLDER/languages in a release: exactly these two files, unchanged, and nothing else."""
    languages = Path(folder) / "languages"
    there = {p.relative_to(languages).as_posix() for p in languages.rglob("*")} if languages.is_dir() else set()
    for name in sorted(there - FILES.keys()): yield f"must not ship: languages/{name}"
    for name, digest in FILES.items():
        if name not in there: yield f"missing: languages/{name}"
        elif hashlib.sha256((languages / name).read_bytes()).hexdigest() != digest: yield f"changed: languages/{name}"


def main():
    source, folder = Path(sys.argv[1]), Path(sys.argv[2])
    (folder / "languages").mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(source) as z:
        for name in FILES: (folder / "languages" / name).write_bytes(z.read(name))
    found = list(problems(folder))
    if found: raise SystemExit("\n".join(found))
    print("languages/: Ryusui's translation 1.2b and its readme, unchanged")


if __name__ == "__main__":
    main()
