// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
//
// Shuffled cards: the battle cards in white spots and blocks of the levels change places, by a number that the save keeps.
// From Paint Splash (github.com/SomeComputerGuy/paintsplash, MPL-2.0, card_shuffle.cpp): the same number gives the same
// places there and here. The code sites are in tools/recomp/colorsplash/hooks.txt.
#include "cs_card_shuffle_places.h"

#include <algorithm>
#include <cstring>
#include <mutex>

#include "cs_options.h"

using namespace csopt;
namespace {
// Two numbers that every save holds and nothing in the game reads: GS_Pile01_FLG, GS_Tape01_FLG
constexpr uint32_t kFlags = 0x100B5F58, kHigh = 1064, kLow = 1125;
constexpr uint32_t kItems = 0x100B4E00, kSetSize = 0x24;
struct List { uint32_t rooms, size, set; };
constexpr List kSpots{0x14, 0x34, 0xC}, kBlocks{0xC, 0x6C, 0x40};
std::atomic<int> g_number{-1};

uint32_t number_of_save() {  // + 1, 0: this save has no number
    const uint32_t flags = ld32(kFlags);
    return heap(flags) ? ld8(flags + kHigh) << 8 | ld8(flags + kLow) : 0;
}

const std::vector<uint8_t>& holds(uint32_t number) {
    static uint32_t made = 0;
    static std::vector<uint8_t> sets;
    if (sets.empty() || made != number) {
        made = number;
        sets.clear();
        if (number) sets = card_shuffle::shuffled(number - 1);
        else
            for (const auto& place : card_shuffle::kPlaces) sets.push_back(place.set);
    }
    return sets;
}

std::vector<uint32_t> set_names() {
    std::vector<uint32_t> names(card_shuffle::kSetCount);
    const uint32_t table = ld32(kItems + 0x10), count = std::min(ld32(kItems + 0x14), 1024u);
    if (!heap(table, count * kSetSize + 4)) return names;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t name = ld32(table + i * kSetSize);
        const auto at = std::find_if(std::begin(card_shuffle::kSets), std::end(card_shuffle::kSets), [&](const char* set) { return !strcmp(set, text_at(name)); });
        if (at != std::end(card_shuffle::kSets)) names[size_t(at - std::begin(card_shuffle::kSets))] = name;
    }
    return names;
}

// At every look at a level's list: the game may have loaded the list anew, also to the place in memory where it was
void fill(uint32_t course, const List& list) {
    static bool changed = false;  // a shuffled game was played since the start: a plain one puts the cards back
    static std::mutex lock;
    const uint32_t number = number_of_save();
    if (!heap(course)) return;
    std::lock_guard<std::mutex> l(lock);
    const uint32_t rooms = ld32(course + list.rooms);
    if (!heap(rooms) || (!number && !changed)) return;
    changed = true;
    const std::vector<uint8_t>& sets = holds(number);
    std::vector<uint32_t> names;
    int moved = 0;
    for (uint32_t r = 0; r < 64; r++) {
        const uint32_t room = ld32(rooms + 4 * r);
        if (!heap(room)) break;
        const uint32_t places = ld32(room + 4), count = std::min(ld32(room + 8), 1024u);
        for (uint32_t i = 0; i < count && heap(places, count * list.size + 4); i++) {
            const uint32_t place = places + i * list.size, key = card_shuffle::place_key(text_at(ld32(room)), text_at(ld32(place)));
            const auto* at = std::lower_bound(std::begin(card_shuffle::kPlaces), std::end(card_shuffle::kPlaces), key,
                                              [](const card_shuffle::Place& p, uint32_t k) { return p.key < k; });
            if (at == std::end(card_shuffle::kPlaces) || at->key != key) continue;
            const uint8_t set = sets[size_t(at - card_shuffle::kPlaces)];
            if (!strcmp(text_at(ld32(place + list.set)), card_shuffle::kSets[set])) continue;
            if (names.empty()) names = set_names();
            if (!names[set]) continue;
            static const bool log = getenv("CS_SHUFFLE_LOG") && atoi(getenv("CS_SHUFFLE_LOG"));  // [dev] where which card is
            if (log) LOG("[gameplay] %s/%s: %s, was %s", text_at(ld32(room)), text_at(ld32(place)), card_shuffle::kSets[set], text_at(ld32(place + list.set)));
            st32(place + list.set, names[set]);
            moved++;
        }
    }
    if (moved) LOG("[gameplay] shuffled cards, number %d: %d places filled", int(number) - 1, moved);
}
}  // namespace

namespace csshuffle {
int number() {
    int v = g_number.load(std::memory_order_relaxed);
    if (v >= 0) return v;
    std::string s;
    if (const char* e = getenv("CS_SHUFFLE_NUMBER"); e && *e) v = atoi(e);
    else if (hostui::get("gameShuffleNumber", s)) v = atoi(s.c_str());
    return g_number = std::clamp(v, 0, kNumbers - 1);
}
void set_number(int number) {
    g_number = (number % kNumbers + kNumbers) % kNumbers;
    hostui::set("gameShuffleNumber", std::to_string(g_number.load()));
}
int of_this_game() { return int(number_of_save()); }
}  // namespace csshuffle

extern "C" void site_02440204(Cpu* c) {  // r3: a save was loaded. If not, a new game begins
    const uint32_t flags = ld32(kFlags);
    if (c->r[3] || !heap(flags)) return;
    const uint32_t number = g_shuffle.get() ? uint32_t(csshuffle::number()) + 1 : 0;
    st8(flags + kHigh, uint8_t(number >> 8));
    st8(flags + kLow, uint8_t(number));
    if (number) LOG("[gameplay] a new game with shuffled cards, number %04u", number - 1);
}
extern "C" void site_021EF8FC(Cpu* c) { fill(c->r[3], kBlocks); }
extern "C" void site_021EF978(Cpu* c) { fill(c->r[3], kSpots); }
