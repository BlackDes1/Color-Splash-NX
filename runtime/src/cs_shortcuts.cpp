// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// Shorter waits: the battle card menu, texts and the title. And the red bonus room's cards side by side.
// From Paint Splash (github.com/SomeComputerGuy/paintsplash, MPL-2.0: card_menu, fast_scene, instant_text, title_skip and
// bonus_cards.cpp), with the addresses of the European game; the code sites are in tools/recomp/colorsplash/hooks.txt.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "cs_options.h"

namespace csopt {
Switch g_fast_cards{"CS_FAST_CARDS", "gameFastCardMenu"};
Switch g_upgrades{"CS_CARD_UPGRADES", "gameCardUpgrades"};
Switch g_instant_text{"CS_INSTANT_TEXT", "gameInstantText"};
Switch g_shuffle{"CS_SHUFFLE_CARDS", "gameShuffleCards"};
Switch g_piles{"CS_CARD_PILES", "gameCardPiles"};
Switch g_title_skip{"CS_TITLE_SKIP", "gameTitleSkip", true};
Switch g_choose_enemy{"CS_CHOOSE_ENEMY", "gameChooseEnemy"};
}  // namespace csopt
using namespace csopt;

// ---- the battle card menu: while its cards and panels come, change or go, the turn and the battle's interface are updated three
// times in a frame instead of once, and the battle's clock and the interface's animations run at three times the speed. Nothing asks for a button in that time. (Paint Splash makes whole steps of the game
// without a picture there. On the Switch each of those costs as much time as it saves.)
namespace {
bool somebody_talks(Cpu* c) {
    static const uint32_t handle = mem::runtime_alloc(16);
    const uint32_t talk = ld32(0x100B5F7C), slot = heap(talk) ? ld32(talk + 24) : 0;
    if (!heap(slot) || !ld32(slot + 4)) return false;
    GuestCalls g(c);
    guest_call(c, 0x025E49EC, {handle, talk, 0});
    const uint32_t window = guest_call(c, 0x025E46E0, {handle});
    return heap(window) && guest_call(c, ld32(ld32(window + 160) + 52), {window});  // busy
}

uint32_t moving_turn(Cpu* c) {  // the player's turn while its cards and panels move, else 0
    constexpr uint32_t kPicksCards = 6, kPlayer = 3, kAsks = 2;
    const uint32_t phases = ld32(0x100B5F48), ui = ld32(0x100B5F44), window = heap(ui) ? ld32(ui + 0x1C) : 0;
    if (!heap(phases) || ld32(phases + 0x64) != kPicksCards || !heap(window, 0x3000)) return 0;
    const uint32_t turn = ld32(phases + 0x18 + 4 * kPicksCards);
    return heap(turn) && (ld32(turn + 0x10) != kPlayer || ld32(window + 0x2C2C) < kAsks) && !somebody_talks(c) ? turn : 0;
}

// how fast the animations of the interface's seven layouts run; a new one starts at 1
void animation_speed(Cpu* c, float speed) {
    static float applied = 1;
    if (speed == 1 && applied == 1) return;
    applied = speed;
    const uint32_t ui = ld32(0x100B5F44);
    if (!heap(ui, 0x3000)) return;
    GuestCalls g(c);
    for (uint32_t layout : {0x190u, 0x288u, 0x380u, 0x478u, 0x570u, 0x1D38u, 0x1E30u}) {
        const uint32_t model = guest_call(c, 0x02414B1C, {ui + layout + 0x10}), player = heap(model) ? ld32(model + 0x78) : 0;
        if (!heap(player) || !heap(ld32(player))) continue;
        for (uint32_t i = 0; i < std::min(ld32(player + 4), 4u); i++) stf32(ld32(player) + 0x100 * i + 0x68, speed);
    }
}
bool g_moves = false;
}  // namespace
bool csshortcuts::cards_move() { return g_moves; }
void csshortcuts::frame(Cpu* c) {
    static const bool log = getenv("CS_BATTLE_TIMES") && atoi(getenv("CS_BATTLE_TIMES"));  // [dev] how long the cards and panels move
    static int pictures = 0;
    uint32_t turn = g_fast_cards.get() || log ? moving_turn(c) : 0;
    if (turn) pictures++;
    else if (const int n = std::exchange(pictures, 0); n && log) LOG("[gameplay] the cards and panels moved for %d frames", n);
    g_moves = turn && g_fast_cards.get();
    animation_speed(c, g_moves ? 3.f : 1.f);
    for (int more = 0; more < 2 && g_moves && turn; more++, turn = moving_turn(c)) {
        GuestCalls g(c);
        guest_call(c, 0x02173098, {turn});
        guest_call(c, 0x02185B8C, {ld32(0x100B5F44)});
    }
}

// ---- instant text: the window writes all of a page at once, and stays as long as its letters would have taken
namespace {
constexpr uint32_t kWindow = 172, kVoice = 178, kPlace = 6404, kSpeed = 6436, kDelay = 6438, kWaits = 6448, kWaited = 6449, kAtOnce = 6452;
enum Read : uint32_t { kEnd = 0, kLetter = 1, kNewLine = 2, kNothing = 6, kNextPage = 7, kScript = 8, kButton = 9, kPageButton = 10, kQuestion = 11, kCloses = 12, kAnyButton = 13 };
bool g_writes = false, g_spoke = false;
int g_time = 0, g_delay = 1;
uint32_t g_place = 0;
int16_t half(uint32_t at) { return int16_t(ld16(at)); }
}  // namespace

extern "C" void site_025E97E4(Cpu* c) {  // a text starts, r29
    const uint32_t text = c->r[29], window = ld32(text + kWindow);
    const bool film = window == 17 || window == 40 || window == 41;  // songs, the dance, the ending
    g_writes = g_instant_text.get() && !film && half(text + kDelay) <= 1;
    g_spoke = false;
    g_time = 0;
    g_delay = 1;
    g_place = ld16(text + kPlace);
    if (g_writes) st8(text + kAtOnce, 1);
}
extern "C" void site_025E983C(Cpu* c) {  // r3 what was read, r7 the speed
    if (!g_writes) return;
    const uint32_t text = c->r[29], read = c->r[3];
    const int speed = int(c->r[7]);
    const bool waits = ld8(0x1008AB14 + ld32(text + kWindow) * 48 + 27);
    g_time += g_delay - 1;
    if (g_time && (read == kNextPage || read == kCloses || (!waits && (read == kEnd || read == kScript)))) {
        st16(text + kPlace, g_place);
        st16(text + kDelay, std::min(g_time + 1, 0x7FFF));
        st16(text + kSpeed, 1);
        st8(text + kAtOnce, 0);
        g_writes = false;
        c->r[3] = kNothing;
        c->r[7] = 1;
        return;
    }
    if (read == kButton || read == kPageButton || read == kQuestion || read == kAnyButton || (waits && read == kEnd)) st8(text + kWaits, ld8(text + kWaited));
    if (read != kNewLine && (speed || (read != kLetter && read != kNothing))) g_time++;
    g_delay = std::max<int>(half(text + kDelay), 1);
    g_place = ld16(text + kPlace);
}
extern "C" void site_025E8F54(Cpu* c) {  // r7: the voice of a letter, heard once for a text
    if (g_writes && g_spoke) c->r[7] = 0;
    g_spoke = true;
}

// ---- title: A goes to the end of its animation, straight to "Press A"; the next press starts the game
namespace {
constexpr uint32_t kA = 0x100;
bool g_skips = false, g_starts = false;

void to_end(Cpu* c, uint32_t model, uint32_t track) {
    const uint32_t player = model ? ld32(model + 0x78) : 0;
    if (!player) return;
    guest_call(c, 0x023585CC, {player, track});  // its last picture
    const double last = c->f[1].ps0;
    if (ldf32(ld32(player) + track * 0x100 + 0x48) >= last) return;  // once: going there again would keep it from ending
    c->f[1].ps0 = c->f[1].ps1 = last;
    guest_call(c, 0x023585AC, {player, track});
}
}  // namespace

extern "C" void site_02440378(Cpu* c) {  // r31 the title, r11 its step
    enum Step : uint32_t { kPrepares = 1, kLoads = 5, kLogoComes = 8, kColoursCome = 9, kTextsCome = 10, kWaitsForA = 11 };
    constexpr uint32_t kLogo = 0, kCopyright = 2;
    const uint32_t title = c->r[31], at = c->r[11], pad = ld32(0x100B5EDC);
    if (at != kPrepares && (at < kLoads || at > kWaitsForA)) {
        g_skips = g_starts = false;
        return;
    }
    if (!g_title_skip.get()) return;
    GuestCalls g(c);
    const auto ended = [&](uint32_t track) { return guest_call(c, 0x026321A8, {title + 0x50, track}) != 0; };
    const bool texts = at == kTextsCome || at == kWaitsForA, waits = texts && ended(kLogo) && ended(kCopyright);
    if (pad && guest_call(c, ld32(ld32(pad) + 0x1C), {pad}) & kA) (waits || g_skips ? g_starts : g_skips) = true;
    if (!g_skips || waits) return;
    if (at == kColoursCome) return to_end(c, ld32(title + 0x164), 0);
    if (at != kLogoComes && !texts) return;
    const uint32_t layout = guest_call(c, 0x02414B1C, {title + 0x60});
    to_end(c, layout, kLogo);
    if (texts) to_end(c, layout, kCopyright);
}
extern "C" void site_0243FC80(Cpu* c) {  // r3: the pressed buttons. A press while the texts still come in counts as well
    if (g_starts) c->r[3] |= kA;
}

// ---- the red bonus room: a won card that would land on another one goes to the next free place
extern "C" void site_022C3DFC(Cpu* c) {  // r31 what is wanted, r30 the new item, f1 its x
    constexpr float kApart = 2.2f, kPlaces[] = {0, -4.5f, 4.5f, -9, 9};
    const auto is_card = [](uint32_t name) { return !strncmp(text_at(name), "PNL_", 4); };
    const uint32_t progress = ld32(0x100B5F54), items = ld32(0x100B5F18), self = c->r[30];
    if (!heap(progress) || strcmp(text_at(progress + 0x10), "Fld_DR_RedRoom") || !is_card(ld32(c->r[31] + 8)) || !heap(items)) return;
    const uint32_t list = ld32(items + 0xC), count = heap(list) ? std::min(ld32(items + 0x10), 512u) : 0;
    const auto taken = [&](float x) {
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t node = ld32(list + 4 * i), item = heap(node) ? ld32(node) : 0;
            if (!heap(item) || item == self) continue;
            const uint32_t data = ld32(item + 0x9A4);
            if (heap(data) && is_card(ld32(data)) && std::abs(float(ldf32(item + 0x288)) - x) < kApart) return true;
        }
        return false;
    };
    const float x = float(c->f[1].ps0);
    const float* best = nullptr;
    for (const float& p : kPlaces)
        if ((!best || std::abs(p - x) < std::abs(*best - x)) && !taken(p)) best = &p;
    if (best) c->f[1].ps0 = c->f[1].ps1 = *best;
    LOG("[gameplay] bonus card at %.1f, wanted %.1f", float(c->f[1].ps0), x);
}
