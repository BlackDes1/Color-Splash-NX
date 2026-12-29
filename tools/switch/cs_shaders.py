#!/usr/bin/env python3
"""Color Splash Wii U shader archive extractor (BFSHA v3.5.0.4, EFTF Gfx2, and RPX built-ins).

Extracts GX2 vertex/pixel shader microcode and their own GX2 register blocks directly from
the player's own Wii U dump (content/shaders/*.bfsha.lz, content/Effect/**/*.ptcl.lz, and
code/*.rpx) without shipping any game code or shader binaries.
"""
import os
import struct
import zlib

# Register addresses written by GX2SetVertexShader / GX2SetPixelShader (matches shaderprep.py)
mmSQ_PGM_START_PS = 0xA210
mmSQ_PGM_RESOURCES_PS = 0xA214
mmSQ_PGM_START_VS = 0xA216
mmSQ_PGM_RESOURCES_VS = 0xA21A
mmVGT_PRIMITIVEID_EN = 0xA2A1
mmSPI_VS_OUT_CONFIG = 0xA1B1
mmPA_CL_VS_OUT_CNTL = 0xA207
mmSPI_VS_OUT_ID_0 = 0xA185
mmSQ_VTX_SEMANTIC_0 = 0xA0E0
mmSQ_VTX_SEMANTIC_CLEAR = 0xA238
mmSPI_PS_IN_CONTROL_0 = 0xA1B3
mmSPI_PS_INPUT_CNTL_0 = 0xA191
mmCB_SHADER_MASK = 0xA08F
mmCB_SHADER_CONTROL = 0xA1E8
mmDB_SHADER_CONTROL = 0xA203
mmSPI_INPUT_Z = 0xA1B6

# Exact register sets belonging to a shader's own block (excluding program address/size/offset)
VS_OWN_REGS = (
    {mmSQ_PGM_RESOURCES_VS, mmVGT_PRIMITIVEID_EN, mmSPI_VS_OUT_CONFIG,
     mmPA_CL_VS_OUT_CNTL, mmSQ_VTX_SEMANTIC_CLEAR}
    | set(range(mmSPI_VS_OUT_ID_0, mmSPI_VS_OUT_ID_0 + 10))
    | set(range(mmSQ_VTX_SEMANTIC_0, mmSQ_VTX_SEMANTIC_0 + 32))
)
PS_OWN_REGS = (
    {mmSQ_PGM_RESOURCES_PS, mmSPI_PS_IN_CONTROL_0, mmSPI_PS_IN_CONTROL_0 + 1,
     mmCB_SHADER_MASK, mmCB_SHADER_CONTROL, mmDB_SHADER_CONTROL, mmSPI_INPUT_Z}
    | set(range(mmSPI_PS_INPUT_CNTL_0, mmSPI_PS_INPUT_CNTL_0 + 32))
)

M64 = (1 << 64) - 1


def hash_bytes(b, h=0x9E3779B97F4A7C15):
    """Same hash as runtime/src/gfx/deko/shaders_dk.cpp and shader_manifest.py."""
    n = len(b) - len(b) % 8
    for (word,) in struct.iter_unpack("<Q", b[:n]):
        h = ((h ^ word) * 0xFF51AFD7ED558CCD) & M64
        h ^= h >> 32
    for x in b[n:]:
        h = ((h ^ x) * 0x100000001B3) & M64
    return h ^ (h >> 29)


def lz11_decompress(data, off=None):
    """Decompress a Nintendo LZ11 stream (handles Color Splash's 12-byte .lz wrapper)."""
    if off is None:
        if len(data) > 16 and data[12] == 0x11:
            off = 12
        elif len(data) > 4 and data[0] == 0x11:
            off = 0
        else:
            return b""
    if off + 4 > len(data) or data[off] != 0x11:
        return b""
    size = data[off + 1] | (data[off + 2] << 8) | (data[off + 3] << 16)
    pos = off + 4
    if size == 0:
        if pos + 4 > len(data):
            return b""
        size = struct.unpack_from("<I", data, pos)[0]
        pos += 4
    if size > 128 * 1024 * 1024:
        return b""
    out = bytearray()
    dlen = len(data)
    while len(out) < size and pos < dlen:
        flags = data[pos]
        pos += 1
        if flags == 0:
            # Fast path: 8 literal bytes
            take = min(8, size - len(out), dlen - pos)
            out.extend(data[pos:pos + take])
            pos += take
            continue
        for bit in (0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01):
            if len(out) >= size or pos >= dlen:
                break
            if flags & bit:
                b1 = data[pos]
                pos += 1
                top = b1 >> 4
                if top == 0:
                    b2 = data[pos]
                    b3 = data[pos + 1]
                    pos += 2
                    length = (((b1 & 0xF) << 4) | (b2 >> 4)) + 0x11
                    disp = (((b2 & 0xF) << 8) | b3) + 1
                elif top == 1:
                    b2 = data[pos]
                    b3 = data[pos + 1]
                    b4 = data[pos + 2]
                    pos += 3
                    length = (((b1 & 0xF) << 12) | (b2 << 4) | (b3 >> 4)) + 0x111
                    disp = (((b3 & 0xF) << 8) | b4) + 1
                else:
                    b2 = data[pos]
                    pos += 1
                    length = top + 1
                    disp = (((b1 & 0xF) << 8) | b2) + 1
                if disp > len(out):
                    return b""
                rem = size - len(out)
                if length > rem:
                    length = rem
                if length <= disp:
                    start = len(out) - disp
                    out.extend(out[start:start + length])
                else:
                    # Overlapping RLE / repeating slice
                    chunk = out[-disp:]
                    reps, extra = divmod(length, disp)
                    out.extend(chunk * reps)
                    if extra:
                        out.extend(chunk[:extra])
            else:
                out.append(data[pos])
                pos += 1
    return bytes(out)


def _own_block_from_gx2_words(vertex, w):
    """Convert GX2VertexShader (52 words) or GX2PixelShader (41 words) to its own register block."""
    r = {}
    if vertex:
        r[mmSQ_PGM_RESOURCES_VS] = w[0x00 // 4]
        r[mmVGT_PRIMITIVEID_EN] = w[0x04 // 4]
        r[mmSPI_VS_OUT_CONFIG] = w[0x08 // 4]
        r[mmPA_CL_VS_OUT_CNTL] = w[0x38 // 4]
        for i in range(min(w[0x0C // 4], 10)):
            r[mmSPI_VS_OUT_ID_0 + i] = w[0x10 // 4 + i]
        nsem = min(w[0x40 // 4], 32)
        if nsem:
            r[mmSQ_VTX_SEMANTIC_CLEAR] = (0xFFFFFFFF << nsem) & 0xFFFFFFFF
            for i in range(nsem):
                r[mmSQ_VTX_SEMANTIC_0 + i] = w[0x44 // 4 + i]
    else:
        r[mmSQ_PGM_RESOURCES_PS] = w[0]
        r[mmSPI_PS_IN_CONTROL_0] = w[2]
        r[mmSPI_PS_IN_CONTROL_0 + 1] = w[3]
        for i in range(min(w[4], 0x20)):
            r[mmSPI_PS_INPUT_CNTL_0 + i] = w[5 + i]
        r[mmCB_SHADER_MASK] = w[37]
        r[mmCB_SHADER_CONTROL] = w[38]
        r[mmDB_SHADER_CONTROL] = w[39]
        r[mmSPI_INPUT_Z] = w[40]
    return r


def _parse_pm4_own_block(vertex, blob):
    """Extract a shader's own register block from BFSHA PM4 command packets."""
    keep = VS_OWN_REGS if vertex else PS_OWN_REGS
    regs = {}
    n = len(blob) // 4
    words = struct.unpack_from(">%dI" % n, blob, 0)
    i = 0
    while i < n:
        w = words[i]
        if (w >> 30) == 3:
            cnt = ((w >> 16) & 0x3FFF) + 1
            op = (w >> 8) & 0xFF
            if i + 1 + cnt <= n:
                if op == 0x69 and cnt >= 2:  # IT_SET_CONTEXT_REG
                    base = 0xA000 + words[i + 1]
                    for k in range(cnt - 1):
                        reg = base + k
                        if reg in keep:
                            regs[reg] = words[i + 2 + k]
                i += 1 + cnt
                continue
        i += 1
    return regs


def parse_fsha(raw):
    """Yield (is_vs, own_regs_dict, microcode) for every distinct shader variation in a Wii U BFSHA (FSHA v3.5.0.4)."""
    if len(raw) < 0x30 or raw[:4] != b"FSHA":
        return
    dict_rel = struct.unpack_from(">i", raw, 0x2C)[0]
    if dict_rel == 0:
        return
    dict_off = 0x2C + dict_rel
    if dict_off + 8 > len(raw):
        return
    dict_cnt = struct.unpack_from(">I", raw, dict_off + 4)[0]
    seen_voff = set()
    for mi in range(1, dict_cnt + 1):
        eoff = dict_off + 8 + mi * 16
        if eoff + 16 > len(raw):
            break
        data_rel = struct.unpack_from(">i", raw, eoff + 12)[0]
        if data_rel == 0:
            continue
        model_off = eoff + 12 + data_rel
        if model_off + 0x5C > len(raw):
            continue
        num_progs = struct.unpack_from(">H", raw, model_off + 0x06)[0]
        prog_rel = struct.unpack_from(">i", raw, model_off + 0x58)[0]
        if prog_rel == 0 or num_progs == 0:
            continue
        prog_arr = model_off + 0x58 + prog_rel
        for pi in range(num_progs):
            poff = prog_arr + pi * 0x4C
            if poff + 0x44 > len(raw):
                break
            for is_vs, rel_off in ((True, 0x34), (False, 0x40)):
                vrel = struct.unpack_from(">i", raw, poff + rel_off)[0]
                if vrel == 0:
                    continue
                voff = poff + rel_off + vrel
                if voff in seen_voff or voff + 24 > len(raw):
                    continue
                seen_voff.add(voff)
                csz, hsz, crel, hrel = struct.unpack_from(">IIii", raw, voff + 8)
                if crel == 0 or csz == 0:
                    continue
                coff = voff + 16 + crel
                if coff < 0 or coff + csz > len(raw):
                    continue
                hoff = voff + 20 + hrel
                blk = _parse_pm4_own_block(is_vs, raw[hoff:hoff + hsz]) if (hrel and hsz and 0 <= hoff <= len(raw) - hsz) else {}
                yield is_vs, blk, raw[coff:coff + csz]


def parse_gfx2(raw):
    """Yield (is_vs, own_regs_dict, microcode) for every GX2 shader in embedded Gfx2 (GFD) blocks."""
    pos = 0
    rlen = len(raw)
    while True:
        idx = raw.find(b"Gfx2", pos)
        if idx < 0 or idx + 32 > rlen:
            break
        hdr_sz, major, _minor = struct.unpack_from(">III", raw, idx + 4)
        if hdr_sz != 32 or major > 10:
            pos = idx + 4
            continue
        p = idx + hdr_sz
        vs_hdrs, ps_hdrs = {}, {}
        while p + 32 <= rlen and raw[p:p + 4] == b"BLK{":
            bhsz, _bmaj, _bmin, btype, dsz, _bid, bidx = struct.unpack_from(">IIIIIII", raw, p + 4)
            data = raw[p + bhsz:p + bhsz + dsz]
            p += bhsz + dsz
            if btype == 1:  # EOF
                break
            if btype == 3 and len(data) >= 52 * 4:
                vs_hdrs[bidx] = struct.unpack_from(">52I", data, 0)
            elif btype == 5 and data:
                w = vs_hdrs.get(bidx)
                yield True, (_own_block_from_gx2_words(True, w) if w else {}), data
            elif btype == 6 and len(data) >= 41 * 4:
                ps_hdrs[bidx] = struct.unpack_from(">41I", data, 0)
            elif btype == 7 and data:
                w = ps_hdrs.get(bidx)
                yield False, (_own_block_from_gx2_words(False, w) if w else {}), data
        pos = max(p, idx + 4)


def scan_rpx_wanted(game_dir, wanted_sizes_hashes):
    """Find built-in GX2 shaders (256-byte aligned in code/*.rpx) matching {(hash, size)}."""
    if not wanted_sizes_hashes:
        return {}
    code_dir = os.path.join(game_dir, "code")
    if not os.path.isdir(code_dir):
        return {}
    by_size = {}
    for h, sz in wanted_sizes_hashes:
        by_size.setdefault(sz, set()).add(h)
    sizes = sorted(by_size)
    found = {}
    for name in sorted(os.listdir(code_dir)):
        if not name.lower().endswith(".rpx"):
            continue
        rpx = open(os.path.join(code_dir, name), "rb").read()
        if len(rpx) < 52 or rpx[:4] != b"\x7fELF":
            continue
        shoff = struct.unpack_from(">I", rpx, 32)[0]
        shentsize, shnum = struct.unpack_from(">HH", rpx, 46)
        for i in range(shnum):
            o = shoff + i * shentsize
            if o + 24 > len(rpx):
                break
            sh_type, sh_flags, _sh_addr, sh_offset, sh_size = struct.unpack_from(">IIIII", rpx, o + 4)
            if sh_size == 0 or sh_type == 8:  # SHT_NOBITS
                continue
            sec = rpx[sh_offset:sh_offset + sh_size]
            if sh_flags & 0x08000000:  # SHF_RPL_ZLIB
                try:
                    sec = zlib.decompress(sec[4:])
                except zlib.error:
                    continue
            slen = len(sec)
            for off in range(0, slen, 256):
                for sz in sizes:
                    if off + sz > slen:
                        continue
                    code = sec[off:off + sz]
                    h = hash_bytes(code)
                    if h in by_size[sz] and (h, sz) not in found:
                        found[(h, sz)] = code
                        if len(found) == len(wanted_sizes_hashes):
                            return found
    return found


def is_colorsplash_dump(game_dir):
    return os.path.isdir(os.path.join(game_dir, "content", "shaders"))


def shader_source_files(game_dir):
    """All shader archive files in a Color Splash dump (content/shaders/*.bfsha.lz and content/Effect/**/*.ptcl.lz)."""
    files = []
    sdir = os.path.join(game_dir, "content", "shaders")
    if os.path.isdir(sdir):
        for n in sorted(os.listdir(sdir)):
            if n.endswith(".bfsha.lz"):
                files.append(os.path.join(sdir, n))
    edir = os.path.join(game_dir, "content", "Effect")
    if os.path.isdir(edir):
        for root, _, names in os.walk(edir):
            for n in sorted(names):
                if n.endswith(".ptcl.lz"):
                    files.append(os.path.join(root, n))
    return sorted(files)


def game_shaders(game_dir, wanted=None):
    """Extract all distinct GX2 shaders from a Color Splash dump.

    Returns {(is_vs, microcode): (own_regs_dict, rel_path)}.
    If `wanted` is provided as a set of (hash, size) pairs (or {(is_vs, hash, size)}),
    also locates any missing built-in shaders inside code/*.rpx.
    """
    out = {}
    seen_hs = set()
    for path in shader_source_files(game_dir):
        rel = os.path.relpath(path, game_dir)
        raw = lz11_decompress(open(path, "rb").read())
        if not raw:
            continue
        it = parse_fsha(raw) if path.endswith(".bfsha.lz") else parse_gfx2(raw)
        for is_vs, blk, code in it:
            key = (is_vs, code)
            if key not in out:
                out[key] = (blk, rel)
                seen_hs.add((hash_bytes(code), len(code)))
    if wanted:
        missing = {}
        for item in wanted:
            if len(item) == 3:
                is_vs, h, sz = item
            else:
                is_vs, (h, sz) = None, item
            if (h, sz) not in seen_hs:
                missing[(h, sz)] = is_vs
        if missing:
            for (h, sz), code in scan_rpx_wanted(game_dir, set(missing)).items():
                is_vs = missing[(h, sz)]
                if is_vs is None:
                    # Both stages checked by hash when caller only wants (hash, size) -> code
                    out[(True, code)] = ({}, "code/main.rpx")
                else:
                    out[(bool(is_vs), code)] = ({}, "code/main.rpx")
    return out
