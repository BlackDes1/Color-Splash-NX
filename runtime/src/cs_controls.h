#pragma once
#include "runtime.h"

namespace cscontrols {
void pad(uint32_t status);  // the VPADStatus the game is about to get
void add_pointer_layer();   // at start-up, with the other overlay layers
}
