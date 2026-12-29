#!/usr/bin/env python3
"""Phase 0 inventory of main.rpx. Prints names and counts only, no game bytes.

usage: python3 -I tools/inventory.py MAIN.RPX [GEN_DIR RUNTIME_SRC ...]
GEN_DIR: output of recomp.py. For each RUNTIME_SRC: the imports the game code calls whose name is not in that source.
shortcut: a name search, not a link check; replace it by the linker's list once the Switch build links.
"""
import collections, glob, hashlib, os, re, struct, sys, zlib

EXPECTED = "6c6369eaf984994ac64cde79b4244a4622bab5dc153e0e07a4fe5f5d60d7f7b2"  # CNFP01, title version 0


def sections(d):
    off, = struct.unpack(">I", d[32:36])
    size, n, stridx = struct.unpack(">HHH", d[46:52])
    out = []
    for i in range(n):
        h = struct.unpack(">10I", d[off + i * size:off + i * size + 40])
        b = d[h[4]:h[4] + h[5]] if h[1] != 8 and h[4] else b""
        if h[2] & 0x08000000 and b:
            b = zlib.decompress(b[4:])
        out.append((h, b))
    text = lambda b, o: b[o:b.index(b"\0", o)].decode("latin1")
    return out, [text(out[stridx][1], h[0]) for h, _ in out], text


def source(path):
    t = []
    for b, _, files in os.walk(path):
        t += [open(os.path.join(b, f), errors="ignore").read() for f in files if f.endswith((".cpp", ".h", ".c", ".inc"))]
    return "\n".join(t)


def main():
    d = open(sys.argv[1], "rb").read()
    digest = hashlib.sha256(d).hexdigest()
    print("sha256", digest)
    if digest != EXPECTED:
        sys.exit("not the CNFP01 v0 main.rpx this port is written for")
    secs, names, text = sections(d)
    imports, relocs, symbols, functions = set(), collections.Counter(), 0, 0
    for (h, b), name in zip(secs, names):
        if h[1] == 2:
            strings = secs[h[6]][1]
            for o in range(0, len(b), 16):
                a, _, _, info, _, sh = struct.unpack(">IIIBBH", b[o:o + 16])
                symbols += 1
                imported = sh < len(names) and names[sh].startswith((".fimport_", ".dimport_"))
                functions += info & 15 == 2 and not imported
                if imported and a and not text(strings, a).startswith("."):
                    imports.add((names[sh].split("_", 1)[1], text(strings, a)))
        elif h[1] == 4:
            relocs.update(struct.unpack(">I", b[o + 4:o + 8])[0] & 255 for o in range(0, len(b), 12))
        if name == ".text":
            print(".text bytes", len(b))
    print("symbols", symbols, "defined function symbols", functions)
    print("relocation types", dict(sorted(relocs.items())))
    print("imports", len(imports), dict(collections.Counter(m for m, _ in imports).most_common()))
    if len(sys.argv) < 4:
        return
    calls = collections.Counter()
    for f in glob.glob(os.path.join(glob.escape(sys.argv[2]), "code_*.c")):
        calls.update(re.findall(r"\bimp_(\w+)\(c\)", open(f, errors="ignore").read()))
    for path in sys.argv[3:]:
        t = source(path)
        words = set(re.findall(r"\w+", t))
        missing = collections.defaultdict(list)
        for m, s in sorted(imports):
            pasted = s.startswith("OSFastMutex_") and "FORWARD_FAST" in t
            if calls[f"{m}_{s}"] and not pasted and s not in words and not any(w.endswith("_" + s) for w in words):
                missing[m].append(f"{s}({calls[f'{m}_{s}']})")
        print(f"\n{path}: called, name not in source: {sum(map(len, missing.values()))}")
        for m, l in missing.items():
            print(" ", m, len(l), " ".join(l))


main()
