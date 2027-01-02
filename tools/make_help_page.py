#!/usr/bin/env python3
"""Draws the pictures of the menu's "?" page (runtime/assets/help_page): the handheld, the controller and the lines to
their buttons, which cs_help_page.cpp puts into the game's own page. Only needed to change them:
pip install pillow resvg-py; python tools/make_help_page.py FONT.ttf... (Balsamiq Sans Bold, latin and cyrillic)
Places are pixels of the 1920x1080 picture."""
import io, os, sys, zlib
from PIL import Image, ImageChops, ImageDraw, ImageFont
import resvg_py

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'runtime', 'assets', 'help_page')
TEAL, STRIP, INK, GREY, WHITE = '#2f8583', '#00838a', '#1d1d1d', '#8d8d8d', '#ffffff'
# the game's pieces: texture size, size on the page in units of 1280x720, place in the picture under the background
PIECES = {'Line10': ((204, 78), (302, 115.5), (656, 486)), 'LineA': ((90, 66), (133, 98), (0, 584)),
          'LineB': ((120, 34), (178, 50.4), (90, 584)), 'LineSelect': ((176, 100), (176, 100), (210, 584)),
          'LineX': ((80, 102), (118, 151), (386, 584)), 'LineY': ((30, 148), (44.4, 219.3), (466, 584)),
          'BarSelect': ((368, 86), (368, 86), (0, 486)), 'BarDJB': ((288, 96), (288, 96), (368, 486))}
SCISSORS = ['Scissors', 'Ciseaux', 'Schere', 'Forbici', 'Tijeras', 'Schaar', 'Tesoura', 'Ножницы']  # en fr de it es nl pt ru


def render(body, rect, size):
    x0, y0, x1, y1 = rect
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{size[0] * 4}" height="{size[1] * 4}" preserveAspectRatio="none" '
           f'viewBox="{x0} {y0} {x1 - x0} {y1 - y0}" stroke-linejoin="round" stroke-linecap="round"><defs><filter id="s" x="-10%" '
           'y="-30%" width="120%" height="170%"><feDropShadow dx="1" dy="5" stdDeviation="3.5" flood-color="#04363a" '
           f'flood-opacity=".38"/></filter></defs>{body}</svg>')
    im = Image.open(io.BytesIO(bytes(resvg_py.svg_to_bytes(svg_string=svg)))).convert('RGBa')
    return im.resize(size, Image.BOX).convert('RGBA')


def letter(c, x, y, s, colour, width):
    p = {'A': 'M-5 7L0-7L5 7M-3.2 2.4H3.2', 'B': 'M-4-7V7H1.2A3.9 3.9 0 0 0 1.2-.6H-4M1-.6A3.2 3.2 0 0 0 1-7H-4',
         'X': 'M-5-7L5 7M5-7L-5 7', 'Y': 'M-5-7L0 0L5-7M0 0V7', '+': 'M-7 0H7M0-7V7', '-': 'M-7 0H7',
         'R': 'M-4 7V-7H1A3.8 3.8 0 0 1 1 .6H-4M.6.6L5 7'}[c]
    return f'<path transform="translate({x} {y}) scale({s})" d="{p}" fill="none" stroke="{colour}" stroke-width="{width}"/>'


def button(c, x, y, r=17):
    return (f'<circle cx="{x}" cy="{y}" r="{r + 4}" fill="{TEAL}"/><circle cx="{x}" cy="{y}" r="{r}" fill="{WHITE}" '
            f'stroke="#4a4a4a" stroke-width="2.5"/>' + letter(c, x, y, r / 17 * .95, '#5b5b5b', 2.3))


def stick(x, y, r, marked=False):
    o = f'<circle cx="{x}" cy="{y}" r="{r + 7}" fill="{TEAL}"/>' if marked else ''
    return (o + f'<circle cx="{x}" cy="{y}" r="{r}" fill="{WHITE}" stroke="{GREY}" stroke-width="2.5"/><circle cx="{x}" cy="{y}" '
            f'r="{r * .74}" fill="{WHITE}" stroke="{INK}" stroke-width="4"/><circle cx="{x}" cy="{y}" r="{r * .5}" fill="{WHITE}" '
            f'stroke="{GREY}" stroke-width="2.5"/>')


def dpad(x, y, a=44, w=15):
    p = f'M{x - w} {y - a}H{x + w}V{y - w}H{x + a}V{y + w}H{x + w}V{y + a}H{x - w}V{y + w}H{x - a}V{y - w}H{x - w}Z'
    return (f'<path d="{p}" fill="none" stroke="{TEAL}" stroke-width="15"/><path d="{p}" fill="{WHITE}" stroke="{INK}" stroke-width="4"/>'
            f'<path d="M{x} {y - a + 10}v10M{x} {y + a - 10}v-10M{x - a + 10} {y}h10M{x + a - 10} {y}h-10" stroke="{GREY}" stroke-width="2.5"/>')


def line(points):
    return ('<polyline points="' + ' '.join(f'{x},{y}' for x, y in points) + f'" fill="none" stroke="{TEAL}" stroke-width="8" '
            'stroke-linejoin="miter" stroke-linecap="butt"/>')


def strip(x, y, w, c, colour=STRIP):  # a strip of paper with its button at (x, y)
    o = (f'<path filter="url(#s)" d="M{x - 39} {y - 16}L{x - 20} {y - 40}L{x + 18} {y - 41}L{x + 36} {y - 34}L{x + w - 3} {y - 37}L{x + w} '
         f'{y + 31}L{x + w // 2} {y + 35}L{x + 32} {y + 35}L{x + 16} {y + 41}L{x - 14} {y + 41}L{x - 38} {y + 21}Z" fill="{colour}"/>'
         f'<circle cx="{x}" cy="{y}" r="32" fill="{WHITE}" stroke="{INK}" stroke-width="5"/>')
    if c == 'R':
        return o + f'<circle cx="{x}" cy="{y}" r="17" fill="none" stroke="{INK}" stroke-width="4"/>' + letter('R', x, y, 1.05, INK, 2.9)
    return o + letter(c, x, y, 2, INK, 2.3)


def handheld():
    l, r, t, b, g = 452, 1402, 352, 748, 142
    X, Y, A, B = (1335, 431), (1298, 468), (1372, 468), (1335, 505)
    plus, minus, d, rs = (1276, 378), (572, 378), (527, 606), (1333, 612)
    o = (f'<path d="M{l + 30} {t + 40}Q{l + 50} {t - 12} {l + 88} {t - 12}H{l + g - 16}V{t + 10}ZM{r - 30} {t + 40}Q{r - 50} {t - 12} {r - 88} '
         f'{t - 12}H{r - g + 16}V{t + 10}Z" fill="{WHITE}" stroke="{INK}" stroke-width="7"/><path d="M{l + g} {t}H{l + 78}Q{l} {t} {l} {t + 84}V'
         f'{b - 84}Q{l} {b} {l + 78} {b}H{r - 78}Q{r} {b} {r} {b - 84}V{t + 84}Q{r} {t} {r - 78} {t}Z" fill="{WHITE}" stroke="{INK}" '
         f'stroke-width="7" filter="url(#s)"/><path d="M{l + g} {t}V{b}M{r - g} {t}V{b}" stroke="{INK}" stroke-width="5"/>'
         f'<rect x="{l + g + 19}" y="{t + 25}" width="{r - l - 2 * g - 38}" height="{b - t - 50}" rx="12" fill="{WHITE}" stroke="{GREY}" '
         f'stroke-width="2.5"/><rect x="{l + g + 28}" y="{t + 34}" width="{r - l - 2 * g - 56}" height="{b - t - 68}" rx="5" fill="#5b5957" '
         'stroke="#3f3e3d" stroke-width="3"/>')
    o += stick(523, 468, 42) + stick(*rs, 42, True) + line([(640, 262), (602, 378), (584, 378)]) + line([(1381, 612), (1400, 612), (1449, 668)])
    o += dpad(*d) + button('X', *X) + button('Y', *Y) + button('A', *A) + button('B', *B) + button('+', *plus, 10) + button('-', *minus, 10)
    return o, {'Line10': [(222, 446), (298, 606), (476, 606)], 'LineA': [(1392, 468), (1449, 449)], 'LineB': [(1355, 505), (1400, 505), (1449, 560)],
               'LineSelect': [(1108, 262), (1192, 378), (1263, 378)], 'LineX': [(1395, 327), (1335, 356), (1335, 411)], 'LineY': [(1298, 262), (1298, 448)]}


def controller():
    d = ('M700 352Q640 352 606 398Q572 446 548 560Q524 676 528 738Q534 806 590 808Q640 808 676 752L712 694Q722 680 742 680H1108Q1128 680 1138 '
         '694L1174 752Q1210 808 1260 808Q1316 806 1322 738Q1326 676 1302 560Q1278 446 1244 398Q1210 352 1150 352Z')
    X, Y, A, B = (1166, 423), (1127, 462), (1205, 462), (1166, 501)
    o = (f'<path d="M636 390Q660 330 712 330H812L836 362ZM1214 390Q1190 330 1138 330H1038L1014 362Z" fill="{WHITE}" stroke="{INK}" stroke-width="7"/>'
         f'<path d="{d}" fill="{WHITE}" stroke="{INK}" stroke-width="7" filter="url(#s)"/><clipPath id="b"><path d="{d}"/></clipPath>'
         f'<path clip-path="url(#b)" d="M548 530Q596 664 712 698M1302 530Q1254 664 1138 698" fill="none" stroke="{INK}" stroke-width="5"/>'
         f'<path d="{d}" fill="none" stroke="{INK}" stroke-width="7"/>'
         '<g transform="translate(925 500)" fill="#5fc8cb"><path d="M-34 4C-40-16-22-32-8-26C0-44 22-36 22-22C40-26 48-6 36 4C46 20 28 34 14 26C6 40-14 '
         '38-16 24C-30 28-40 16-34 4Z"/><circle cx="50" cy="-26" r="6"/><circle cx="-46" cy="26" r="5"/></g>')
    o += stick(684, 462, 48) + stick(1054, 588, 48, True) + line([(600, 262), (842, 350), (842, 404)]) + line([(1108, 588), (1390, 588), (1449, 668)])
    o += dpad(796, 590) + button('X', *X, 18) + button('Y', *Y, 18) + button('A', *A, 18) + button('B', *B, 18) + button('-', 842, 420, 13) + button('+', 1008, 420, 13)
    return o, {'Line10': [(222, 446), (292, 590), (745, 590)], 'LineA': [(1226, 462), (1449, 449)], 'LineB': [(1187, 501), (1390, 501), (1449, 560)],
               'LineSelect': [(1008, 262), (1008, 404)], 'LineX': [(1395, 332), (1166, 384), (1166, 402)], 'LineY': [(1235, 264), (1235, 300), (1127, 380), (1127, 441)]}


def words(fonts):  # "Scissors" in the eight languages, white on nothing, below everything else
    o = Image.new('L', (864 * 4, 60 * 4))
    for i, w in enumerate(SCISSORS):
        f = ImageFont.truetype(fonts[1] if i == 7 else fonts[0], 76)  # 28 units high with the game's own
        ImageDraw.Draw(o).text(((i % 4 * 216 + 108) * 4, (i // 4 * 30 + 15) * 4), w, 255, f, 'mm')
    o = o.resize((864, 60), Image.BOX)
    return Image.merge('RGBA', [Image.new('L', o.size, 255)] * 3 + [o])


os.makedirs(OUT, exist_ok=True)
for name, (body, lines) in (('handheld', handheld()), ('controller', controller())):
    body += strip(1487, 674, 404, 'R')
    sheet = Image.new('RGBA', (864, 792)); sheet.paste(render(body, (0, 0, 1920, 1080), (864, 486)), (0, 0)); table = []
    for piece, (tex, unit, at) in PIECES.items():
        if piece == 'BarSelect': rect, what = (968 - 276, 228 - 64.5, 968 + 276, 228 + 64.5), strip(794, 228, 352, '+')
        elif piece == 'BarDJB': rect, what = (590 - 216, 228 - 72, 590 + 216, 228 + 72), strip(480, 228, 214, '-')
        else:
            p = lines[piece]; what = line(p); xs, ys = [q[0] for q in p], [q[1] for q in p]
            w, h = (max(unit[k] * 1.5, max(v) - min(v) + 24) for k, v in enumerate((xs, ys)))
            cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2; rect = (cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2)
        im = render(what, rect, tex)
        if piece.startswith('Line') and piece != 'LineSelect': im = Image.merge('RGBA', [Image.new('L', tex, 255)] * 3 + [im.getchannel('A')])  # the game colours them
        sheet.paste(im, at); w, h = rect[2] - rect[0], rect[3] - rect[1]
        table.append('{%.1ff, %.1ff, %.3ff, %.3ff}' % ((rect[0] + w / 2) / 1.5 - 640, 360 - (rect[1] + h / 2) / 1.5, w / 1.5 / unit[0], h / 1.5 / unit[1]))
    sheet.paste(words(sys.argv[1:]), (0, 732)); open(os.path.join(OUT, name + '.rgba.zz'), 'wb').write(zlib.compress(sheet.tobytes(), 9))
    print(name, '{' + ', '.join(table) + '}')
print(list(PIECES))
