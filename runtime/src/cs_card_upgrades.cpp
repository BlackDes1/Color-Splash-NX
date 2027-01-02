// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// Card upgrades: with 99 cards, a better card takes the place of its weakest weaker version. The card shop asks first and
// pays for the old one. From Paint Splash (github.com/SomeComputerGuy/paintsplash, MPL-2.0, card_upgrades.cpp), with the
// addresses of the European game; the code sites are in tools/recomp/colorsplash/hooks.txt.
#include <algorithm>
#include <cstring>
#include <utility>
#include <iterator>
#include <map>

#include "console_language.h"
#include "cs_options.h"

extern "C" void f_022C76A4_orig(Cpu*);

using namespace csopt;
namespace {
constexpr uint32_t kSlots = 99, kCoins = 0xFC, kDeck = 0x118, kLongest = 160;

const char16_t* const kQuestions[][2] = {  // by the console's language
    {u"No room! Trade in your old card?", u"Coins: +"},
    {u"No room! Trade in your old card?", u"Coins: +"},
    {u"Plein ! C\u00E9der ton ancienne carte ?", u"Pi\u00E8ces : +"},
    {u"Voll! Deine alte Karte eintauschen?", u"M\u00FCnzen: +"},
    {u"Pieno! Cambiare la vecchia carta?", u"Monete: +"},
    {u"\u00A1Lleno! \u00BFCambiar tu carta vieja?", u"Monedas: +"},
    {}, {},
    {u"Geen plek! Je oude kaart inruilen?", u"Munten: +"},
    {u"Cheio! Trocar a tua carta antiga?", u"Moedas: +"},
    {u"\u041D\u0435\u0442 \u043C\u0435\u0441\u0442\u0430! \u0421\u0434\u0430\u0442\u044C \u0441\u0442\u0430\u0440\u0443\u044E \u043A\u0430\u0440\u0442\u0443?", u"\u041C\u043E\u043D\u0435\u0442\u044B: +"}};
constexpr char16_t kYesNo[] = {14, 3, 0, 20, 0, 1, 0, 300, 10, u'y', u'e', u's', u'n', u'o'};  // the game's own tag for the two answers

struct Card {
    std::string family;
    uint32_t power = 0;
    bool painted = false;
};
struct Trade {
    int slot = -1;
    uint32_t coins = 0;
};
bool g_asks = false;    // the shop's text is the question
int g_buys = -1;        // "yes": the card that is bought in the next step
std::u16string g_question;

int16_t half(uint32_t at) { return int16_t(ld16(at)); }
uint32_t pouch() {
    const uint32_t p = ld32(0x100B5F54);
    return heap(p) ? p : 0;
}
uint32_t slot_at(int slot) { return pouch() + kDeck + 2 * uint32_t(slot); }
bool full() {
    if (!pouch()) return false;
    for (uint32_t i = 0; i < kSlots; i++) if (!ld16(slot_at(int(i)))) return false;
    return true;
}
uint32_t item_of(Cpu* c, uint32_t number) {
    const uint32_t item = guest_call(c, 0x02203648, {number});
    return heap(item, 0x58) ? item : 0;
}

Card card(Cpu* c, uint32_t number) {  // no family: not a battle card with an attack
    const uint32_t item = item_of(c, number), attack = item ? ld32(item + 8) : 0;
    if (!item || ld32(item + 0x54) != 4 || !heap(attack, 20)) return {};
    const uint32_t weapon = guest_call(c, 0x021EC660, {ld32(attack + 0x10)});
    if (!heap(weapon, 0x110)) return {};
    const bool worn = !strcmp(text_at(ld32(weapon + 0xF4)), "attack_small");
    return {std::string(text_at(ld32(weapon + 0xF0))) + (worn ? " worn" : ""), (ld32(weapon + 0x3C) + ld32(weapon + 0x40)) * ld32(weapon + 0xC),
            half(item + 0x1A) > 0 || half(item + 0x1C) > 0 || half(item + 0x1E) > 0};
}

int weaker(Cpu* c, uint32_t number) {  // the place of the card that this one replaces, or -1
    const uint32_t battle = ld32(0x100B5F40);
    if (!g_upgrades.get() || !full() || (heap(battle) && ld8(battle + 0x15))) return -1;  // in a battle the hand holds the deck's cards
    const Card comes = card(c, number);
    if (comes.family.empty()) return -1;
    std::map<uint32_t, Card> cards;
    const Card* worst = nullptr;
    int slot = -1;
    for (uint32_t i = 0; i < kSlots; i++) {
        const auto [at, first] = cards.try_emplace(ld16(slot_at(int(i))));
        if (!first) continue;
        at->second = card(c, at->first);
        const Card& has = at->second;
        if (has.family != comes.family || has.power > comes.power || has.painted > comes.painted || (has.power == comes.power && has.painted == comes.painted)) continue;
        if (worst && (has.power > worst->power || (has.power == worst->power && has.painted >= worst->painted))) continue;
        worst = &has;
        slot = int(i);
    }
    return slot;
}

void take_out(Cpu* c, int slot, const char* where) {
    const uint32_t item = item_of(c, ld16(slot_at(slot)));
    LOG("[gameplay] card upgrade %s: %s goes", where, item ? text_at(ld32(item)) : "?");
    st16(slot_at(slot), 0);
}

uint32_t offered(Cpu* c, uint32_t shop) {
    const uint32_t at = guest_call(c, 0x02625D04, {shop + 0x90, ld32(shop + 0xA0)});
    const uint32_t offer = heap(at) ? ld32(at) : 0;
    return heap(offer) ? offer : 0;
}
Trade trade(Cpu* c, uint32_t shop) {
    const uint32_t offer = offered(c, shop);
    const int slot = offer ? weaker(c, ld32(offer + 12)) : -1;
    const uint32_t item = slot >= 0 ? item_of(c, ld16(slot_at(slot))) : 0;
    const int coins = item ? half(item + 0x16) : 0;
    return coins > 0 ? Trade{slot, uint32_t(coins)} : Trade{};
}
bool can_pay(Cpu* c, uint32_t shop) {
    const uint32_t offer = offered(c, shop), item = offer ? ld32(offer + 16) : 0;
    return heap(item, 0x58) && pouch() && int32_t(ld32(pouch() + kCoins)) >= half(item + 0x14);
}

void ask(Cpu* c, const Trade& t) {
    uint32_t language = console_language();
    if (language >= std::size(kQuestions) || !kQuestions[language][0]) language = 1;
    g_question = std::u16string(kQuestions[language][0]) + u'\n';
    const uint32_t item = item_of(c, ld16(slot_at(t.slot)));
    const uint32_t name = item ? guest_call(c, 0x02438AD0, {ld32(0x100B5F68), ld32(item + 0x24)}) : 0;
    for (uint32_t p = name; p && g_question.size() < kLongest / 2 && ld16(p); p += 2) g_question += char16_t(ld16(p));
    g_question += u'\n';
    g_question += kQuestions[language][1];
    for (char digit : std::to_string(t.coins)) g_question += char16_t(digit);
    g_question.append(kYesNo, std::size(kYesNo));
    g_asks = true;
}
}  // namespace

// in a level: is there room for the card (r4, its item)?
extern "C" void hook_022C76A4(Cpu* c) {
    const uint32_t item = c->r[4];
    f_022C76A4_orig(c);
    if (c->r[3] || !g_upgrades.get() || !heap(item, 0x58)) return;
    GuestCalls g(c);
    g.saved.r[3] = weaker(c, ld32(item + 0x50)) >= 0;
}
extern "C" void site_022C7868(Cpu* c) {  // the card with the number r3 goes into the deck now
    if (!g_upgrades.get()) return;
    GuestCalls g(c);
    if (const int slot = weaker(c, g.saved.r[3]); slot >= 0) take_out(c, slot, "in the level");
}

// the card shop, r31
extern "C" void site_02623384(Cpu* c) {  // r3: there is room
    g_asks = false;
    if (c->r[3] || !g_upgrades.get()) return;
    GuestCalls g(c);
    const uint32_t shop = g.saved.r[31];
    const Trade t = trade(c, shop);
    if (t.slot < 0) return;
    if (can_pay(c, shop)) ask(c, t);
    else g.saved.r[3] = 1;  // the game goes on to "not enough coins"
}
extern "C" void site_025E92B8(Cpu* c) {  // a talk window (r29) gets its text (r4)
    if (!g_asks || strcmp(reinterpret_cast<const char*>(mem::ptr(c->r[29] + 17)), "PanelShop_PanelFull")) return;
    static const uint32_t text = mem::runtime_alloc(2 * kLongest);
    for (size_t i = 0; i <= g_question.size() && i < kLongest; i++) st16(text + 2 * uint32_t(i), g_question.c_str()[i]);
    c->r[4] = text;
}
extern "C" void site_0262380C(Cpu* c) {  // the text is closed; the shop goes back to its list
    if (!std::exchange(g_asks, false)) return;
    GuestCalls g(c);
    g_buys = guest_call(c, 0x025E51BC, {ld32(0x100B5F7C)}) ? -1 : int(ld32(g.saved.r[31] + 0xA0));
}
extern "C" void site_02623338(Cpu* c) {  // the list asks for A (r21, 0x100)
    const int buys = std::exchange(g_buys, -1);
    if (buys < 0) return;
    GuestCalls g(c);
    const uint32_t shop = g.saved.r[31];
    if (int(ld32(shop + 0xA0)) != buys || !can_pay(c, shop)) return;
    const Trade t = trade(c, shop);
    if (t.slot < 0) return;
    guest_call(c, 0x02212294, {pouch(), t.coins});
    take_out(c, t.slot, "in the shop");
    g.saved.r[21] |= 0x100;
}
