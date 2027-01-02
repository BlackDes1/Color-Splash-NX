// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// The menu's "?" page (Graphics/UI/Fld/Manual.bfres) shows the Wii U GamePad. Here it shows a handheld, or a controller
// while docked, with the buttons where the Switch has them, and the buttons this port adds: Minus, Plus and the right
// stick. The green book is moved out of the page: the Wii U's manual is not in the game's files.
// The pictures are drawn by tools/make_help_page.py and written into the game's own textures in memory, before the page
// is made from them; its lines and labels are moved by their bones. "World Map" is the game's own label: it shows it
// where Plus leaves the level.
#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string>
#include <vector>

#include "console_language.h"
#include "controller_rgba_zz.h"
#include "handheld_rgba_zz.h"
#include "platform/settings_switch.h"
#include "runtime.h"

extern "C" void imp_gx2_GX2Invalidate(Cpu* c);

namespace {
constexpr int kW = 864, kH = 486, kSheetH = 792;  // the background; below it in the sheet the pieces and the words
constexpr uint32_t kBg = 0x73D4, kBook = 0x1000, kSelectText = 0xB40, kMinus = 0xC80, kMinusText = 0xD00;
constexpr uint32_t kBlackText = 0x63B4, kWhiteText = 0x6AD4;  // colours in the materials MtpTxtBOnOff, MtpTxtWOnOff
constexpr uint32_t kBookOut = 0x7BBC, kBookIn = 0x7DE0;  // its height in the page's animations Out1 and In
constexpr uint32_t kAway = 0xC59C4000;  // -5000

using Image = std::vector<uint8_t>;  // RGBA
struct Piece { uint32_t texture, bone; int x, y; };  // in the file; its place in the sheet
// Line10, LineA, LineB, LineSelect, LineX, LineY, BarSelect, BarDJB
constexpr Piece kPieces[] = {{0x7554, 0x7C0, 656, 486}, {0x7614, 0x980, 0, 584}, {0x76D4, 0x9C0, 90, 584}, {0x7794, 0xB00, 210, 584},
                             {0x7854, 0x800, 386, 584}, {0x7914, 0xC00, 466, 584}, {0x7194, 0xAC0, 0, 486}, {0x70D4, kMinus, 368, 486}};
struct Place { float x, y, sx, sy; };
// printed by tools/make_help_page.py
constexpr Place kPlaces[2][8] = {
    {{-407.3f, 9.3f, 1.000f, 1.062f}, {307.0f, 54.3f, 1.000f, 1.000f}, {294.7f, 5.0f, 1.000f, 1.045f}, {150.3f, 146.7f, 1.000f, 1.000f}, {270.0f, 114.0f, 1.000f, 1.000f}, {225.3f, 123.3f, 1.000f, 1.000f}, {5.3f, 208.0f, 1.000f, 1.000f}, {-246.7f, 208.0f, 1.000f, 1.000f}},
    {{-317.7f, 14.7f, 1.208f, 1.000f}, {251.7f, 56.3f, 1.238f, 1.000f}, {238.7f, 6.3f, 1.071f, 1.098f}, {32.0f, 138.0f, 1.000f, 1.107f}, {213.7f, 115.3f, 1.429f, 1.000f}, {147.3f, 125.0f, 1.982f, 1.000f}, {5.3f, 208.0f, 1.000f, 1.000f}, {-246.7f, 208.0f, 1.000f, 1.000f}}};

// where the 4x4 block (x, y) is, 16 bytes each. Tile mode 2: 1D thin, 4: 2D thin; two pipes, four banks
uint32_t block_at(uint32_t x, uint32_t y, uint32_t pitch, uint32_t mode, uint32_t swizzle) {
    const auto bit = [](uint32_t v, int n) { return v >> n & 1; };
    const uint32_t in = (bit(y, 0) | bit(x, 0) << 1 | bit(x, 1) << 2 | bit(x, 2) << 3 | bit(y, 1) << 4 | bit(y, 2) << 5) * 16;
    if (mode == 2) return in + 1024 * ((x >> 3) + (pitch >> 3) * (y >> 3));
    const uint32_t pipe = ((x >> 3) ^ (y >> 3)) & 1, bank = (((y >> 5) ^ (x >> 3)) & 1) | (((y >> 4) ^ (x >> 4)) & 1) << 1;
    const uint32_t at = (pipe | bank << 1) ^ (swizzle >> 8 & 7), t = in + (8192 * ((x >> 5) + (pitch >> 5) * (y >> 4)) >> 3);
    return (t & ~0xFFu) << 3 | (at & 1) << 8 | (at >> 1) << 9 | (t & 0xFF);
}

void decode_colour(const uint8_t* b, uint8_t (*out)[4]) {  // the colour half of a BC3 block
    const int e[2] = {b[0] | b[1] << 8, b[2] | b[3] << 8};
    int p[4][3];
    for (int i = 0; i < 2; i++) p[i][0] = (e[i] >> 11) * 255 / 31, p[i][1] = (e[i] >> 5 & 63) * 255 / 63, p[i][2] = (e[i] & 31) * 255 / 31;
    for (int k = 0; k < 3; k++) p[2][k] = (2 * p[0][k] + p[1][k]) / 3, p[3][k] = (p[0][k] + 2 * p[1][k]) / 3;
    for (int i = 0; i < 16; i++)
        for (int k = 0; k < 3; k++) out[i][k] = uint8_t(p[b[4 + i / 4] >> i % 4 * 2 & 3][k]);
}

void encode_alpha(const uint8_t (*px)[4], int channel, uint8_t* b) {  // BC3's alpha half, both halves of BC5
    int lo = 255, hi = 0;
    for (int i = 0; i < 16; i++) lo = std::min<int>(lo, px[i][channel]), hi = std::max<int>(hi, px[i][channel]);
    b[0] = uint8_t(hi), b[1] = uint8_t(lo);
    uint64_t bits = 0;
    for (int i = 0; i < 16 && hi > lo; i++) {
        const int step = ((hi - px[i][channel]) * 14 + (hi - lo)) / (2 * (hi - lo));  // 0 is hi, 7 is lo
        bits |= uint64_t(step == 0 ? 0 : step == 7 ? 1 : step + 1) << 3 * i;
    }
    for (int i = 0; i < 6; i++) b[2 + i] = uint8_t(bits >> 8 * i);
}

void encode_colour(const uint8_t (*px)[4], uint8_t* b) {
    int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
    for (int i = 0; i < 16; i++)
        if (px[i][3])  // what nobody sees has no colour
            for (int k = 0; k < 3; k++) lo[k] = std::min<int>(lo[k], px[i][k]), hi[k] = std::max<int>(hi[k], px[i][k]);
    if (lo[0] > hi[0]) lo[0] = lo[1] = lo[2] = 0;
    int64_t with[3] = {};  // red and blue that fall while green rises swap their ends
    for (int i = 0; i < 16; i++)
        if (px[i][3])
            for (int k = 0; k < 3; k += 2) with[k] += (2 * px[i][k] - lo[k] - hi[k]) * (2 * px[i][1] - lo[1] - hi[1]);
    for (int k = 0; k < 3; k += 2) if (with[k] < 0) std::swap(lo[k], hi[k]);
    const auto pack = [](const int* c) { return (c[0] * 31 + 127) / 255 << 11 | (c[1] * 63 + 127) / 255 << 5 | (c[2] * 31 + 127) / 255; };
    int e0 = pack(hi), e1 = pack(lo);
    if (e0 < e1) std::swap(e0, e1);
    b[0] = uint8_t(e0), b[1] = uint8_t(e0 >> 8), b[2] = uint8_t(e1), b[3] = uint8_t(e1 >> 8);
    if (e0 == e1) {
        b[4] = b[5] = b[6] = b[7] = 0;
        return;
    }
    uint8_t shown[4][16][4];
    for (int c = 0; c < 4; c++) b[4] = b[5] = b[6] = b[7] = uint8_t(c * 0x55), decode_colour(b, shown[c]);
    for (int y = 0; y < 4; y++) b[4 + y] = 0;
    for (int i = 0; i < 16; i++) {
        int best = 0, least = 1 << 30;
        for (int c = 0; c < 4; c++) {
            int d = 0;
            for (int k = 0; k < 3; k++) d += (px[i][k] - shown[c][i][k]) * (px[i][k] - shown[c][i][k]);
            if (d < least) least = d, best = c;
        }
        b[4 + i / 4] |= uint8_t(best << i % 4 * 2);
    }
}

struct Texture {
    uint32_t w, h, format, size, mode, swizzle, pitch, data;
    explicit Texture(uint32_t t) : w(ld32(t + 8)), h(ld32(t + 12)), format(ld32(t + 0x18) & 0x3F), size(ld32(t + 0x24)), mode(ld32(t + 0x34)),
                                   swizzle(ld32(t + 0x38)), pitch(ld32(t + 0x40)), data(t + 0xB0 + ld32(t + 0xB0)) {}
    uint8_t* block(uint32_t x, uint32_t y) const { return static_cast<uint8_t*>(mem::ptr(data + block_at(x, y, pitch, mode, swizzle))); }
    // left, top, bottom: in blocks, the part that changes
    void write(Cpu* c, const Image& from, int stride, int x0, int y0, uint32_t left = 0, uint32_t top = 0, uint32_t bottom = ~0u) const {
        for (uint32_t y = top; y < std::min(bottom, (h + 3) / 4); y++)
            for (uint32_t x = left; x < (w + 3) / 4; x++) {
                uint8_t px[16][4], *b = block(x, y);
                for (uint32_t i = 0; i < 16; i++)
                    memcpy(px[i], &from[4 * ((y0 + std::min(4 * y + i / 4, h - 1)) * stride + x0 + std::min(4 * x + i % 4, w - 1))], 4);
                encode_alpha(px, format == 0x35 ? 0 : 3, b);
                if (format == 0x35) encode_alpha(px, 3, b + 8);
                else encode_colour(px, b + 8);
            }
        Cpu i = *c;
        i.r[3] = 2, i.r[4] = data, i.r[5] = size;
        imp_gx2_GX2Invalidate(&i);
    }
};

// the game's background without the GamePad: its pattern repeats every 146 pixels, so it is taken from both sides
Image clean(const Texture& bg) {
    Image o(kW * kH * 4, 255);
    for (int y = 0; y < (kH + 3) / 4; y++)
        for (int x = 0; x < kW / 4; x++) {
            uint8_t px[16][4];
            decode_colour(bg.block(x, y) + 8, px);
            for (int i = 0; i < 16; i++) if (4 * y + i / 4 < kH) memcpy(&o[4 * ((4 * y + i / 4) * kW + 4 * x + i % 4)], px[i], 3);
        }
    const Image from = o;
    for (int y = 134; y < 376; y++)
        for (int x = 196; x < 640; x++) {
            const int left = x - ((x - 196) / 146 + 1) * 146, right = std::min(x + ((639 - x) / 146 + 1) * 146, kW - 1);
            const float t = std::clamp(((x - 196) / 444.f - .35f) / .3f, 0.f, 1.f);
            const float edge = std::clamp(std::min({x - 195, 640 - x, y - 133, 376 - y}) / 6.f, 0.f, 1.f);
            for (int k = 0; k < 3; k++) {
                const float side = from[4 * (y * kW + left) + k] * (1 - t) + from[4 * (y * kW + right) + k] * t;
                uint8_t& v = o[4 * (y * kW + x) + k];
                v = uint8_t(v + (side - v) * edge + .5f);
            }
        }
    return o;
}

void lay(Image& on, const Image& sheet, int sx, int sy, int w, int h, int x, int y) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const uint8_t* s = &sheet[4 * ((sy + j) * kW + sx + i)];
            uint8_t* d = &on[4 * ((y + j) * kW + x + i)];
            for (int k = 0; k < 3; k++) d[k] = uint8_t((s[k] * s[3] + d[k] * (255 - s[3]) + 127) / 255);
        }
}

int language() {  // en fr de it es nl pt ru
    switch (console_language()) {
    case 2: case 3: case 4: case 5: return int(console_language()) - 1;
    case 8: case 9: case 10: return int(console_language()) - 3;
    default: return 0;
    }
}

void draw(Cpu* c, uint32_t file, bool docked) {
    Image sheet(kW * kSheetH * 4);
    uLongf size = sheet.size();
    const uint8_t* packed = docked ? controller_rgba_zz : handheld_rgba_zz;
    if (uncompress(sheet.data(), &size, packed, docked ? controller_rgba_zz_size : handheld_rgba_zz_size) != Z_OK || size != sheet.size()) return;
    const Texture bg(file + kBg);
    static const Image empty = clean(bg);  // once: afterwards the file has this page's picture
    Image page = empty;
    lay(page, sheet, 0, 0, kW, kH, 0, 0);
    lay(page, sheet, language() % 4 * 216, 732 + language() / 4 * 30, 216, 30, 660, 288);
    bg.write(c, page, kW, 0, 0, 48, 28, 95);
    for (size_t i = 0; i < std::size(kPieces); i++) {
        const Piece& p = kPieces[i];
        const Place& at = kPlaces[docked][i];
        Texture(file + p.texture).write(c, sheet, kW, p.x, p.y);
        const uint32_t bone = file + p.bone;
        st32(bone + 0x10, ld32(bone + 0x10) & ~0x03000000u);  // not "the scale is 1"
        stf32(bone + 0x14, at.sx), stf32(bone + 0x18, at.sy);
        stf32(bone + 0x30, at.x), stf32(bone + 0x34, at.y);
    }
    stf32(file + kSelectText + 0x30, 23), stf32(file + kSelectText + 0x34, 208);
    stf32(file + kMinusText + 0x30, 8), stf32(file + kMinusText + 0x34, 0);
    for (uint32_t k = 0; k < 12; k += 4) st32(file + kBlackText + k, ld32(file + kWhiteText + k));  // "World Map" in the other labels' colour
    for (const uint32_t y : {kBook + 0x34, kBookOut, kBookIn}) st32(file + y, kAway);
}
}  // namespace

// a layout (r28, +8 its file's name) is made from its file (r4, +0x27C the FRES in memory)
extern "C" void site_0262FF9C(Cpu* c) {
    const uint32_t name = ld32(c->r[28] + 8);
    if (!name || strcmp(reinterpret_cast<const char*>(mem::ptr(name)), "Graphics/UI/Fld/Manual.bfres")) return;
    const uint32_t file = ld32(c->r[4] + 0x27C);
    if (file < mem::kMem2Start || file > mem::kMem2End - 0xF0000 || ld32(file) != 0x46524553 || ld32(file + 12) != 0xF0000 ||
        ld32(file + kBg) != 0x46544558 || ld32(file + kBg + 8) != kW) {
        LOG("[help] the page's file is not the known one: left as it is");
        return;
    }
    static bool drawn_docked = false;
    const bool docked = switch_settings::active_mode() == switch_settings::kDocked;
    if (ld32(file + kBook + 0x34) == kAway && docked == drawn_docked) return;  // still in memory from the last time
    drawn_docked = docked;
    const auto start = std::chrono::steady_clock::now();
    draw(c, file, docked);
    LOG("[help] page drawn for %s, %d ms", docked ? "the TV" : "the handheld",
        int(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count()));
}

// the texts of the two labels that the port gives another meaning or a shorter name; 0: the game's own
uint32_t help_page_text(const char* label) {
    static const char16_t* const kMenu[] = {u"Menu", u"Menu", u"Men\u00FC", u"Menu", u"Men\u00FA", u"Menu", u"Menu", u"\u041C\u0435\u043D\u044E"};
    static const char16_t* const kMap[] = {u"World Map", u"Carte", u"Weltkarte", u"Mappa", u"Mapa", u"Kaart", u"Mapa", u"\u041A\u0430\u0440\u0442\u0430"};
    const bool menu = !strcmp(label, "MainMenu_to_Manual");
    if (!menu && strcmp(label, "MainMenu_help_Select")) return 0;
    static uint32_t copies[2] = {};
    uint32_t& copy = copies[menu];
    if (!copy) {
        const std::u16string text = menu ? kMenu[language()] : kMap[language()];
        copy = mem::runtime_alloc(uint32_t(text.size() + 1) * 2);
        for (size_t i = 0; i <= text.size(); i++) st16(copy + uint32_t(i) * 2, text[i]);
    }
    return copy;
}
