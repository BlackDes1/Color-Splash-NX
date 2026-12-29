#pragma once
#include <string>
#include "runtime.h"

namespace csgame {
// from GX2SwapScanBuffers, between two frames of the game's main thread: carries out what request() asked for
void frame(Cpu* c);
// debug server: "map" (Fld_R1_Tutorial, link or empty), "card" (PNL_JUMP), "coin" (a number)
bool request(const std::string& what, const std::string& a, const std::string& b);
void add_menu_tab();  // the settings menu's "Gameplay" tab; at start-up, with the other added tabs
}
