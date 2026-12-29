#!/usr/bin/env python3
"""Verify that no copyrighted game files, keys, assets, save states, shader caches, or decompiled
game code are tracked in Git.

Usage:
  python3 tools/check_copyright.py
"""
import os
import re
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

FORBIDDEN_EXTS = {
    ".rpx", ".rpl", ".wux", ".wud", ".wua", ".iso", ".rvz", ".gcm",
    ".bfres", ".bfsha", ".bfsar", ".bfstm", ".szs", ".pack", ".sarc", ".msbt",
    ".tga", ".gtx", ".bntx", ".nro", ".nacp", ".elf", ".dksh", ".dkc", ".bin",
    ".wwstate", ".sav", ".key", ".rom", ".hevc", ".lzarc",
    ".mp4", ".h264", ".wav", ".mp3", ".ogg",
    ".jpg", ".jpeg", ".png", ".bmp",
}

FORBIDDEN_DIRS = ("game/", "local/", "build/", "save/")

# Known Wii U cryptographic key prefixes (must never appear in the repo)
FORBIDDEN_KEYS = re.compile(
    r"D7B00402659BA2AB|805E6285CD487DE0|B5D8AB06ED7F6CFC|2F5C1B2944E7FD6F",
    re.IGNORECASE,
)

# Binary magic headers for Wii U / game / shader cache formats
FORBIDDEN_MAGICS = (
    (b"WGS1", "OpenGL shader cache (WGS1)"),
    (b"DKSH", "deko3d shader binary (DKSH)"),
    (b"FSHA", "Wii U BFSHA shader archive"),
    (b"FRES", "Wii U BFRES resource archive"),
    (b"Yaz0", "Nintendo Yaz0 compressed archive"),
    (b"SARC", "Nintendo SARC archive"),
    (b"\x7fELF", "ELF binary"),
    (b"NRO0", "Switch NRO binary"),
)

REQUIRED_FILES = ("LICENSE", "THIRD_PARTY.md", ".gitignore")
REQUIRED_GITIGNORE = ("/game/", "/local/", "/build/", "*.rpx", "*.nro", "*.bin", "*.wwstate")


def main():
    os.chdir(ROOT)
    files = subprocess.check_output(["git", "ls-files"], text=True).splitlines()
    errors = []

    for req in REQUIRED_FILES:
        if req not in files:
            errors.append(f"missing required file: {req}")

    gi = open(".gitignore", encoding="utf-8", errors="ignore").read()
    for pat in REQUIRED_GITIGNORE:
        if pat not in gi:
            errors.append(f".gitignore missing pattern: {pat}")

    for path in files:
        low = path.lower().replace("\\", "/")
        ext = os.path.splitext(low)[1]
        base = os.path.basename(low)

        if any(low.startswith(d) for d in FORBIDDEN_DIRS):
            errors.append(f"tracked file in forbidden directory: {path}")
        if ext in FORBIDDEN_EXTS:
            errors.append(f"tracked file with forbidden extension ({ext}): {path}")
        if re.fullmatch(r"code_\d+\.c(pp)?", base) or base == "funcs.h":
            errors.append(f"tracked decompiled game code: {path}")
        if "data00.bin" in base:
            errors.append(f"tracked game save file: {path}")

        try:
            data = open(path, "rb").read()
        except OSError as e:
            errors.append(f"unreadable tracked file {path}: {e}")
            continue

        for magic, desc in FORBIDDEN_MAGICS:
            if data.startswith(magic):
                errors.append(f"tracked binary {desc}: {path}")
        if b"NRO0" in data[:32]:
            errors.append(f"tracked Switch NRO binary: {path}")
        if path != "tools/check_copyright.py" and FORBIDDEN_KEYS.search(data.decode("latin1", errors="ignore")):
            errors.append(f"possible Wii U cryptographic key in: {path}")

    print(f"Checked {len(files)} Git-tracked files.")
    if errors:
        print(f"FAILED ({len(errors)} issue(s)):", file=sys.stderr)
        for e in errors:
            print("  -", e, file=sys.stderr)
        return 1
    print("PASS: 0 copyrighted game files, keys, save states, shader caches, or decompiled code found.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
