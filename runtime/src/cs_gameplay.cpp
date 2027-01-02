// Color Splash gameplay changes, written against the PAL (CNFP01) code: tools/recomp/colorsplash/hooks.txt.
// Options ("Gameplay" tab): automatic card flick, hold B to skip talk, partner cards on bosses, no boss one-shots
// (each on by default), keep used cards, damage numbers, card damage and enemy HP, battle speed.
// For tests, [dev] CS_...=0 / 1 in settings.ini overrides each one.
#include "cs_gameplay.h"
#include "cs_controls.h"
#include "cs_options.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include "overlay/extensions.h"
#include "overlay/hostui.h"
#include "imgui.h"
#include "overlay/widgets.h"
#include "screen_mode.h"
#include "console_language.h"
#include "runtime.h"

extern "C" {
void f_021371DC_orig(Cpu*);
void f_021372C0_orig(Cpu*);
void f_025E8510_orig(Cpu*);
void f_0242CEB0_orig(Cpu*);
void f_025E84E8(Cpu*);
void f_0242538C(Cpu*);
void f_022B5568(Cpu*);
void f_022B5848(Cpu*);
void f_0211CF98(Cpu*);
void f_022035FC(Cpu*);
void f_021348B0(Cpu*);
void f_022122F4(Cpu*);
void f_021F2390(Cpu*);
void f_021F23A0(Cpu*);
void f_021F243C(Cpu*);
void f_021F2770(Cpu*);
void f_021F27E8(Cpu*);
void f_021F2BA8(Cpu*);
void f_021F2C84(Cpu*);
void f_021F6B4C(Cpu*);
void f_02212524(Cpu*);
void f_021EE78C(Cpu*);
void f_02203648(Cpu*);
void f_0214F2F0(Cpu*);
void f_02414B1C(Cpu*);
void f_02135090(Cpu*);
void f_022235DC(Cpu*);
void f_022237A8(Cpu*);
void f_02221750(Cpu*);
void f_02203398(Cpu*);
void f_021EC660(Cpu*);
void f_02438AD0_orig(Cpu*);
void f_02262F24_orig(Cpu*);
void f_021714C0_orig(Cpu*);
void f_02120394_orig(Cpu*);
void f_0243F9DC_orig(Cpu*);
void f_0274A5EC_orig(Cpu*);
void f_022C68B4(Cpu*);
}
extern uint32_t g_vpad_hold;  // hle/system_stubs.cpp

using namespace csopt;
namespace {
constexpr uint32_t kBattleUi = 0x100B5F44;  // pointer to the battle interface; its card list is at +0x668
constexpr uint32_t kVpadB = 0x4000;

Switch g_flick{"CS_AUTO_FLICK", "gameAutoFlick", true};
Switch g_talk{"CS_TALK_SKIP", "gameTalkSkip", true};
Switch g_partner{"CS_BOSS_PARTNER_CARDS", "gameBossPartnerCards", true};
Switch g_one_shot{"CS_NO_BOSS_ONE_SHOT", "gameNoBossOneShot", true};
Switch g_keep{"CS_KEEP_CARDS", "gameKeepCards", false};
Switch g_numbers{"CS_DAMAGE_NUMBERS", "gameDamageNumbers", false};
Switch g_info{"CS_BATTLE_INFO", "gameBattleInfo", false};

bool boss_battle(Cpu* c) {
    GuestCalls g(c);
    f_021371DC_orig(c);
    if (!c->r[3]) f_021372C0_orig(c);  // a mid-boss: the Buzzy Beetle tower's stamp kills at once too
    return c->r[3] != 0;
}
}  // namespace

static std::atomic<uint32_t> g_frame{0};  // frames since the start
static std::atomic<uint32_t> g_cards_frame{0};  // the last one in which the cards were chosen
static std::atomic<int> g_battle_speed{0};  // 1 to 3; 0: not read yet
static int battle_speed() {
    int v = g_battle_speed.load(std::memory_order_relaxed);
    if (v) return v;
    std::string s;
    if (const char* e = getenv("CS_BATTLE_SPEED"); e && *e) v = atoi(e);
    else if (hostui::get("gameBattleSpeed", s)) v = atoi(s.c_str());
    v = std::clamp(v, 1, 3);
    g_battle_speed = v;
    LOG("[gameplay] battle speed %dx", v);
    return v;
}

// ---- the player's part of a turn: choosing, painting and flicking cards
extern "C" void hook_021714C0(Cpu* c) {
    g_cards_frame = g_frame.load();
    cscontrols::battle_card_tick();
    f_021714C0_orig(c);
}

// ---- a press for the guard: it counts for a number of ticks times a scale (+0x30). A faster battle has more ticks a second:
// the scale goes up with it, so that the guard holds as long as at normal speed.
extern "C" void hook_02120394(Cpu* c) {
    const uint32_t scale = c->r[3] + 0x30, before = ld32(scale), clock = ld32(0x100B5F30);
    st32(scale, f32_as_u32(u32_as_f32(before) * u32_as_f32(ld32(clock + 0xB4))));
    const uint32_t guard = c->r[3];
    f_02120394_orig(c);
    st32(scale, before);
    LOG("[gameplay] guard pressed: %.1f ticks at %.0fx, frame %u", u32_as_f32(ld32(guard + 0x24)), u32_as_f32(ld32(clock + 0xB4)), g_frame.load());
}

// ---- the flick: the menu waits in this state until the card was flicked with the pen
extern "C" void site_02172068(Cpu* c) {
    if (c->r[9] || !g_flick.get()) return;
    LOG("[gameplay] flick skipped, frame %u", g_frame.load());
    c->r[9] = 1;
}

// ---- battle card paint/flick cancel: remove Left Stick Down (0x00400000) from the cancel mask so pushing or
// snapping the analog stick down does not wipe the paint off a card; B and D-Pad Down still cancel.
extern "C" void site_0219CF60(Cpu* c) { c->r[5] &= ~0x00400000u; }
extern "C" void site_0219E5CC(Cpu* c) { c->r[11] &= ~0x00400000u; }

// ---- partner cards: only the two card checks that refuse them in boss battles ask these
static void boss_alive(Cpu* c, void (*original)(Cpu*)) {
    original(c);
    if (!c->r[3] || !g_partner.get()) return;
    LOG("[gameplay] boss battle: partner card allowed");
    c->r[3] = 0;
}
extern "C" void hook_021371DC(Cpu* c) { boss_alive(c, f_021371DC_orig); }
extern "C" void hook_021372C0(Cpu* c) { boss_alive(c, f_021372C0_orig); }

// ---- talk: "yes" while text is typed shows all of it, "yes" at the key icon goes on. Questions ask elsewhere.
extern "C" void hook_025E8510(Cpu* c) {
    const uint32_t window = c->r[3];
    f_025E8510_orig(c);
    if (c->r[3] || !(g_vpad_hold & kVpadB) || !g_talk.get()) return;
    GuestCalls g(c);
    const bool refused = g.call(f_025E84E8, ld32(window + 0x1A20)) != 0;  // the original's own first test
    g.saved.r[3] = !refused;
}

// ---- used cards: put back instead of removed. The list also serves the card shop: only the battle's own.
extern "C" void hook_0242CEB0(Cpu* c) {
    const uint32_t list = c->r[3], ui = ld32(kBattleUi);
    if (ui && list == ui + 0x668 && g_keep.get()) {
        GuestCalls g(c);
        for (uint32_t p = ld32(list + 4); p != ld32(list + 8); p += 4) {
            const uint32_t card = ld32(p);
            if (int32_t(ld32(card + 0xF4)) == -1) continue;  // not selected
            const uint32_t item = g.call(f_02203648, ld32(card + 0xDC));
            const char* name = item && ld32(item) ? reinterpret_cast<const char*>(mem::ptr(ld32(item))) : "";
            const bool one_up = !strncmp(name, "PNL_1UP_KINOKO", 14);
            LOG("[gameplay] used card %s: %s", name, one_up ? "gone" : "kept");
            if (!one_up) g.call(f_0242538C, card);
        }
    }
    f_0242CEB0_orig(c);
}

// the unit that made this hit (0213C18C reads it the same way), or 0
static uint32_t attacker(Cpu* c, uint32_t hit) {
    if (!(ld32(hit + 0x1138) | ld32(hit + 0x113C))) return 0;
    GuestCalls g(c);
    const uint32_t unit = g.call(f_02414B1C, hit + 0x1138);
    return unit ? g.call(f_021348B0, unit) : 0;
}

// ---- damage: r28 the unit hit, +0x1E4 its full HP, +0x3408 0 for Mario
extern "C" void site_0213DD40(Cpu* c) {
    const uint32_t unit = c->r[28];
    const float full = u32_as_f32(ld32(unit + 0x1E4)), before = float(c->f[31].ps0), after = float(c->f[29].ps0);
    const bool mario = ld32(unit + 0x3408) == 0;
    const uint32_t from = attacker(c, c->r[27]);
    LOG("[gameplay] hit on %s (%u) by %u: HP %.0f -> %.0f of %.0f (damage %d), frame %u", mario ? "Mario" : "an enemy",
        ld32(unit + 0x3408), from ? ld32(from + 0x3408) : ~0u, before, after, full, int(ld32(c->r[27] + 0x126C)), g_frame.load());
    // [dev] CS_TEST_TOUGH=1, to reach the late part of a battle: only hits that take a full health bar hurt Mario,
    // and his side hits six times as hard
    static const bool tough = getenv("CS_TEST_TOUGH") && atoi(getenv("CS_TEST_TOUGH"));
    if (tough && mario && int32_t(ld32(c->r[27] + 0x126C)) < full) c->f[29].ps0 = c->f[29].ps1 = before;
    if (tough && !mario && from && ld32(from + 0x3408) != 2) c->f[29].ps0 = c->f[29].ps1 = std::max(0.0f, before - 6 * (before - after));
    if (!mario || after > 0 || int32_t(ld32(c->r[27] + 0x126C)) < full || !g_one_shot.get() || !boss_battle(c)) return;
    // half of the full health instead: it still kills a weakened Mario
    const float left = std::max(0.0f, before - float(int(full / 2)));
    LOG("[gameplay] boss one-shot reduced: %.0f HP left", left);
    c->f[29].ps0 = c->f[29].ps1 = left;
}

// ---- damage numbers: the effect the game shows for Mario's own damage, on the enemy
extern "C" void site_02140CC4(Cpu* c) {
    const int damage = std::min(int(int32_t(ld32(c->r[28] + 0x126C))), 999);
    if (damage <= 0 || !g_numbers.get()) return;
    if (const uint32_t from = attacker(c, c->r[28]); from && ld32(from + 0x3408) == 2) return;  // enemies hit each other
    const uint32_t digits = damage > 99 ? 3 : damage > 9 ? 2 : 1;
    static const uint32_t kLabel[] = {0x10019500, 0x10019518, 0x10019530};  // BTL_MAR_Damage_Star01..03
    static const uint32_t kDigit[3][3] = {  // Damage_MAR_Num.., by layer: the leading digit first
        {0x10019700}, {0x10019714, 0x10019728}, {0x1001973C, 0x10019750, 0x10019764}};
    GuestCalls g(c);
    const uint32_t handle = c->r[1] + 0x20, frame = g.saved.r[1];
    auto set = [&](int i, double v) { c->f[i].ps0 = c->f[i].ps1 = v; };
    set(1, u32_as_f32(ld32(frame + 8)));
    set(2, g.saved.f[28].ps0);
    set(3, u32_as_f32(ld32(frame + 0xC)));
    set(4, g.saved.f[30].ps0), set(5, g.saved.f[30].ps0), set(6, g.saved.f[30].ps0);
    set(7, g.saved.f[29].ps0);
    c->r[4] = handle;
    c->r[5] = kLabel[digits - 1];
    c->r[6] = 1;
    g.call(f_0214F2F0, ld32(ld32(g.saved.r[28] + 0xC) + 0x98));
    if (!(ld32(handle) | ld32(handle + 4)) || !g.call(f_02414B1C, handle)) return;
    const int value[3] = {digits == 3 ? damage / 100 : digits == 2 ? damage / 10 : damage,
                          digits == 3 ? damage / 10 % 10 : damage % 10, damage % 10};
    for (uint32_t i = 0; i < digits; i++) {
        const uint32_t effect = g.call(f_02135090, g.call(f_02414B1C, handle)), table = ld32(effect + 4);
        c->r[4] = kDigit[digits - 1][i];
        c->r[5] = i + 1;
        c->r[3] = effect;
        c->pc = ld32(table + 0xA4);  // set the layer's picture
        ppc_dispatch(c);
        c->r[3] = effect;
        c->r[4] = i + 1;
        set(1, value[i]);
        c->pc = ld32(table + 0xB4);  // and its frame, the digit
        ppc_dispatch(c);
    }
}

// ---- battle info: a card's damage in its description and an enemy's full HP behind its name
struct InfoWords {
    const char16_t *damage, *hp;
};
static InfoWords info_words() {  // the words the game's own texts use
    switch (console_language()) {
        case 2: return {u"D\u00E9g\u00E2ts", u"PV"};
        case 3: return {u"Schaden", u"KP"};
        case 4: return {u"Danni", u"PV"};
        case 5: return {u"Da\u00F1o", u"PC"};
        case 8: return {u"Schade", u"HP"};
        case 9: return {u"Dano", u"PV"};
        case 10: return {u"\u0423\u0440\u043E\u043D", u"\u041E\u0417"};
        default: return {u"Damage", u"HP"};
    }
}

// The damage of a fully painted card, by the rule at 0213CE1C: the attack's base damage (+0x3C) plus its paint damage
// (+0x40, for the first hit or the lowest timing), which each further hit or better timing replaces with or raises by
// (+0x10 = 1) its value in the table at +0x44. +0xC is the number of attacks. Empty for a card without an attack of its own.
static std::u16string card_damage(Cpu* c, uint32_t card) {
    GuestCalls g(c);
    const uint32_t item = g.call(f_02203398, card), attack = item ? ld32(item + 8) : 0;
    const uint32_t weapon = attack && ld32(attack + 0x10) ? g.call(f_021EC660, ld32(attack + 0x10)) : 0;
    if (!weapon || !(ld32(weapon + 0xA0) & 4)) return {};
    const int kind = int(ld32(weapon + 0x10)), base = int(ld32(weapon + 0x3C)), paint = int(ld32(weapon + 0x40));
    const int first = base + (kind <= 1 ? paint : 0);
    int most = first;
    for (uint32_t i = 1; i < 10 && kind <= 1; i++) {
        const int step = int(ld32(weapon + 0x44 + 4 * i));
        if (step > 0) most = std::max(most, base + step + (kind == 1 ? paint : 0));
    }
    if (most <= 0) return {};
    std::string text = std::to_string(first);
    if (most > first) text += "-" + std::to_string(most);
    if (const int times = int(ld32(weapon + 0xC)); times > 1) text += " x" + std::to_string(times);
    return std::u16string(text.begin(), text.end());
}

uint32_t help_page_text(const char* label);  // cs_help_page.cpp

// the message text for a label
extern "C" void hook_02438AD0(Cpu* c) {
    const uint32_t label = c->r[4];
    f_02438AD0_orig(c);
    if (const uint32_t text = label ? help_page_text(reinterpret_cast<const char*>(mem::ptr(label))) : 0) c->r[3] = text;
    constexpr char kHelp[] = "ItemHelp_PNL_";
    if (!label || strncmp(reinterpret_cast<const char*>(mem::ptr(label)), kHelp, sizeof kHelp - 1) || !g_info.get()) return;
    const std::u16string damage = card_damage(c, label + 9);  // the card's name is the label's end
    if (damage.empty()) return;
    std::u16string text;
    for (uint32_t p = c->r[3]; ld16(p) && text.size() < 400; p += 2) text += char16_t(ld16(p));
    text += std::u16string(u"\n") + info_words().damage + u": " + damage;
    // The caller may keep the pointer, so every description has its own copy, for good.
    static std::mutex lock;
    static std::map<std::u16string, uint32_t> copies;
    std::lock_guard<std::mutex> l(lock);
    uint32_t& copy = copies[text];
    if (!copy) {
        copy = mem::runtime_alloc(uint32_t(text.size() + 1) * 2);
        for (size_t i = 0; i <= text.size(); i++) st16(copy + uint32_t(i) * 2, i < text.size() ? text[i] : 0);
        LOG("[gameplay] card %s: damage %s", reinterpret_cast<const char*>(mem::ptr(label + 9)),
            std::string(damage.begin(), damage.end()).c_str());
    }
    c->r[3] = copy;
}

// the name over a targeted enemy: text at r1+0x28 (room for 130 characters), r30 its length, r18 the unit. The game
// makes a wide name narrower itself.
extern "C" void site_02183808(Cpu* c) {
    const float full = u32_as_f32(ld32(c->r[18] + 0x1E4));
    if (c->r[30] > 100 || !(full >= 1 && full < 100000) || !g_info.get()) return;
    const std::string number = std::to_string(int(full));
    const std::u16string extra = std::u16string(u"  ") + info_words().hp + u" " + std::u16string(number.begin(), number.end());
    // the name is shown smaller and ends with the tag that sets the size back (0E 0 2 2 PERCENT): stay in front of it
    const uint32_t end = c->r[1] + 0x28 + 2 * c->r[30], added = uint32_t(extra.size()) * 2;
    const uint32_t tail = c->r[30] > 5 && ld16(end - 10) == 0xE && !ld16(end - 8) && ld16(end - 6) == 2 ? 10 : 0;
    memmove(mem::ptr(end - tail + added), mem::ptr(end - tail), tail + 2);
    for (size_t i = 0; i < extra.size(); i++) st16(end - tail + uint32_t(i) * 2, extra[i]);
    c->r[30] += uint32_t(extra.size());
    LOG("[gameplay] enemy name: full HP %d", int(full));
}

// ---- an item's position, asked for by a script (GetPos, 02516868) after the item has expired: the script keeps the
// values it had. The Wii U reads low memory here. The fault was found by Project-Lumen-Etherion.
extern "C" void hook_02262F24(Cpu* c) {
    if (c->r[3]) f_02262F24_orig(c);
    else LOG("[gameplay] position of an expired item");
}

// ---- battle controls: the Wii U game starts with "Basic + Touch" and unlocks the others later. A docked Switch has no
// touch screen, so a new save starts with the game's own button controls and the options menu offers all of them at once.
// The addresses and the idea are Project-Lumen-Etherion's (tools/build_pmcs.py, MPL-2.0).
// An older options file (cf.bin) with "Basic + Touch" is changed once. Byte 5 of the file, which the game leaves 0, notes
// that, so that a later choice of the player stays.
extern "C" void site_021EF104(Cpu* c) {  // r31 the new file
    st8(c->r[31] + 5, 1);
    c->r[0] = 1;
}
extern "C" void site_021EF380(Cpu* c) {  // r12 the file, r0 its battle controls
    if (ld8(c->r[12] + 5)) return;
    st8(c->r[12] + 5, 1);
    if (c->r[0] == 0) st32(c->r[12] + 8, c->r[0] = 1);
}
extern "C" void site_0241D5E8(Cpu* c) { c->r[3] = 0; }
extern "C" void site_0241DBDC(Cpu* c) { c->r[3] = 0; }
extern "C" void site_0241DC14(Cpu* c) { c->r[3] = 0; }

// ---- native qsort for the draw-list sort (0274A5EC with comparator 02364078, ~1.5-1.8 ms/frame in PaintPlant).
// Specialises the four draw-list sub-comparators (023748C4, 02374950, 023BD2C0, 022FF8A4) over a packed 16-byte
// key array so std::sort avoids both ppc_dispatch calls and 0x78-stride pointer chasing.
// WWHD_NATIVE_QSORT=0 falls back to the recompiled qsort for A/B testing on the console.
extern "C" void hook_0274A5EC(Cpu* c) {
    static const bool on = [] {
        const char* e = getenv("WWHD_NATIVE_QSORT");
        return !(e && *e == '0');
    }();
    const uint32_t base = c->r[3], nmemb = c->r[4], size = c->r[5], cmp = c->r[6];
    if (!on || cmp != 0x02364078u || size != 2u || nmemb <= 1u) {
        f_0274A5EC_orig(c);
        return;
    }
    const uint32_t mgr = ld32(0x1012B304u);
    const uint32_t items = ld32(mgr + 0x1018u);
    const uint32_t tbl = ld32(mgr + 0x0000u);
    const uint8_t* item_mem = mem::ptr(items);
    const uint32_t* tbl_mem = reinterpret_cast<const uint32_t*>(mem::ptr(tbl));
    uint16_t* raw = reinterpret_cast<uint16_t*>(mem::ptr(base));

    auto load_be32 = [](const uint8_t* p) -> uint32_t {
        uint32_t v;
        memcpy(&v, p, 4);
        return __builtin_bswap32(v);
    };
    auto load_bef32 = [&](const uint8_t* p) -> float {
        uint32_t u = load_be32(p);
        float f;
        memcpy(&f, &u, 4);
        return f;
    };

    struct SortKey {
        uint8_t ta;
        uint8_t fn_id;  // 0=none, 1=023748C4(asc), 2=023748C4(desc), 3=02374950, 4=023BD2C0, 5=022FF8A4
        uint8_t a1;
        int8_t a8;
        uint32_t u1c;
        float z;
        uint16_t idx;
    };

    thread_local std::vector<SortKey> keys;
    keys.resize(nmemb);
    bool all_known = true;
    for (uint32_t i = 0; i < nmemb; i++) {
        const uint16_t idx = __builtin_bswap16(raw[i]);
        const uint8_t* it = item_mem + uint32_t(idx) * 0x78u;
        const uint8_t ta = it[0];
        const uint32_t fn = __builtin_bswap32(tbl_mem[uint32_t(ta) << 2]);
        SortKey& k = keys[i];
        k.ta = ta;
        k.idx = idx;
        if (fn == 0u) {
            k.fn_id = 0;
        } else if (fn == 0x023748C4u) {
            const uint32_t mode = load_be32(it + 4);
            k.fn_id = (mode == 0u || mode == 3u) ? 2 : 1;
            k.a1 = it[1];
            k.a8 = static_cast<int8_t>(it[8]);
            k.z = load_bef32(it + 0x18);
        } else if (fn == 0x02374950u) {
            k.fn_id = 3;
            k.u1c = load_be32(it + 0x1C);
            k.a8 = static_cast<int8_t>(it[8]);
        } else if (fn == 0x023BD2C0u) {
            k.fn_id = 4;
            k.z = load_bef32(it + 0x18);
        } else if (fn == 0x022FF8A4u) {
            k.fn_id = 5;
            k.z = load_bef32(it + 0x18);
        } else {
            static uint32_t logged_fn = 0;
            if (logged_fn != fn) {
                logged_fn = fn;
                LOG("[qsort] unknown draw sub-comparator 0x%08X (type %u)", fn, unsigned(ta));
            }
            all_known = false;
            break;
        }
    }

    if (all_known) {
        std::sort(keys.begin(), keys.end(), [](const SortKey& a, const SortKey& b) {
            if (a.ta != b.ta) return a.ta < b.ta;
            switch (a.fn_id) {
                case 0: return a.idx < b.idx;
                case 1:
                    if (a.a1 != b.a1) return a.a1 < b.a1;
                    if (a.a8 != b.a8) return a.a8 < b.a8;
                    if (a.z < b.z) return true;
                    if (a.z > b.z) return false;
                    return a.idx < b.idx;
                case 2:
                    if (a.a1 != b.a1) return a.a1 < b.a1;
                    if (a.a8 != b.a8) return a.a8 < b.a8;
                    if (a.z > b.z) return true;
                    if (a.z < b.z) return false;
                    return a.idx < b.idx;
                case 3:
                    if (a.u1c != b.u1c) return a.u1c < b.u1c;
                    if (a.a8 != b.a8) return a.a8 < b.a8;
                    return a.idx < b.idx;
                case 4:
                    if (a.z < b.z) return true;
                    if (a.z > b.z) return false;
                    return a.idx < b.idx;
                case 5:
                    if (a.z > b.z) return true;
                    if (a.z < b.z) return false;
                    return a.idx < b.idx;
            }
            return a.idx < b.idx;
        });
        for (uint32_t i = 0; i < nmemb; i++) raw[i] = __builtin_bswap16(keys[i].idx);
        return;
    }

    thread_local std::vector<uint16_t> idx;
    idx.resize(nmemb);
    for (uint32_t i = 0; i < nmemb; i++) idx[i] = __builtin_bswap16(raw[i]);

    bool saved_init = false;
    Cpu saved;
    auto call_guest_cmp = [&](uint32_t fn, uint32_t pa, uint32_t pb) -> bool {
        if (!saved_init) {
            saved = *c;
            c->r[1] -= 0x40;
            st32(c->r[1], saved.r[1]);
            saved_init = true;
        }
        c->r[3] = pa;
        c->r[4] = pb;
        c->pc = fn;
        ppc_dispatch(c);
        return int32_t(c->r[3]) < 0;
    };

    std::sort(idx.begin(), idx.end(), [&](uint16_t a, uint16_t b) {
        const uint32_t off_a = uint32_t(a) * 0x78u, off_b = uint32_t(b) * 0x78u;
        const uint8_t ta = item_mem[off_a], tb = item_mem[off_b];
        if (ta != tb) return ta < tb;
        const uint32_t fn = __builtin_bswap32(tbl_mem[uint32_t(ta) << 2]);
        if (fn != 0) return call_guest_cmp(fn, items + off_a, items + off_b);
        return a < b;
    });

    if (saved_init) *c = saved;
    for (uint32_t i = 0; i < nmemb; i++) raw[i] = __builtin_bswap16(idx[i]);
}

// ---- resource loader: the game marks a file (r3) that another one (r31) depends on, without asking whether it still exists.
// One that was unloaded meanwhile is address 0, which crashes. The mark goes to r31 then, which has it already.
extern "C" void site_0211B8A8(Cpu* c) { if (!c->r[3]) c->r[3] = c->r[31]; }

// ---- one screen: the game's own GamePad mode, where that picture has the whole game and the battle cards.
// Also keep the title-screen TV/GamePad toggle icon (IconTvDrc) hidden and bypass its touch and Minus handlers
// (addresses and idea from Project-Lumen-Etherion, tools/build_pmcs.py, MPL-2.0).
static bool single_screen_title() {
    static const char* test = getenv("CS_GAMEPAD_MODE");  // [dev] 0 / 1: picture comparisons in a known mode
    if (test && *test) return atoi(test) != 0;
    return screen_mode::single_screen();
}
extern "C" void hook_0243F9DC(Cpu* c) {
    if (single_screen_title()) return;
    f_0243F9DC_orig(c);
}
extern "C" void site_0243FF48(Cpu* c) {
    if (single_screen_title()) c->r[9] &= ~1u;
}
extern "C" void site_0243FF68(Cpu* c) {
    if (single_screen_title()) c->r[3] &= ~0x04000000u;
}
extern "C" void site_024404F8(Cpu* c) {
    static const char* test = getenv("CS_GAMEPAD_MODE");  // [dev] 0 / 1: picture comparisons in a known mode
    if (test && *test) st8(c->r[12] + 4, atoi(test) != 0);
    else if (screen_mode::single_screen()) st8(c->r[12] + 4, 1);
}

namespace csgame {
// ---- debug server: "map", "card" and "coin" do what the scripts' NextMap (02486F08), AddPanel (02475178) and SetCoin
// (0247572C) do. Carried out between two frames.
static std::mutex g_requestLock;
static std::vector<std::array<std::string, 3>> g_requests;
static std::atomic<bool> g_requested{false};

bool request(const std::string& what, const std::string& a, const std::string& b) {
    if (a.empty() || a.size() > 0x7F || b.size() > 0x7F) return false;
    std::lock_guard<std::mutex> l(g_requestLock);
    g_requests.push_back({what, a, b});
    g_requested = true;
    return true;
}

// [dev] CS_AT="40 map Fld_G1_ForestEntrance;70 coin 900": the same commands at a time (seconds of 30 frames since the
// start), for measurements on the console, where the debug server is not used
static void timed_requests() {
    static const char* next = getenv("CS_AT");
    static uint32_t frames = 0;
    if (!next || !*next) return;
    frames++;
    unsigned at = 0;
    char what[16] = "", a[0x80] = "", b[0x80] = "";
    if (sscanf(next, "%u %15[^ ;] %127[^ ;] %127[^;]", &at, what, a, b) < 3) {
        LOG("[gameplay] CS_AT: not understood: %s", next);
        next = nullptr;
    } else if (frames >= at * 30) {
        request(what, a, b);
        next = strchr(next, ';');
        if (next) next++;
    }
}

// ---- battle speed: a battle runs on its own branch of the game's clock (100B5F30, +0xA8; +0xB4 its rate, normally 1.0,
// +0xB8 the ticks of this frame). Scripts, movements, animations and the time to press a button follow it. The game skips
// events the same way, with a rate of 15 (022B5AB4). Normal speed while the cards are chosen and while an attack of Mario's
// can be timed (the battle's +0x88, there +0x40: the open action command, 1 is the guard).
static void set_battle_speed() {
    static int applied = 1;
    const uint32_t frame = ++g_frame, clock = ld32(0x100B5F30), battle = ld32(0x100B5F40);
    const uint32_t commands = battle && ld32(kBattleUi) ? ld32(battle + 0x88) : 0;
    const uint32_t open = commands ? ld32(commands + 0x40) : 0;
    const bool cards = commands && frame - g_cards_frame <= 2;
    static const bool log = getenv("CS_BATTLE_TIMES") && atoi(getenv("CS_BATTLE_TIMES"));  // [dev] how long the parts of a turn take
    if (static uint32_t last = 0, before = 0; log) {
        const uint32_t now = !commands ? 0 : cards ? 1 : 2 + open;  // no battle, cards, scene (+ command)
        if (now != before) LOG("[gameplay] part %u took %u frames, now part %u", before, frame - last, now), before = now, last = frame;
    }
    const int want = csshortcuts::cards_move() ? 3 : commands && !cards && open <= 1 ? battle_speed() : 1;
    if (!clock || want == applied) return;
    st32(clock + 0xB4, f32_as_u32(float(want)));
    applied = want;
}

// "event": a step of the game's own story list (data_evt_evtList, 690 of them), as the scripts' EventListSetup (0248728C):
// the flags, cards and items a player has there. It takes some frames; `map` with the event's map and door comes after.
static bool g_eventRuns = false;
static void event_step(Cpu* c) {
    if (!g_eventRuns) return;
    GuestCalls g(c);
    if (!g.call(f_021F243C, 0)) return;
    g.call(f_021F27E8, 0);
    g_eventRuns = false;
    LOG("[gameplay] debug: event set up");
}

void frame(Cpu* c) {
    timed_requests();
    csshortcuts::frame(c);
    cstarget::frame();
    set_battle_speed();
    event_step(c);
    if (!g_requested.load(std::memory_order_relaxed)) return;
    decltype(g_requests) todo;
    {
        std::lock_guard<std::mutex> l(g_requestLock);
        todo.swap(g_requests);
        g_requested = false;
    }
    for (const auto& [what, a, b] : todo) {
        LOG("[gameplay] debug: %s %s %s", what.c_str(), a.c_str(), b.c_str());
        GuestCalls g(c);
        const uint32_t frame = c->r[1], strings = frame - 0x100, maps = ld32(0x100B5EEC), pouch = ld32(0x100B5F54);
        c->r[1] = strings - 0x20;
        st32(c->r[1], frame);
        memcpy(mem::ptr(strings), a.c_str(), a.size() + 1);
        memcpy(mem::ptr(strings + 0x80), b.c_str(), b.size() + 1);
        if (what == "map") {
            g.call(f_022B5848, maps);
            c->r[4] = strings;
            c->r[5] = b.empty() ? 0 : strings + 0x80;
            c->r[6] = 0;
            g.call(f_022B5568, maps);
        } else if (what == "card") {
            const uint32_t item = g.call(f_022035FC, strings);
            c->r[4] = item;
            if (item) g.call(f_02212524, pouch);
            else LOG("[gameplay] debug: no such card");
        } else if (what == "coin") {
            c->r[4] = uint32_t(atoi(a.c_str()));
            g.call(f_022122F4, pouch);
        } else if (what == "flag") {  // the scripts' onFlag (024837F0), with "off" offFlag (02483850), with a number setGS (02482414)
            c->r[4] = strings;
            c->r[5] = uint32_t(atoi(b.c_str()));
            g.call(b.empty() ? f_022235DC : b == "off" ? f_022237A8 : f_02221750, ld32(0x100B5F58));
        } else if (what == "event" && !g_eventRuns) {
            g.call(f_021F2390, 0);
            g.call(f_021F2C84, 0);
            g.call(f_021F2BA8, 0);
            if (const uint32_t event = g.call(f_021F2770, strings)) {
                g.call(f_021F6B4C, event);
                g.call(f_021F23A0, event);
                g_eventRuns = true;
            } else LOG("[gameplay] debug: no such event");
        } else if (what == "item") {  // as the scripts' item Entry (025491B0), also where their DisableDropItem is in force
            const uint32_t players = ld32(0x100B5EF0), first = players ? ld32(ld32(players + 0xC)) : 0, mario = first ? ld32(first + 4) : 0;
            const uint32_t item = g.call(f_02203648, g.call(f_022035FC, strings)), items = ld32(0x100B5F18), off = ld8(items + 0x84);
            const uint32_t want = strings + 0x80;  // +4 a name, +8 the item, +0xC its place
            if (!mario || !item) continue;
            memset(mem::ptr(want), 0, 0x44);
            st32(want + 4, ld32(item)), st32(want + 8, ld32(item));  // the item keeps the pointer
            for (uint32_t i = 0; i < 3; i++) stf32(want + 0xC + 4 * i, ldf32(mario + 0x288 + 4 * i) + (i ? 0 : atof(b.c_str())));
            st32(want + 0x20, ~0u), st32(want + 0x2C, 1), st8(want + 0x40, 1);
            st8(items + 0x84, 0);
            c->r[4] = items;
            c->r[5] = want;
            g.call(f_022C68B4, strings + 0xE0);
            st8(items + 0x84, uint8_t(off));
        } else if (what == "save") {  // as the scripts' Save (02457278)
            c->r[4] = 0;
            g.call(f_021EE78C, ld32(0x100B5F5C));
        } else if (what == "weapon") {  // an attack's damage: the weapon records are 272 bytes, name at 0, damage at 0x40
            const uint32_t from = mem::kMem2Start, to = mem::kMem2End - 0x44;
            const auto* base = static_cast<const uint8_t*>(mem::ptr(from));
            int changed = 0;
            for (uint32_t at = from; at < to;) {
                const auto* hit = static_cast<const uint8_t*>(memmem(base + (at - from), to - at, a.c_str(), a.size() + 1));
                if (!hit) break;
                const uint32_t name = from + uint32_t(hit - base);
                at = name + 1;
                if (name >= strings && name < frame) continue;
                for (uint32_t p = from; p < to; p += 4)
                    if (ld32(p) == name && ld32(p + 0x40) - 1 < 999) st32(p + 0x40, uint32_t(atoi(b.c_str()))), changed++;
            }
            LOG("[gameplay] debug: %d weapon records changed", changed);
        }
    }
}

void add_menu_tab() {
    overlay::ext::add_tab({"gameplay", "Gameplay", [] {
        bool v;
        if (overlay::widgets::check("Automatic card flick", g_flick.get(), &v)) g_flick.set(v);
        overlay::widgets::help("Sends painted battle cards straight into the battle without waiting for the flick step.");
        if (overlay::widgets::check("Hold B to skip talk", g_talk.get(), &v)) g_talk.set(v);
        overlay::widgets::help("Holding B advances dialogue text without pressing A for each box.");
        if (overlay::widgets::check("Partner cards work on bosses", g_partner.get(), &v)) g_partner.set(v);
        overlay::widgets::help("Allows enemy and partner cards to be used in boss battles.");
        if (overlay::widgets::check("No boss one-shots", g_one_shot.get(), &v)) g_one_shot.set(v);
        overlay::widgets::help("A boss's finishing attack takes half of Mario's full HP instead of killing from full health.");
        if (overlay::widgets::check("Keep used cards", g_keep.get(), &v)) g_keep.set(v);
        overlay::widgets::help("Cards go back into the hand after they are used in battle. 1-Up cards are still used up.");
        if (overlay::widgets::check("Damage numbers", g_numbers.get(), &v)) g_numbers.set(v);
        overlay::widgets::help("Shows on the enemy how much damage each of Mario's hits did.");
        if (overlay::widgets::check("Card damage and enemy HP", g_info.get(), &v)) g_info.set(v);
        overlay::widgets::help("Card descriptions list the damage of the fully painted card, from the first hit or a plain "
                               "one to the best timing. The name of a targeted enemy lists its full HP.");
        if (overlay::widgets::check("Faster battle card menu", g_fast_cards.get(), &v)) g_fast_cards.set(v);
        overlay::widgets::help("The cards and panels come and go in less than half the time. Choosing and painting keep their speed.");
        if (overlay::widgets::check("Equal battle cards on one pile", g_piles.get(), &v)) g_piles.set(v);
        overlay::widgets::help("Equal cards lie on one pile that shows how many there are.");
        if (overlay::widgets::check("Choose the enemy to attack", g_choose_enemy.get(), &v)) g_choose_enemy.set(v);
        overlay::widgets::help("While you choose cards, the Right Stick moves the mark to another enemy. Each card attacks the enemy "
                               "that was marked when you put it down.");
        if (overlay::widgets::check("Card upgrades", g_upgrades.get(), &v)) g_upgrades.set(v);
        overlay::widgets::help("With 99 cards, a better card takes the place of its weakest weaker version. The card shop asks first "
                               "and pays for the old card.");
        if (overlay::widgets::check("Instant text", g_instant_text.get(), &v)) g_instant_text.set(v);
        overlay::widgets::help("A page of text appears at once.");
        if (overlay::widgets::check("A skips the title animation", g_title_skip.get(), &v)) g_title_skip.set(v);
        overlay::widgets::help("The first press goes straight to \"Press A\", the next one starts the game.");
        if (overlay::widgets::check("Shuffled cards in a new game", g_shuffle.get(), &v)) g_shuffle.set(v);
        overlay::widgets::help("For a new game, the battle cards in the white spots and blocks of the levels change places by a number. "
                               "The same number puts them in the same places. The save keeps it, and a game that has begun does not change.");
        if (g_shuffle.get()) {
            ImGui::Text("Number for a new game: %04d", csshuffle::number());
            static constexpr struct { const char* label; int by; } kSteps[] = {{"-1000", -1000}, {"-100", -100}, {"-10", -10}, {"-1", -1}, {"+1", 1}, {"+10", 10}, {"+100", 100}, {"+1000", 1000}};
            for (const auto& step : kSteps) {
                if (ImGui::Button(step.label)) csshuffle::set_number(csshuffle::number() + step.by);
                ImGui::SameLine();
            }
            if (ImGui::Button("Random")) csshuffle::set_number(int(std::random_device{}() % csshuffle::kNumbers));
        }
        if (const int game = csshuffle::of_this_game()) ImGui::Text("This game has shuffled cards, number %04d.", game - 1);
        ImGui::TextUnformatted("Battle speed");
        for (int speed = 1; speed <= 3; speed++) {
            ImGui::SameLine();
            const std::string label = std::to_string(speed) + "x";
            if (overlay::widgets::radio(label.c_str(), battle_speed() == speed)) {
                g_battle_speed = speed;
                hostui::set("gameBattleSpeed", std::to_string(speed));
            }
        }
        overlay::widgets::help("Movements and animations of a battle run two or three times as fast. Mario's own attacks "
                               "keep their speed while their button can be timed, and a guard holds as long as before.");
    }, nullptr}, "picture");
}
}  // namespace csgame
