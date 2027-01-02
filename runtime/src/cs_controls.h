#pragma once
#include "runtime.h"

namespace cscontrols {
void pad(uint32_t status);  // the VPADStatus the game is about to get
bool pointer_shown();
void show_pointer();        // in this frame: a place that knows only the pen
bool card_pad(uint32_t status);  // the same, for the screens that sell cards or give them to the museum (cs_cards.cpp)
void add_pointer_layer();   // at start-up, with the other overlay layers
void battle_card_tick();    // called during battle card selection (enables virtual pointer in touch-only modes)
}
