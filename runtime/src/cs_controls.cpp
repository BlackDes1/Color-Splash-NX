// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// Buttons for what the Wii U game does with the pen, so that a docked Switch reaches everything. The guest addresses,
// the conditions and the idea are Project-Lumen-Etherion's (runtime/src/pmcs_controls.cpp, pmcs_shop.cpp,
// tools/build_pmcs.py, MPL-2.0); the code sites are in tools/recomp/colorsplash/hooks.txt.
//   Plus            in a level that is cleared: back to the world map; on the world map: opens the menu, and closes it
//   short Minus     opens the menu in a level and on the world map, and closes it
//   in the menu     left stick or d-pad moves a pointer, A touches (hold: drag), ZL / ZR turn over the cards
//   thing shop      the same pointer
//   anywhere        right stick click switches the pointer on and off, for a touch-only place this file does not know
//   cutting out     right stick moves the scissors; A puts a card into the picture and paints it
// The touch screen works at the same time, everywhere, as the GamePad's did (the game itself takes the pen in every battle
// control mode). It hides the pointer until a button or the left stick is used again.
#include "cs_controls.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <iterator>

#include "gfx/renderer.h"
#include "imgui.h"
#include "input.h"
#include "overlay/extensions.h"

extern "C" {
void f_022B26E4(Cpu*);
void f_022B2734(Cpu*);
void f_0231348C_orig(Cpu*);
void f_024274C0(Cpu*);
}

namespace {
constexpr float kWidth = 1280, kHeight = 720;  // the GamePad picture's own units

// from the game's main thread to the thread that reads the pad and back, in rendered frames
std::atomic<uint64_t> g_menu_until{0}, g_worldmap_until{0}, g_world_seen{0}, g_world_until{0}, g_shop_until{0},
    g_battle_touch_until{0}, g_scissors_until{0};
std::atomic<bool> g_world_menu{false};
std::atomic<int> g_turn{0};             // ZL / ZR in the menu
std::atomic<uint32_t> g_scissors{0};    // where the scissors are: 0, or pack()
std::atomic<uint32_t> g_pointer{0};     // for the drawing: 0 = hidden, or pack(); bit 30 = touching
bool g_card_hand = false, g_stroke = false;  // main thread only
uint32_t g_menu_cards = 0;                   // the menu's page of cards, while the menu is open; main thread only

uint32_t pack(float x, float y) { return 0x80000000u | uint32_t(y) << 12 | uint32_t(x); }
float px(uint32_t p) { return float(p & 0xFFF); }
float py(uint32_t p) { return float(p >> 12 & 0xFFF); }

enum class Field { Blocked, Ready, Menu };
Field field() {
    const uint32_t f = ld32(0x100B5EEC);
    if (!f || ld8(f + 0x68) || !ld8(f + 0x54)) return Field::Blocked;  // +0x68: the level behind the title
    switch (ld32(f + 0x38)) {
    case 11: return Field::Ready;
    case 29: case 30: return Field::Menu;
    default: return Field::Blocked;
    }
}

void touch(uint32_t status, float x, float y) {
    for (uint32_t at : {0x52u, 0x5Au, 0x62u}) {  // as VPADRead writes a finger on the screen
        st16(status + at, uint16_t(92.f + std::ceil(3883.f * x / kWidth)));
        st16(status + at + 2, uint16_t(3841.f - std::ceil(3694.f * y / kHeight)));
        st16(status + at + 4, 1);
        st16(status + at + 6, 0);
    }
}

void drop_buttons(uint32_t status, uint32_t bits) {
    for (uint32_t at : {0u, 4u, 8u}) st32(status + at, ld32(status + at) & ~bits);
}

// the d-pad jumps between the menu's tabs, a row of cards and the buttons at the bottom
void jump(float& x, float& y, int dx, int dy) {
    static const float tabs[] = {58, 308, 658, 1010, 1232}, cards[] = {155, 330, 495, 660, 820, 980, 1140},
                       bottom[] = {150, 640, 1040};
    static const float rows[] = {46, 380, 675};
    int row = y < 100 ? 0 : y > 605 ? 2 : 1;
    if (dy) y = rows[row = std::clamp(row + dy, 0, 2)];
    const float* points = row == 0 ? tabs : row == 1 ? cards : bottom;
    const int n = row == 0 ? int(std::size(tabs)) : row == 1 ? int(std::size(cards)) : int(std::size(bottom));
    int best = 0;
    for (int i = 1; i < n; i++)
        if (std::abs(x - points[i]) < std::abs(x - points[best])) best = i;
    x = points[std::clamp(best + dx, 0, n - 1)];
}

// a stick's step for this frame: nothing in the middle, `speed` units a frame at the edge
float stick(float ax, float ay, float speed) {
    const float m = std::hypot(ax, ay);
    return m > .18f ? speed * (std::min(m, 1.f) - .18f) / (.82f * m) : 0;
}
}  // namespace

// ---- called at the end of VPADRead with the state the game gets
void cscontrols::pad(uint32_t status) {
    using namespace input;
    static uint64_t last = 0, repeat = 0;
    static float x = 640, y = 360;
    static bool everywhere = false, shown = false, finger_last = false, waking = false;
    const uint64_t frame = render::frame_count();
    if (!frame) return;
    const uint32_t trigger = ld32(status + 4);
    const Field where = field();
    if (where != Field::Blocked) g_world_menu = false;
    if (where != Field::Ready) g_menu_until = 0, g_worldmap_until = 0;
    const bool world = where == Field::Blocked && frame <= g_world_seen.load();

    const uint32_t menu = ld32(0x100B5F6C);
    if (g_world_menu && (!menu || !ld32(menu) || !ld8(menu + 0x24))) g_world_menu = false;
    // +0x25 to +0x27: a script opened it for a choice, as when a 100th card must take another one's place
    const bool in_menu = menu && ld32(menu) == 2 && (where == Field::Menu || g_world_menu || ld32(menu + 0x24) & 0xFFFFFF);
    if (!in_menu) g_menu_cards = 0;
    const bool question = g_menu_cards && ld8(g_menu_cards + 0x438);  // "trash this card?" takes the d-pad, A and B

    if (in_menu) {  // Plus or short Minus leaves the menu as B does
        for (uint32_t at : {0u, 4u, 8u})
            if (const uint32_t v = ld32(status + at); v & (kPlus | kMinus))
                st32(status + at, (v & ~(kPlus | kMinus)) | kB);
    } else {
        if (trigger & kPlus) {
            if (where == Field::Ready) g_worldmap_until = frame + 3;
            else if (world) g_world_until = frame + 3;
        }
        if (trigger & kMinus) {
            if (where == Field::Ready) g_menu_until = frame + 3;
            else if (world) g_world_until = frame + 3;
        }
    }
    // Minus is handled by the port (short: Game Menu, hold: Settings Overlay) and must never toggle TV/GamePad mode.
    drop_buttons(status, kMinus);

    if (trigger & kStickR) everywhere = !everywhere;
    const bool finger = ld16(status + 0x56) != 0;
    if (finger) finger_last = true;
    else if (finger_last && trigger) finger_last = false, waking = trigger & kA;
    if (!everywhere && !finger && card_pad(status)) {
        g_worldmap_until = 0;
        shown = false;
        g_pointer = 0;
        return;
    }
    const float dt = float(std::min<uint64_t>(frame - last, 3));
    g_turn = 0;
    if (((in_menu && !question) || everywhere || frame <= g_shop_until.load() || frame <= g_battle_touch_until.load()) && !finger) {
        if (!shown) x = in_menu ? 658 : 640, y = in_menu ? 46 : 360, repeat = 0;
        shown = true;
        last = frame;
        const uint32_t held = ld32(status);
        if (!(held & kA)) waking = false;  // an A that only brings the pointer back does not touch where nobody saw it
        const int dx = !!(held & kRight) - !!(held & kLeft), dy = !!(held & kDown) - !!(held & kUp);
        if (!dx && !dy) repeat = 0;
        else if (!repeat && in_menu && dy < 0 && y > 100 && held & kA) x = 1208, y = 200;  // a dragged card: to the trash can
        else if (!repeat && in_menu) jump(x, y, dx, dy), repeat = frame + 15;
        else if (frame >= repeat) x += dt * 8 * dx, y += dt * 8 * dy;
        const float lx = ldf32(status + 0x0C), ly = ldf32(status + 0x10), step = stick(lx, ly, 20.f * dt);
        x = std::clamp(x + step * lx, 0.f, kWidth - 1);
        y = std::clamp(y - step * ly, 0.f, kHeight - 1);
        const bool down = (held & kA) && !waking;
        if (in_menu && !down) g_turn = !!(held & kZR) - !!(held & kZL);
        // the pointer has these now: the game must not act on them as well
        drop_buttons(status, kA | kUp | kDown | kLeft | kRight | kStickR | 0x78000000u);  // 0x78..: the left stick as buttons
        stf32(status + 0x0C, 0), stf32(status + 0x10, 0);
        if (down) touch(status, x, y);
        g_pointer = finger_last ? 0 : pack(x, y) | (down ? 0x40000000u : 0);
        return;
    }
    if (!finger && !question) shown = false;
    g_pointer = 0;

    // the scissors follow the pen: put it a little ahead of them
    const uint32_t at = g_scissors.load();
    const float rx = ldf32(status + 0x14), ry = ldf32(status + 0x18), step = stick(rx, ry, 11.f * dt);
    if (finger || !at || frame > g_scissors_until.load() || step == 0) {
        last = frame;
        return;
    }
    static float cx = 0, cy = 0;
    static uint64_t cut = 0;
    if (frame - cut > 3) cx = px(at), cy = py(at);
    cut = last = frame;
    // no further ahead than 24 units, or a corner overshoots
    cx = std::clamp(px(at) + std::clamp(cx - px(at), -24.f, 24.f) + step * rx, 0.f, kWidth - 1);
    cy = std::clamp(py(at) + std::clamp(cy - py(at), -24.f, 24.f) - step * ry, 0.f, kHeight - 1);
    touch(status, cx, cy);
}

// ---- the menu & world map: places that ask whether the pen is on "Open Menu" or "World Map". r3 = the answer, r31 = the level.
// The button is given to the game's own check as a press of the GamePad's, and only while the game would take one: not in a
// talk, not where a script has switched it off (DisableMenu, DisableMapEscape), and the world map only in a level that is
// cleared. Leaving in the middle of the story saves a state that the level cannot continue from (issue #4).
static void press_gamepad_button(Cpu* c, std::atomic<uint64_t>& requested, uint32_t button, void (*check)(Cpu*)) {
    const uint64_t until = requested.load();
    if (c->r[3] || !until || render::frame_count() > until || field() != Field::Ready) return;
    const uint32_t mario = ld32(ld32(ld32(ld32(0x100B5EF0) + 0x0C)) + 4);
    // +0xD18: Mario's buttons, there +0x14 the ones that are off in this frame; +0xC96 and +0xC97: the menu is off
    if (!mario || ld32(mario + 0xD18 + 0x14) & button || ld16(mario + 0xC96)) return;
    requested = 0;
    // after a tap with the pen Mario stops in a pose of his own: the check wants its flag as well as the button
    const uint32_t pose = ld32(mario + 0x97C), pressed = ld32(mario + 0xB44);
    st32(mario + 0x97C, pose | 0x80);
    st32(mario + 0xB44, pressed | button);
    c->r[3] = c->r[31];
    check(c);
    st32(mario + 0x97C, pose);
    st32(mario + 0xB44, pressed);
}
extern "C" void site_022B37CC(Cpu* c) { press_gamepad_button(c, g_menu_until, 0x80, f_022B26E4); }
extern "C" void site_022B3830(Cpu* c) { press_gamepad_button(c, g_worldmap_until, 0x100, f_022B2734); }
void cscontrols::battle_card_tick() {
    const uint32_t p0 = ld32(0x100B5F60u);
    const uint32_t p1 = p0 ? ld32(p0 + 0x10u) : 0;
    const uint32_t cfg = p1 ? ld32(p1) : 0;
    // Battle control modes: 0 = Basic + Touch, 1 = Basic + Buttons, 2 = Advanced + Touch.
    // In touch-only modes (0 or 2), show the virtual pointer automatically so docked controllers are never stuck.
    if (cfg && ld32(cfg + 8u) != 1u) g_battle_touch_until = render::frame_count() + 3;
}
extern "C" void site_0265D938(Cpu* c) {
    const uint64_t frame = render::frame_count(), until = g_world_until.exchange(0);
    g_world_seen = frame + 3;
    if (until && frame <= until) c->r[3] = 1;
}
extern "C" void site_0265D980(Cpu*) {  // the world map's menu opens
    g_world_seen = 0;
    g_world_menu = true;
}

// ---- the menu's cards: r31 + 0x18 the hand; 024274C0 (hand, card, 1) selects as the d-pad does in battle
extern "C" void site_0241F58C(Cpu* c) {
    g_menu_cards = c->r[31];
    static int previous = 0;
    static uint64_t next = 0;
    const int turn = g_turn.load();
    const uint64_t frame = render::frame_count();
    const bool fresh = turn != previous;
    previous = turn;
    if (!turn || (!fresh && frame < next)) return;
    next = frame + (fresh ? 12 : 4);
    const uint32_t hand = c->r[31] + 0x18, begin = ld32(hand + 4);
    if (!begin || ld32(hand + 8) <= begin || ld32(hand + 0x130) || ~ld32(hand + 0x138) || ~ld32(hand + 0x134)) return;
    const Cpu saved = *c;
    c->r[1] -= 0x40;
    st32(c->r[1], saved.r[1]);
    c->r[3] = hand, c->r[4] = ld32(hand + 0x5C) + turn, c->r[5] = 1;
    f_024274C0(c);
    *c = saved;
}

// ---- cutting out (TraceMain): state 2 waits for the pen, 3 cuts; the scissors' place is at +0xC2C
extern "C" void hook_0231348C(Cpu* c) {
    const uint32_t self = c->r[3], state = ld32(self + 12);
    const float x = ldf32(self + 0xC2C), y = ldf32(self + 0xC30);
    const bool on = (state == 2 || state == 3) && x >= 0 && x <= kWidth && y >= 0 && y <= kHeight;
    g_scissors = on ? pack(std::min(x, kWidth - 1), std::min(y, kHeight - 1)) : 0;
    if (on) g_scissors_until = render::frame_count() + 3;
    f_0231348C_orig(c);
}

// ---- a card into the cut-out picture (r31 the panel). Its hand takes buttons only in battle layout 1: as if it were
extern "C" void site_0243030C(Cpu*) { g_card_hand = true; }
extern "C" void site_02430310(Cpu*) { g_card_hand = false; }
extern "C" void site_0242C1E4(Cpu* c) {
    if (g_card_hand && c->r[0] == 4) c->r[0] = 1;
}
// r0 = the card the pen dropped, or -1; r27 = the buttons pressed. A does what the drop at 0242A6A0 does
extern "C" void site_024304C0(Cpu* c) {
    const uint32_t hand = c->r[31] + 0x18, card = ld32(hand + 0x58), begin = ld32(hand + 4), end = ld32(hand + 8);
    if (~c->r[0] || (c->r[27] & 0x300) != 0x100 || !begin || end <= begin || card >= (end - begin) / 4 ||
        card != ld32(hand + 0x5C)) return;
    st8(ld32(begin + 4 * card) + 0x11F, 1);
    st32(hand + 0x138, card);
    c->r[0] = card;
}
// ---- painting it: one press of A keeps the brush on the card until the paint is used
extern "C" void site_024308F8(Cpu* c) {
    st8(c->r[31] + 0x990, 0);
    g_stroke = false;
}
extern "C" void site_02430AC4(Cpu* c) {  // cr2 set = the pen did not touch just now
    if (!c->cr[2]) g_stroke = false;     // it did: the pen paints
    else if (c->r[27] & 0x100) {
        g_stroke = true;
        st8(c->r[31] + 0x990, 1);
    }
}
extern "C" void site_02430B5C(Cpu* c) { if (g_stroke) c->cr[2] = 0; }  // cr2 set = the pen is up
extern "C" void site_02430BB0(Cpu* c) { if (g_stroke) c->cr[2] = 0; }  // cr2 set = the pen is beside the card
// the splashes appear at the pen: at the middle of the card instead
static void splash_x(Cpu* c) { if (g_stroke) c->f[1].ps0 = c->f[1].ps1 = ldf32(0x10046990) + ldf32(c->r[31] + 0x290); }
static void splash_y(Cpu* c) { if (g_stroke) c->f[1].ps0 = c->f[1].ps1 = ldf32(0x10046994) - ldf32(c->r[31] + 0x294); }
extern "C" void site_02430CC0(Cpu* c) { splash_x(c); }
extern "C" void site_02430CD4(Cpu* c) { splash_y(c); }
extern "C" void site_02431098(Cpu* c) { splash_x(c); }
extern "C" void site_024310AC(Cpu* c) { splash_y(c); }

bool cscontrols::pointer_shown() { return g_pointer.load(std::memory_order_relaxed) != 0; }
void cscontrols::show_pointer() { g_shop_until = render::frame_count() + 3; }

// ---- the thing shop's update (r31): states 30 to 91 are its list and its question
extern "C" void site_026299D4(Cpu* c) {
    const uint32_t state = ld32(c->r[31] + 0x38);
    if (state >= 30 && state <= 91) cscontrols::show_pointer();
}

// ---- a battle tutorial turns "Advanced + Touch" (2) back into "Basic + Touch" (0): into "Basic + Buttons" (1)
extern "C" void site_02186944(Cpu* c) {
    if (c->r[8] != 2) return;
    st32(c->r[5] + 8, 1);
    c->r[8] = 1;
}

// ---- end of the movie's sound: with both voices gone nothing frees the ring buffer, which the player waits for
extern "C" void site_024350F4(Cpu* c) {
    const uint32_t ax = ld32(c->r[30] + 0xB0);
    if (ld8(ax + 0x40) == 4 && !ld32(ax + 0x2C) && !ld32(ax + 0x30)) c->r[10] = 1;
}

void cscontrols::add_pointer_layer() {
    overlay::ext::add_frame_layer({[](std::string&) { return g_pointer.load() != 0; }, [](float w, float h) {
        const uint32_t p = g_pointer.load();
        if (!p) return false;
        const ImVec2 at(px(p) * w / kWidth, py(p) * h / kHeight);
        const float r = h / kHeight * (p & 0x40000000u ? 11.f : 15.f);
        ImDrawList* list = ImGui::GetForegroundDrawList();
        list->AddCircleFilled(at, r, IM_COL32(255, 255, 255, 90));
        list->AddCircle(at, r, IM_COL32(20, 20, 20, 255), 0, r * .45f);
        list->AddCircle(at, r, IM_COL32(255, 200, 40, 255), 0, r * .22f);
        return false;
    }});
}
