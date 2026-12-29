// Debug: which draws of a captured frame change a pixel. "raw dump X Y [X Y ...]" (debug_switch.cpp) sets up to four points
// in 1280x720 coordinates; after every draw of that frame the points are copied out of the color targets and the depth
// buffer, and the changes are logged once the GPU finished the frame. Costs nothing outside such a frame.
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

#include "dk.h"
#include "dk_draw.h"
#include "dk_surfaces.h"
#include "dk_sync.h"
#include "runtime.h"

namespace gfxdk {
namespace {
constexpr uint32_t kPoints = 4, kStride = 32, kCopies = 32768;
struct Point { uint32_t x, y; };
struct Copy { uint32_t draw, addr, format; DkImageFormat image; uint8_t point; bool depth; };
std::array<Point, kPoints> g_points;
std::atomic<uint32_t> g_count{0};
std::vector<Copy> g_copies;
DkMemBlock g_block = nullptr;
uint64_t g_frame = 0;
bool g_pending = false;

std::string text(const Copy& c, const uint8_t* p) {
    char b[120];
    uint32_t w[4];
    memcpy(w, p, 16);
    auto small = [](uint32_t v, int mant) {
        const int e = v >> mant;
        const float m = float(v & ((1u << mant) - 1)) / float(1u << mant);
        return e ? std::ldexp(1.0f + m, e - 15) : std::ldexp(m, -14);
    };
    if (c.image == DkImageFormat_RG11B10_Float)
        snprintf(b, sizeof b, "(%.4f %.4f %.4f)", small(w[0] & 0x7FF, 6), small(w[0] >> 11 & 0x7FF, 6), small(w[0] >> 22, 5));
    else if (c.image == DkImageFormat_ZF32 || c.image == DkImageFormat_ZF32_X24S8 || c.image == DkImageFormat_R32_Float) {
        float z;
        memcpy(&z, w, 4);
        snprintf(b, sizeof b, "%.7f stencil %02X", z, c.image == DkImageFormat_ZF32_X24S8 ? w[1] & 0xFF : 0);
    } else
        snprintf(b, sizeof b, "%08X", w[0]);
    return b;
}
}  // namespace

void pixel_history_set(const uint32_t* xy, uint32_t points) {
    for (uint32_t i = 0; i < std::min(points, kPoints); i++) g_points[i] = {xy[i * 2], xy[i * 2 + 1]};
    g_count = std::min(points, kPoints);
}

void pixel_history_draw(uint32_t draw, Surface* const* colors, Surface* depth) {
    const uint32_t points = g_count;
    if (!points || g_pending) return;
    if (!g_block) {
        DkMemBlockMaker m;
        dkMemBlockMakerDefaults(&m, R.device, kCopies * kStride);
        m.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached;
        g_block = dkMemBlockCreate(&m);
        if (!g_block) return;
    }
    g_frame = R.frame;
    bool any = false;
    auto copy = [&](Surface* s) {
        if (!s || !s->img.valid || s->width != 1280 || s->height != 720) return;
        if (!any) sync_transfer_begin(true);
        any = true;
        DkImageView v;
        dkImageViewDefaults(&v, &s->img.image);
        for (uint32_t i = 0; i < points && g_copies.size() < kCopies; i++) {
            const DkImageRect rect = {g_points[i].x * s->img.pw / 1280, g_points[i].y * s->img.ph / 720, 0, 1, 1, 1};
            const DkCopyBuf dst = {dkMemBlockGetGpuAddr(g_block) + g_copies.size() * kStride, 0, 0};
            dkCmdBufCopyImageToBuffer(R.cmd, &v, &rect, &dst, 0);
            g_copies.push_back({draw, s->addr, s->format, s->fmt.image, uint8_t(i), s->isDepth});
        }
    };
    for (int i = 0; i < 8; i++) copy(colors[i]);
    copy(depth);
    if (any) sync_barrier(DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache, SyncWhy::TransferAfter);
}

void pixel_history_frame() {
    if (g_copies.empty()) return;
    if (R.frame != g_frame) g_pending = true;
    if (!g_pending || !frame_done(g_frame)) return;
    const auto* raw = static_cast<const uint8_t*>(dkMemBlockGetCpuAddr(g_block));
    std::map<std::pair<uint32_t, uint32_t>, std::string> last;  // by surface (and kind) and point
    for (size_t i = 0; i < g_copies.size(); i++) {
        const Copy& c = g_copies[i];
        const std::string now = text(c, raw + i * kStride);
        std::string& before = last[{c.addr + (c.depth ? 1 : 0), c.point}];
        if (now == before) continue;
        LOG("[pixel] (%u,%u) draw #%u %s %08X f%X: %s -> %s", g_points[c.point].x, g_points[c.point].y, c.draw,
            c.depth ? "depth" : "color", c.addr, c.format, before.empty() ? "?" : before.c_str(), now.c_str());
        before = now;
    }
    LOG("[pixel] done: %zu copies of frame %llu", g_copies.size(), (unsigned long long)g_frame);
    g_copies.clear();
    g_pending = false;
    g_count = 0;
}
}  // namespace gfxdk
