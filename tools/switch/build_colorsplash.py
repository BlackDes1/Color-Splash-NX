#!/usr/bin/env python3
"""Color Splash NX: player-side Switch builder for Windows, macOS, and Linux (with FFmpeg).

No game files, code, or keys come with this repository. This script builds the Switch homebrew
from your own legally dumped copy of Paper Mario: Color Splash (PAL, CNFP01, title 00050000-1F600B00)
and lays out an SD card folder ready to copy to the root of your Switch SD card:

  1. Extracts a .wux/.wud disc image or .wua archive (or uses an already extracted folder with
     code/main.rpx, content/, and meta/).
  2. Verifies code/main.rpx, content/, and meta/meta.xml.
  3. Statically recompiles code/main.rpx to C (tools/recomp/recomp.py -> build/gen/).
  4. Downloads and SHA-256-verifies the pinned devkitPro toolchain including FFmpeg 7.1-5 and
     dav1d 1.5.0-1 (tools/toolchain/fetch.py) and compiles colorsplash-nx.nro
     (tools/switch/build_switch.py) with no Docker, MSYS2, or system devkitPro required.
  5. Automatically extracts & compiles ALL game shader programs (2,014 programs -> 3,316 Switch GPU
     shaders in shadercache_dksh.bin) locally from your own dump via the code-free sealed template
     and tools/switch/dksh_cache, and writes OUT/switch/colorsplash-nx/ (colorsplash-nx.nro, game/,
     settings.ini, shadercache_dksh.bin) so there is no shader stutter when playing.

Usage:
  python3 tools/switch/build_colorsplash.py --game-dir EXTRACTED [--out build/sd]
  python3 tools/switch/build_colorsplash.py --wua GAME.wua [--out build/sd]
  python3 tools/switch/build_colorsplash.py --image GAME.wux [--out build/sd]

Options:
  --out DIR        Output SD root folder (default: build/sd)
  --gen DIR        Recompiled C folder (default: build/gen; reused when main.rpx hash matches)
  --shaders FILE   Override: use a custom shadercache_gl.bin or shadercache_dksh.bin instead of
                   building shaders from your dump
  --no-shaders     Skip building the offline shader cache (Switch compiles shaders on first sight)
  --no-movies      Build without GPL FFmpeg movie decoding (default: FFmpeg ON)
  --jobs N         Parallel compile jobs (default: half of CPU cores)
  --skip-game-copy Lay out NRO/settings/shaders without copying the 11 GB game/ folder (for updates)
"""
import argparse
import glob
import hashlib
import os
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def cli_python():
    """Return python.exe instead of pythonw.exe on Windows so child steps have working stdout/stderr."""
    exe = sys.executable
    if sys.platform == "win32" and os.path.basename(exe).lower() == "pythonw.exe":
        cand = os.path.join(os.path.dirname(exe), "python.exe")
        if os.path.isfile(cand):
            return cand
    return exe


PY_EXE = cli_python()


def fail(msg):
    sys.exit("\nbuild_colorsplash: " + msg)


def step(n, total, text):
    print("\n[%d/%d] %s" % (n, total, text), flush=True)


def run(cmd, env=None):
    print("  $ " + " ".join(cmd), flush=True)
    rc = subprocess.call(cmd, cwd=ROOT, env=env)
    if rc != 0:
        code = hex(rc & 0xFFFFFFFF) if rc < 0 or rc > 255 else str(rc)
        fail("step failed (exit code %s; see output above)" % code)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_game_dir(game_dir):
    rpx = os.path.join(game_dir, "code", "main.rpx")
    content = os.path.join(game_dir, "content")
    meta = os.path.join(game_dir, "meta", "meta.xml")
    if not os.path.isfile(rpx):
        fail("missing %s (expected an extracted Paper Mario: Color Splash dump with code/, content/, meta/)" % rpx)
    if not os.path.isdir(content):
        fail("missing %s" % content)
    if not os.path.isfile(meta):
        fail("missing %s" % meta)
    try:
        xml = open(meta, "r", encoding="utf-8", errors="ignore").read()
    except OSError:
        xml = ""
    if "000500001F600B00" not in xml.upper():
        print("  warning: meta.xml does not mention PAL title ID 000500001F600B00; "
              "this port targets PAL CNFP01 v0.", file=sys.stderr, flush=True)
    return rpx


def extract_source(args):
    if args.game_dir:
        return os.path.abspath(args.game_dir)
    dest = os.path.join(ROOT, "build", "sd-game")
    if args.wua:
        run([PY_EXE, os.path.join(ROOT, "tools", "wuaextract.py"), os.path.abspath(args.wua), "extract", dest])
        return dest
    if args.image:
        run([PY_EXE, os.path.join(ROOT, "tools", "wudextract.py"), os.path.abspath(args.image), "extract", dest])
        return dest
    fail("provide --game-dir EXTRACTED, --wua GAME.wua, or --image GAME.wux")


def copy_tree_incremental(src_root, dst_root):
    copied = skipped = total_bytes = 0
    for dirpath, _, filenames in os.walk(src_root):
        rel = os.path.relpath(dirpath, src_root)
        target_dir = dst_root if rel == "." else os.path.join(dst_root, rel)
        os.makedirs(target_dir, exist_ok=True)
        for name in filenames:
            src = os.path.join(dirpath, name)
            dst = os.path.join(target_dir, name)
            st = os.stat(src)
            total_bytes += st.st_size
            if os.path.isfile(dst) and os.path.getsize(dst) == st.st_size:
                skipped += 1
                continue
            shutil.copy2(src, dst)
            copied += 1
    return copied, skipped, total_bytes


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--game-dir", help="extracted Wii U game folder (contains code/, content/, meta/)")
    src.add_argument("--wua", help="Cemu Wii U archive (.wua)")
    src.add_argument("--image", help="Wii U disc image (.wux/.wud)")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "sd"), help="output SD card folder")
    ap.add_argument("--gen", default=os.path.join(ROOT, "build", "gen"), help="recompiled C output folder")
    ap.add_argument("--shaders", default="", help="override: custom shadercache_gl.bin or shadercache_dksh.bin")
    ap.add_argument("--no-shaders", action="store_true", help="skip building offline shadercache_dksh.bin from dump")
    ap.add_argument("--no-movies", action="store_true", help="build without GPL FFmpeg movie decoding")
    ap.add_argument("--jobs", type=int, default=0, help="parallel compile jobs")
    ap.add_argument("--skip-game-copy", action="store_true", help="do not copy game/ into --out (for NRO updates)")
    a = ap.parse_args(argv)

    os.chdir(ROOT)
    total_steps = 5

    step(1, total_steps, "Checking game dump")
    game_dir = extract_source(a)
    rpx = verify_game_dir(game_dir)
    rpx_hash = sha256_file(rpx)
    print("  main.rpx SHA-256: %s" % rpx_hash, flush=True)

    step(2, total_steps, "Recompiling PowerPC code to C")
    gen_dir = os.path.abspath(a.gen)
    stamp_file = os.path.join(gen_dir, ".rpx_sha256")
    has_code = bool(glob.glob(os.path.join(gen_dir, "code_*.c")))
    if has_code and os.path.isfile(stamp_file) and open(stamp_file).read().strip() == rpx_hash:
        print("  reusing existing %s (main.rpx hash matches)" % gen_dir, flush=True)
    elif has_code and os.path.abspath(a.gen) != os.path.join(ROOT, "build", "gen"):
        print("  reusing specified %s" % gen_dir, flush=True)
    else:
        run([PY_EXE, os.path.join(ROOT, "tools", "recomp", "recomp.py"), rpx, gen_dir])
        with open(stamp_file, "w") as f:
            f.write(rpx_hash + "\n")

    step(3, total_steps, "Building colorsplash-nx.nro with pinned devkitPro toolchain (%s)"
         % ("FFmpeg OFF" if a.no_movies else "FFmpeg 7.1-5 ON"))
    env = os.environ.copy()
    env["WWHD_GAME_DIR"] = game_dir
    if a.jobs > 0:
        env["WWHD_JOBS"] = str(a.jobs)
    nro_out = os.path.join(ROOT, "build", "colorsplash-nx-release.nro")
    build_cmd = [
        PY_EXE, os.path.join(ROOT, "tools", "switch", "build_switch.py"),
        "--gen", gen_dir,
        "--icon", game_dir,
        "--name", "Color Splash NX",
        "--out", nro_out,
    ]
    if a.no_movies:
        build_cmd.append("--no-movies")
    run(build_cmd, env=env)

    step(4, total_steps, "Building offline Switch GPU shader cache")
    dksh_out = ""
    if a.shaders:
        sh_path = os.path.abspath(a.shaders)
        if not os.path.isfile(sh_path):
            fail("shader cache file not found: " + sh_path)
        magic = open(sh_path, "rb").read(4)
        if magic == b"WGS1":
            dksh_out = os.path.join(ROOT, "build", "shadercache_dksh.bin")
            run([PY_EXE, "-I", os.path.join(ROOT, "tools", "switch", "dksh_cache", "build.py"),
                 "build", sh_path, dksh_out], env=env)
        else:
            dksh_out = sh_path
            print("  using prebuilt DKSH shader cache: %s" % dksh_out, flush=True)
    elif a.no_shaders:
        print("  --no-shaders set: skipping offline shader cache (Switch will compile on first sight)", flush=True)
    else:
        sealed = os.path.join(ROOT, "tools", "switch", "shader-template.sealed")
        if not os.path.isfile(sealed):
            print("  warning: %s not found; skipping offline shader cache" % sealed, file=sys.stderr, flush=True)
        else:
            sh_work = os.path.join(ROOT, "build", "shaders")
            os.makedirs(sh_work, exist_ok=True)
            dksh_out = os.path.join(ROOT, "build", "shadercache_dksh.bin")
            sh_stamp_path = os.path.join(sh_work, ".stamp")
            # the translator's own sources as well: a cache of an older one has other shaders
            translator = sorted(glob.glob(os.path.join(ROOT, "runtime", "third_party", "cemu", "Cafe", "HW", "Latte", "LegacyShaderDecompiler", "*.cpp"))
                                + glob.glob(os.path.join(ROOT, "runtime", "src", "gfx", "deko", "glsl_convert.*")))
            sh_stamp = ":".join([sha256_file(sealed), rpx_hash, *(sha256_file(f)[:8] for f in translator)])
            if os.path.isfile(dksh_out) and os.path.isfile(sh_stamp_path) and open(sh_stamp_path).read().strip() == sh_stamp:
                print("  reusing existing %s (template & dump match)" % dksh_out, flush=True)
            else:
                sm_py = os.path.join(ROOT, "tools", "switch", "shader_manifest.py")
                dk_py = os.path.join(ROOT, "tools", "switch", "dksh_cache", "build.py")
                m_base = os.path.join(sh_work, "manifest.bin")
                p_base = os.path.join(sh_work, "programs.bin")
                m_spec = os.path.join(sh_work, "manifest_spec.bin")
                p_spec = os.path.join(sh_work, "programs_spec.bin")
                gl_bin = os.path.join(sh_work, "shadercache_gl.bin")
                run([PY_EXE, "-I", sm_py, "from-template", sealed, game_dir, m_base, p_base], env=env)
                run([PY_EXE, "-I", sm_py, "speculate", m_base, game_dir, m_spec, p_spec, "--max", "2"], env=env)
                run([PY_EXE, "-I", dk_py, "translate", m_spec, p_spec, gl_bin], env=env)
                run([PY_EXE, "-I", dk_py, "build", gl_bin, dksh_out], env=env)
                with open(sh_stamp_path, "w") as f:
                    f.write(sh_stamp + "\n")

    step(5, total_steps, "Laying out SD card folder")
    sd_dir = os.path.join(os.path.abspath(a.out), "switch", "colorsplash-nx")
    os.makedirs(sd_dir, exist_ok=True)
    shutil.copy2(nro_out, os.path.join(sd_dir, "colorsplash-nx.nro"))
    if dksh_out:
        shutil.copy2(dksh_out, os.path.join(sd_dir, "shadercache_dksh.bin"))
    ini_path = os.path.join(sd_dir, "settings.ini")
    if not os.path.isfile(ini_path):
        with open(ini_path, "w", newline="\n") as f:
            f.write("[dev]\nWWHD_SCHED_STATS=2\n")
    if not a.skip_game_copy:
        copied = skipped = total_bytes = 0
        for sub in ("code", "content", "meta"):
            c, s, b = copy_tree_incremental(os.path.join(game_dir, sub), os.path.join(sd_dir, "game", sub))
            copied += c
            skipped += s
            total_bytes += b
        print("  game files: %d copied, %d up to date (%.2f GiB)" % (copied, skipped, total_bytes / (1 << 30)),
              flush=True)
    print("\nDone! Copy the contents of:\n  %s\nto the root of your Switch SD card." % os.path.abspath(a.out),
          flush=True)
    print("NRO SHA-256: %s" % sha256_file(os.path.join(sd_dir, "colorsplash-nx.nro")), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
