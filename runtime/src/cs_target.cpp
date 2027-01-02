// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// Choosing the enemy that a card attacks. The game counts: the first card takes the first enemy, the next card the next one.
// 0213A364 looks that number up in the attack's list of targets, both for the mark while the cards are chosen and for the
// attack itself. Here the right stick moves the mark, and each card keeps the enemy that was marked when it was put down: the
// enemy and not its number, because the numbers move up when another enemy falls.
#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "cs_controls.h"
#include "cs_options.h"

extern "C" {
void f_0213A364_orig(Cpu*);
void f_02188130_orig(Cpu*);
void f_02188334_orig(Cpu*);
void f_0218811C_orig(Cpu*);
}
extern uint32_t g_vpad_hold;  // hle/system_stubs.cpp

using namespace csopt;
namespace {
constexpr uint32_t kPhases = 0x100B5F48, kUi = 0x100B5F44, kSlide = 0x100D5A84, kPicksCards = 6;
constexpr uint32_t kTargets = 0x128, kTargetSize = 0x98, kTargetCount = 0x1130;                         // of an attack
constexpr uint32_t kUnit = 0x10, kPart = 0x20, kX = 0x30, kNumber = 0x8C;                               // of a target
constexpr uint32_t kCards = 0x168, kCard = 0x16C, kCardSize = 0x3C, kCardNumber = 0x74, kWindow = 0x1C; // of the interface
constexpr uint32_t kStep = 0x2C2C, kChooses = 2, kMarkedFor = 0x2C34;                                   // of its card page
constexpr uint32_t kAttackOfUnit = 0x3B0, kTeam = 0x3408, kEnemies = 2, kStickLeft = 0x04000000, kStickRight = 0x02000000;

struct Aim {
    std::array<uint32_t, 4> at{};  // the handles of the enemy and of its part
    bool set() const { return at[0] || at[1]; }
};
Aim g_aim;                     // for the next card, unset: the game's own choice
std::array<Aim, 16> g_cards;   // of the cards that were put down
int g_push = 0;                // the right stick was pushed: 1 to the right, -1 to the left
int g_attacks = -1, g_first = 0;  // the card that attacks, and its number at the start

uint32_t entry(uint32_t attack, uint32_t i) { return attack + kTargets + i * kTargetSize; }
uint32_t count(uint32_t attack) { return std::min(ld32(attack + kTargetCount), 27u); }
Aim aim_at(uint32_t target) { return {{ld32(target + kUnit), ld32(target + kUnit + 4), ld32(target + kPart), ld32(target + kPart + 4)}}; }
int find(uint32_t attack, const Aim& aim) {
    int unit = -1;
    for (uint32_t i = 0; aim.set() && i < count(attack); i++) {
        const Aim is = aim_at(entry(attack, i));
        if (is.at == aim.at) return int(i);
        if (unit < 0 && is.at[0] == aim.at[0] && is.at[1] == aim.at[1]) unit = int(i);
    }
    return unit;
}

// the mark is at the target i: where does the right stick move it?
int moved(uint32_t attack, int i) {
    const int push = std::exchange(g_push, 0);
    if (!push) return i;
    std::vector<int> row;
    for (uint32_t t = 0; t < count(attack); t++) row.push_back(int(t));
    std::stable_sort(row.begin(), row.end(), [&](int a, int b) { return ldf32(entry(attack, uint32_t(a)) + kX) < ldf32(entry(attack, uint32_t(b)) + kX); });
    const int n = int(row.size()), at = int(std::find(row.begin(), row.end(), i) - row.begin());
    return at == n ? i : row[size_t((at + push + n) % n)];
}
uint32_t ui() {
    const uint32_t p = ld32(kUi);
    return heap(p, 0x3000) ? p : 0;
}
}  // namespace

void cstarget::frame() {
    g_push = 0;  // a card without a target to choose did not use it
    static uint32_t before = 0;
    const uint32_t stick = cscontrols::pointer_shown() ? 0 : g_vpad_hold & (kStickLeft | kStickRight), pushed = stick & ~std::exchange(before, stick);
    const uint32_t phases = ld32(kPhases), face = ui(), window = face ? ld32(face + kWindow) : 0;
    if (!pushed || !g_choose_enemy.get() || !heap(phases) || ld32(phases + 0x64) != kPicksCards || !heap(window, 0x3000) || ld32(window + kStep) != kChooses) return;
    g_push = pushed & kStickRight ? 1 : -1;
    st32(window + kMarkedFor, ~0u);  // the game marks the enemy only when another card is chosen: now it does it again
}

extern "C" void hook_0213A364(Cpu* c) {  // the attack r3, number r4, r5 more: r3 = the place in its list
    const uint32_t attack = c->r[3], phases = ld32(kPhases), face = ui();
    if (!g_choose_enemy.get() || !face || !heap(phases)) return f_0213A364_orig(c);
    if (ld32(phases + 0x64) == kPicksCards) {
        f_0213A364_orig(c);
        const int is = find(attack, g_aim), at = is < 0 ? int(c->r[3]) : is, to = moved(attack, at);
        if (to != at) g_aim = aim_at(entry(attack, uint32_t(to)));
        c->r[3] = uint32_t(to);
        return;
    }
    const uint32_t card = ld32(face + kCard), unit = attack - kAttackOfUnit;
    if (card < g_cards.size() && card < ld32(face + kCards) && int32_t(c->r[4]) >= 0 && heap(unit, 0x3500) && ld32(unit + kTeam) != kEnemies) {
        const int number = int(ld32(face + card * kCardSize + kCardNumber)), is = find(attack, g_cards[card]);
        if (g_attacks != int(card)) g_attacks = int(card), g_first = number;
        // a card that goes on to the next enemy counts up from its own
        if (is >= 0) c->r[4] = ld32(entry(attack, uint32_t(is)) + kNumber) + uint32_t(std::max(int(c->r[4]) - g_first, 0)) - ld32(kSlide);
    }
    f_0213A364_orig(c);
}

// the cards that were put down, r3 the interface
extern "C" void hook_02188130(Cpu* c) {  // one more
    if (const uint32_t n = ld32(c->r[3] + kCards); n < g_cards.size()) g_cards[n] = g_aim;
    f_02188130_orig(c);
}
extern "C" void hook_02188334(Cpu* c) {  // the card r4 is taken back; the ones after it move up
    if (const uint32_t i = c->r[4]; i < std::min<uint32_t>(ld32(c->r[3] + kCards), g_cards.size())) std::move(g_cards.begin() + i + 1, g_cards.end(), g_cards.begin() + i);
    f_02188334_orig(c);
}
extern "C" void hook_0218811C(Cpu* c) {  // none
    g_cards.fill({});
    g_aim = {};
    g_attacks = -1;
    f_0218811C_orig(c);
}
