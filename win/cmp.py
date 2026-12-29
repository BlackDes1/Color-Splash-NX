# cmp.py OUT.jpg OURS CEMU [OURS CEMU ...]: ours, Cemu, and the difference x8; numbers per pair.
# "still" = pixels that do not move between two Cemu shots of the scene are not known here, so the numbers include animation.
import sys, os
import numpy as np
from PIL import Image
d = os.path.expanduser('~/mnt/Paper Mario/log/')
n = sys.argv[2:]
rows = []
for a, b in zip(n[::2], n[1::2]):
    A, B = (np.asarray(Image.open(d + x + '.png').convert('RGB')).astype(int) for x in (a, b))
    D = np.abs(A - B)
    m = D.max(axis=2)
    print('%-22s identical %5.1f%%  within 1 %5.1f%%  within 4 %5.1f%%  mean %.2f  signed %s' % (
        a + ' / ' + b, (m == 0).mean() * 100, (m <= 1).mean() * 100, (m <= 4).mean() * 100, D.mean(),
        np.round((A - B).mean(axis=(0, 1)), 2)))
    r = Image.new('RGB', (1920, 360))
    for i, x in enumerate((A, B, np.clip(D * 8, 0, 255))):
        r.paste(Image.fromarray(x.astype('uint8')).resize((640, 360)), (640 * i, 0))
    rows.append(r)
o = Image.new('RGB', (1920, 360 * len(rows)))
for i, r in enumerate(rows):
    o.paste(r, (0, 360 * i))
o.save(d + sys.argv[1], quality=85)
