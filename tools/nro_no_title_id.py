#!/usr/bin/env python3
"""usage: nro_no_title_id.py IN.nro OUT.nro   blanks the title ID in the NACP: Ryujinx 1.3.3 throws on an NRO that has one"""
import struct, sys

d = bytearray(open(sys.argv[1], "rb").read())
aset = struct.unpack_from("<I", d, 0x18)[0]  # the asset section follows the NRO image
assert d[0x10:0x14] == b"NRO0" and d[aset:aset + 4] == b"ASET", "no asset section"
offset, size = struct.unpack_from("<QQ", d, aset + 0x18)
start, end = aset + offset, aset + offset + size
title = bytes(d[start + 0x3078:start + 0x3080])  # SaveDataOwnerId
assert size == 0x4000 and any(title), "no title ID in the NACP"
addon = struct.pack("<Q", struct.unpack("<Q", title)[0] + 0x1000)  # AddOnContentBaseId, Ryujinx's fallback
count = 0
for i in range(start + 0x3000, end - 7, 8):
    if d[i:i + 8] in (title, addon):
        d[i:i + 8] = bytes(8)
        count += 1
assert not any(d[start + 0x3038:start + 0x3040] + d[start + 0x3070:start + 0x3080]), "a title ID is left"
open(sys.argv[2], "wb").write(d)
print("title ID %016x blanked in %d places" % (struct.unpack("<Q", title)[0], count))
