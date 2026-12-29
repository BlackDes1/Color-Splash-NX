// Color draws of what the depth pass has already shown to be hidden: hidden_draws.cpp.
#pragma once
#include "dk_surfaces.h"

namespace gfxdk {
struct Shader;
struct HiddenDraw {
    const uint32_t* regs;
    const Shader* vs;
    const Surface* depth;
    bool depthOnly;  // no color target, and a pixel shader that changes nothing
    uint32_t prim, count, indexType, indexAddr, baseVertex, instances;
    uint32_t drawIndex;  // of this frame
    uint32_t streams[8], strides[8], streamCount;  // the vertex buffers it reads
};
bool hidden_draws_on();
bool hidden_draw_begin(const HiddenDraw& d);  // true: hidden_draw_end after the draw
void hidden_draw_end();
// after every draw with a depth buffer: its depthSeq before the draw
void hidden_depth_written(const HiddenDraw& d, uint64_t seqBefore);
}  // namespace gfxdk
