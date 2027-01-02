// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// Buttons for the two places outside battles where the Wii U game wants cards dragged with the pen: selling at Prisma
// Cardware and giving cards to the museum. The guest addresses, the conditions and the idea are Project-Lumen-Etherion's
// (runtime/src/pmcs_shop.cpp, tools/pmcs_patches.py, MPL-2.0); the code sites are in tools/recomp/colorsplash/hooks.txt.
//   d-pad / left stick  the card, L / R (also ZL / ZR) several cards further
//   A                   puts the card into the tray or the frame; in the museum's frame: paints it
//   B                   takes the last card out of the tray, or the card out of the frame; nothing there: leaves
//   Plus / X            sells, Y sorts
// The pen works as before. The pointer (right stick click) takes the buttons while it is shown.
#include "cs_controls.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "gfx/renderer.h"
#include "input.h"

extern "C" {
void f_024274C0(Cpu*);
void f_0242C0B8(Cpu*);
}

namespace {
using namespace input;
constexpr uint32_t kDirections = kLeft | kRight, kFar = kL | kR, kNone = ~0u;
std::atomic<uint64_t> g_until{0};             // a card screen waits for a choice until this frame
std::atomic<uint32_t> g_keys{0}, g_held{0};   // pressed since the screen's last update, and held now
uint32_t g_hand = 0, g_take = 0, g_previous = 0;  // main thread only, as all below
uint64_t g_next = 0;

// the cards: +4 begin and +8 end of the list, +0x24 and +0x28 of the ones in the tray, +0x5C the selected one
struct Hand {
    uint32_t h, cards, tray;
    int count, placed;
    explicit Hand(uint32_t hand) : h(hand), cards(ld32(h + 4)), tray(ld32(h + 0x24)), count(size(cards, ld32(h + 8))),
                                   placed(size(tray, ld32(h + 0x28))) {}
    static int size(uint32_t begin, uint32_t end) { return begin && end > begin && end - begin <= 99 * 4 ? int((end - begin) / 4) : 0; }
    int selected() const { return int(ld32(h + 0x5C)); }
    uint32_t card(int i) const { return i >= 0 && i < count ? ld32(cards + 4 * i) : 0; }
    bool free(int i) const {  // in the hand, neither in the tray nor moving
        const uint32_t p = card(i);
        return p && !ld32(p + 0x120) && ld32(p + 0xF4) == kNone;
    }
    void call(Cpu* c, void (*f)(Cpu*), uint32_t i) const {
        const Cpu saved = *c;
        c->r[1] -= 0x40;
        st32(c->r[1], saved.r[1]);
        c->r[3] = h, c->r[4] = i, c->r[5] = 1;
        f(c);
        *c = saved;
    }
    void select(Cpu* c, int i) const {
        call(c, f_024274C0, uint32_t(i));
        stf32(h + 0xBC, 0);
    }
    void move(Cpu* c, uint32_t keys, int far) const {
        const uint32_t dir = (keys | g_held.load()) & (kDirections | kFar);
        const uint64_t frame = render::frame_count();
        const bool fresh = dir != g_previous;
        g_previous = dir;
        if (!dir || (!fresh && frame < g_next && !(keys & dir))) return;
        g_next = frame + (fresh ? 12 : 5);
        const int step = dir & (kLeft | kL) ? -1 : 1;
        int target = selected(), left = dir & kFar ? far : 1;
        for (int i = target + step; i >= 0 && i < count && left; i += step)
            if (free(i)) target = i, left--;
        if (target != selected()) select(c, target);
    }
};

void forget() {
    g_keys = 0, g_held = 0;
    g_previous = g_take = 0;
}
void listen(uint32_t hand) {  // the screen with this hand of cards waits for a choice now; 0: no screen does
    const uint64_t frame = render::frame_count();
    if (hand != g_hand || frame > g_until.load() + 1) forget();
    g_hand = hand;
    g_until = hand ? frame + 3 : 0;
}
}  // namespace

// the pad for a card screen: true when it took the buttons
bool cscontrols::card_pad(uint32_t status) {
    if (render::frame_count() > g_until.load()) return false;
    uint32_t held = ld32(status), dir = held & (kDirections | kFar);
    if (held & kZL) dir |= kL;
    if (held & kZR) dir |= kR;
    if (const float x = ldf32(status + 0x0C); !dir && std::abs(x) > .5f) dir = x > 0 ? kRight : kLeft;
    g_held = dir;
    g_keys |= ld32(status + 4) & (kDirections | kFar | kA | kB | kX | kY | kPlus);
    for (uint32_t at : {0u, 4u, 8u})  // 0x78..: the left stick as buttons
        st32(status + at, ld32(status + at) & ~(kDirections | kFar | kUp | kDown | kZL | kZR | kA | kB | kX | kY | kPlus | 0x78000000u));
    stf32(status + 0x0C, 0), stf32(status + 0x10, 0);
    return true;
}

// ---- Prisma Cardware (r31, its state at +0x38): 14 waits for cards to sell, 13 comes before it
extern "C" void site_02622070(Cpu* c) {
    const uint32_t state = ld32(c->r[31] + 0x38);
    if (state == 13 || state == 14) listen(ld32(c->r[31] + 0x58));
    else if (g_hand && g_hand == ld32(c->r[31] + 0x58)) listen(0);
    if (state != 14) g_keys = 0;
}
// state 14, after the pen and before the screen's own buttons
extern "C" void site_02623AB4(Cpu* c) {
    g_take = 0;
    const uint32_t shop = c->r[31], keys = g_keys.exchange(0), screen = ld32(shop + 0x54);
    if (!g_hand || g_hand != ld32(shop + 0x58) || !screen || ld32(g_hand + 0x68) != 5 || ld8(g_hand + 0x273)) return;
    if (ld32(screen + 0xDC) & 0xF8 || ld32(g_hand + 0x58) != kNone) return;  // a button or a card is on its way
    const Hand hand(g_hand);
    if (!hand.count) return;
    c->r[27] &= ~0x200u;  // the game's own B empties the whole tray
    const auto press = [&](uint32_t button) {  // one of the screen's buttons, as if the pen had pressed it
        if (!(ld32(screen + 0xE0) & button)) st32(screen + 0xDC, ld32(screen + 0xDC) | button);
    };
    if (!hand.free(hand.selected())) {  // it went into the tray: the nearest one
        const int from = std::clamp(hand.selected(), 0, hand.count - 1);
        for (int d = 1; d < hand.count; d++) {
            const int i = hand.free(from + d) ? from + d : hand.free(from - d) ? from - d : -1;
            if (i < 0) continue;
            hand.select(c, i);
            break;
        }
    }
    if (keys & kB) {
        if (hand.placed) g_take = ld32(hand.tray + 4 * (hand.placed - 1));
        else press(0x10);
    } else if (keys & (kPlus | kX)) {
        if (hand.placed) press(0x20);
    } else if (keys & kY) press(0x80);
    else if (keys & kA) {
        if (hand.free(hand.selected())) hand.call(c, f_0242C0B8, 0);  // with the game's checks: can it be sold, is there room
    } else hand.move(c, keys, 7);
}
// r3 = the card in the tray that the pen touched, or -1
extern "C" void site_02624020(Cpu* c) {
    const uint32_t take = g_take;
    g_take = 0;
    if (!take || !g_hand) return;
    const Hand hand(g_hand);
    for (int i = 0; i < hand.count; i++)
        if (hand.card(i) == take && ld32(take + 0x120) == 1) c->r[3] = i;
}

// ---- the museum (r31, its state at +0x38, its hand at +0x70): 0xA waits outside, 0x19A for a card, 0x19B has one in the
// frame, the others from 0x14 on are its lists and pages, which know only the pen
extern "C" void site_025F4A78(Cpu* c) {
    const uint32_t state = ld32(c->r[31] + 0x38), hand = ld32(c->r[31] + 0x70);
    if (state == 0x19A || state == 0x19B) listen(hand);
    else {
        if (g_hand && g_hand == hand) listen(0);
        if (state >= 0x14) cscontrols::show_pointer();
    }
}
// 0x19A after the pen; r24 = the buttons pressed, 0x200 is B
extern "C" void site_025F9D24(Cpu* c) {
    const uint32_t h = ld32(c->r[31] + 0x70), keys = g_keys.exchange(0);
    if (!h || h != g_hand || ld32(h + 0x138) != kNone) return;
    if (keys & kB) {
        c->r[24] |= 0x200;
        return;
    }
    if (ld8(h + 0x6C) || ld8(h + 0x273)) return;
    const Hand hand(h);
    const int i = hand.selected();
    if (keys & kA && hand.free(i)) {
        hand.call(c, f_0242C0B8, 0);  // does the museum take it?
        if (ld32(h + 0x58) != uint32_t(i)) return;
        st32(h + 0x58, kNone);
        st32(h + 0x138, uint32_t(i));
        st8(hand.card(i) + 0x11F, 1);
    } else if (!(keys & kA)) hand.move(c, keys, 5);
}
// 0x19B: r31 + 0x13C the card in the frame
extern "C" void site_025FA208(Cpu* c) {
    const uint32_t h = ld32(c->r[31] + 0x70), keys = g_keys.exchange(0), i = ld32(c->r[31] + 0x13C);
    if (!h || h != g_hand || i != ld32(h + 0x138)) return;
    const Hand hand(h);
    if (!hand.card(int(i))) return;
    if (keys & kB) {
        st32(h + 0x58, kNone);
        st32(h + 0x138, kNone);
    } else if (keys & kA) {
        st32(c->r[31] + 0x140, i);
        st8(hand.card(int(i)) + 0x11F, 1);
        st32(h + 0x58, i);
    }
}

// ---- the texts of the two buttons, r27, before they are measured: their Wii U buttons in front (the game's font has them).
// r1 + 0x28 the text, r3 its length, r31 the font (0: the one with the buttons), f29 the width it is squeezed into
extern "C" void site_02633C1C(Cpu* c) {
    static const uint16_t sell[] = {0xE045, ' ', '/', ' ', 0xE002, ' '}, sort[] = {0xE003, ' '};  // Plus / X; Y
    const bool sorts = c->r[27] == 0x10090C28;
    if (!sorts && c->r[27] != 0x10090BBC) return;
    const uint32_t text = c->r[1] + 0x28, length = c->r[3], more = sorts ? 2 : 6;
    if (!length || length >= 128 - more || ld16(text + 2 * length)) return;
    for (int i = int(length); i >= 0; i--) st16(text + 2 * (i + more), ld16(text + 2 * i));
    for (uint32_t i = 0; i < more; i++) st16(text + 2 * i, (sorts ? sort : sell)[i]);
    c->r[3] = length + more;
    c->r[31] = 0;
    c->f[29].ps0 = c->f[29].ps1 = sorts ? 152 : 208;
}
