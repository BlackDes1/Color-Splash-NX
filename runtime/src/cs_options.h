// What the files with the port's gameplay options (cs_*.cpp) share: a switch of the settings menu, and calls of game code.
#pragma once
#include <atomic>
#include <cstdlib>
#include <string>

#include "overlay/hostui.h"
#include "runtime.h"

namespace csopt {
struct Switch {
    const char* env;  // [dev] in settings.ini, for tests: 0 / 1
    const char* key;  // settings.ini key
    bool default_on = false;
    std::atomic<int> value{-1};
    bool get() {
        int v = value.load(std::memory_order_relaxed);
        if (v >= 0) return v != 0;
        std::string s;
        if (const char* e = getenv(env); e && *e) v = atoi(e) != 0;
        else if (key && hostui::get(key, s) && !s.empty()) v = atoi(s.c_str()) != 0;
        else v = default_on ? 1 : 0;
        value.store(v, std::memory_order_relaxed);
        LOG("[gameplay] %s %s", env, v ? "on" : "off");
        return v != 0;
    }
    void set(bool on) {
        value.store(on, std::memory_order_relaxed);
        if (key) hostui::set(key, on ? "1" : "0");
    }
};
extern Switch g_fast_cards, g_upgrades, g_instant_text, g_shuffle, g_piles, g_title_skip, g_choose_enemy;  // cs_shortcuts.cpp

// Game functions called from the middle of another one: every register comes back, and the calls get their own
// stack below the interrupted function's frame.
struct GuestCalls {
    Cpu* c;
    Cpu saved;
    explicit GuestCalls(Cpu* cpu) : c(cpu), saved(*cpu) {
        c->r[1] -= 0x40;
        st32(c->r[1], saved.r[1]);
    }
    ~GuestCalls() { *c = saved; }
    uint32_t call(void (*f)(Cpu*), uint32_t r3) {
        c->r[3] = r3;
        f(c);
        return c->r[3];
    }
};

inline bool heap(uint32_t p, uint32_t size = 0x1000) { return p >= mem::kMem2Start && p <= mem::kMem2End - size && !(p & 3); }
inline const char* text_at(uint32_t p) { return p >= mem::kMem2Start && p < mem::kMem2End - 64 ? reinterpret_cast<const char*>(mem::ptr(p)) : ""; }
}  // namespace csopt

namespace csshuffle {
constexpr int kNumbers = 10000;
int number();
void set_number(int number);
int of_this_game();  // the number of the game that is played + 1, 0: not shuffled
}
namespace cstarget {
void frame();  // between two frames: the right stick
}
namespace csshortcuts {
void frame(Cpu* c);  // between two frames
bool cards_move();
}
