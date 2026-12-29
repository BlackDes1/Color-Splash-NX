#!/usr/bin/env python3
"""The .nro's icon from the owner's own game files: meta/iconTex.tga (128x128) as the 256x256 JPEG the Switch wants.

    python3 tools/make_icon.py GAME/meta/iconTex.tga local/icon.jpg      (needs Pillow)

win/nx_build.ps1 uses local/icon.jpg when it is there. The picture is the game's: it stays out of Git, as local/ does.
"""
import sys

from PIL import Image

im = Image.open(sys.argv[1]).convert("RGB").resize((256, 256), Image.LANCZOS)
im.save(sys.argv[2], "JPEG", quality=95, subsampling=0, progressive=False)
