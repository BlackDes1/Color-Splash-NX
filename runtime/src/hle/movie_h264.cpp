// The opening movie: the game's H264DEC and DMAE calls on FFmpeg (devkitPro's 7.1: NVDEC through nvtegra, or its
// software decoder when NVDEC does not open). What the calls get and give back (the work area's fields, one slot of the
// game's ring per delayed picture) is Project-Lumen-Etherion's runtime/src/hle/pmcs_movie.cpp (MPL-2.0), which decodes
// with Windows' Media Foundation. The game's demuxer hands over Annex B access units and owns 32 NV12 pictures.
#include "../runtime.h"
#include "../gx2/gx2_cmd.h"

#include <cstring>
#include <deque>
#include <utility>
#include <vector>

#ifdef WWHD_MOVIES
#include <switch.h>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
#include <libavutil/nvtegra.h>
}

namespace {
constexpr int kWidth = 1280, kHeight = 720;
constexpr uint32_t kPictureBytes = kWidth * kHeight * 3 / 2;
constexpr size_t kSlots = 32;

AVPixelFormat pick_nvtegra(AVCodecContext*, const AVPixelFormat* formats) {
    for (const AVPixelFormat* f = formats; *f != AV_PIX_FMT_NONE; f++)
        if (*f == AV_PIX_FMT_NVTEGRA) return *f;
    return formats[0];
}

struct Movie {
    AVCodecContext* ctx = nullptr;
    AVBufferRef* device = nullptr;
    AVPacket* packet = nullptr;
    AVFrame *frame = nullptr, *copy = nullptr;
    std::deque<uint32_t> slots;  // the game's pictures, in the order it gave them
    uint32_t callback = 0, user = 0, data = 0, length = 0, frames = 0;
    double pts = 0;
    uint64_t ticks = 0, worst = 0;
    struct Unit { std::vector<uint8_t> bytes; int64_t pts; };
    std::vector<Unit> early;  // what came before the first picture, for the software decoder if NVDEC fails

    void close() {
        if (frames)
            LOG("[movie] %u pictures, %.2f ms each (worst %.2f)", frames, armTicksToNs(ticks) / 1e6 / frames,
                armTicksToNs(worst) / 1e6);
        close_decoder();
        *this = Movie{};
    }

    void close_decoder() {
        av_frame_free(&frame);
        av_frame_free(&copy);
        av_packet_free(&packet);
        avcodec_free_context(&ctx);
        av_buffer_unref(&device);
    }

    bool open(bool nvdec) {
        // nvtegra gives its first caller the driver's static reference itself: closing the last device would free it
        // under the next one. One reference is kept for the process (found by ttt2-nx).
        static AVBufferRef* const driver = av_nvtegra_driver_init();
        nvdec = nvdec && driver;
        const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_H264);
        ctx = codec ? avcodec_alloc_context3(codec) : nullptr;
        packet = av_packet_alloc();
        frame = av_frame_alloc();
        copy = av_frame_alloc();
        if (!ctx || !packet || !frame || !copy) return false;
        ctx->width = kWidth;
        ctx->height = kHeight;
        const int hw = nvdec ? av_hwdevice_ctx_create(&device, AV_HWDEVICE_TYPE_NVTEGRA, nullptr, nullptr, 0) : -1;
        if (hw >= 0) {
            ctx->hw_device_ctx = av_buffer_ref(device);
            ctx->get_format = pick_nvtegra;
        }
        if (hw < 0) ctx->thread_count = 2;
        const int err = avcodec_open2(ctx, codec, nullptr);
        LOG("[movie] H.264 decoder: %s (device %d, open %d)", hw >= 0 ? "NVDEC" : "software", hw, err);
        return err >= 0;
    }

    // the decoded picture as the game's NV12: 1280 bytes a line, the colour lines right after the 720 bright ones
    bool store(uint32_t to) {
        const AVFrame* f = frame;
        if (frame->format == AV_PIX_FMT_NVTEGRA) {
            av_frame_unref(copy);
            if (av_hwframe_transfer_data(copy, frame, 0) < 0) return false;
            f = copy;
        }
        if (f->width != kWidth || f->height < kHeight) return false;
        uint8_t* out = mem::ptr(to);
        for (int y = 0; y < kHeight; y++) memcpy(out + y * kWidth, f->data[0] + y * f->linesize[0], kWidth);
        out += kWidth * kHeight;
        const bool nv12 = f->format == AV_PIX_FMT_NV12;
        if (!nv12 && f->format != AV_PIX_FMT_YUV420P) return false;
        for (int y = 0; y < kHeight / 2; y++, out += kWidth) {
            const uint8_t* u = f->data[1] + y * f->linesize[1];
            if (nv12) {
                memcpy(out, u, kWidth);
                continue;
            }
            const uint8_t* v = f->data[2] + y * f->linesize[2];
            for (int x = 0; x < kWidth / 2; x++) out[2 * x] = u[x], out[2 * x + 1] = v[x];
        }
        return true;
    }

    bool receive(Cpu* c, uint32_t work) {
        while (!slots.empty()) {
            const uint64_t t0 = armGetSystemTick();
            const int err = avcodec_receive_frame(ctx, frame);
            if (err == AVERROR(EAGAIN) || err == AVERROR_EOF) return true;
            if (err < 0) {
                LOG("[movie] decoding failed: %d", err);
                return false;
            }
            const uint32_t to = slots.front();
            if (!store(to)) {
                LOG("[movie] picture %u not usable: format %d, %dx%d", frames, frame->format, frame->width, frame->height);
                return false;
            }
            slots.pop_front();
            const uint64_t took = armGetSystemTick() - t0;
            ticks += took, worst = std::max(worst, took);
            const double time = double(frame->pts) / 1000.0;
            // the output list and the picture's fields, read by 024375BC and 02436248
            st32(work, 1), st32(work + 4, work + 16), st32(work + 8, user);
            st32(work + 16, work + 32);
            stf64(work + 40, time);
            st32(work + 32 + 68, to);
            if (++frames == 1 || frames % 300 == 0) LOG("[movie] picture %u, time %.1f, buffer %08X", frames, time, to);
            guest_call(c, callback, {work});
        }
        return true;
    }

    bool feed(Cpu* c, uint32_t work, const Unit& unit) {
        // FFmpeg reads a little past the end: a padded copy, which the packet owns
        if (av_new_packet(packet, int(unit.bytes.size())) < 0) return false;
        memcpy(packet->data, unit.bytes.data(), unit.bytes.size());
        packet->pts = packet->dts = unit.pts;
        const uint64_t t0 = armGetSystemTick();
        const int err = avcodec_send_packet(ctx, packet);
        ticks += armGetSystemTick() - t0;
        av_packet_unref(packet);
        if (err >= 0) return receive(c, work);
        LOG("[movie] access unit of %zu bytes refused: %d", unit.bytes.size(), err);
        return false;
    }

    bool execute(Cpu* c, uint32_t work, uint32_t to) {
        if (!data || !length || !to || !callback || !user || slots.size() >= kSlots) return false;
        if (!ctx && !open(true)) return false;
        const uint8_t* p = mem::ptr(data);
        const Unit unit{{p, p + length}, int64_t(pts * 1000.0)};
        slots.push_back(to);
        if (!frames) early.push_back(unit);
        if (feed(c, work, unit)) {
            if (frames) early.clear();
            return true;
        }
        if (!device) return false;
        // Ryujinx's NVDEC refuses this movie. After the first picture the software decoder starts at the next key picture.
        LOG("[movie] NVDEC failed after %u pictures: software decoder", frames);
        close_decoder();
        if (!open(false)) return false;
        bool ok = true;
        for (const Unit& u : std::exchange(early, {})) ok = feed(c, work, u) && ok;
        return ok;
    }

    void end(Cpu* c, uint32_t work) {
        if (!ctx) return;
        avcodec_send_packet(ctx, nullptr);  // the delayed pictures
        receive(c, work);
        slots.clear();
    }
} movie;
}  // namespace

HLE(h264, H264DECMemoryRequirement) {
    st32(arg(c, 4), 256);
    ret(c, arg(c, 2) == uint32_t(kWidth) && arg(c, 3) == uint32_t(kHeight) ? 0 : 0x100);
}
HLE(h264, H264DECInitParam) { movie.close(); ret(c, 0); }
HLE(h264, H264DECSetParam_FPTR_OUTPUT) { movie.callback = arg(c, 1); ret(c, 0); }
HLE(h264, H264DECSetParam_OUTPUT_PER_FRAME) { ret(c, 0); }
HLE(h264, H264DECSetParam_USER_MEMORY) { movie.user = ld32(arg(c, 1)); ret(c, 0); }
HLE(h264, H264DECOpen) { ret(c, 0); }
HLE(h264, H264DECBegin) { ret(c, 0); }
HLE(h264, H264DECSetBitstream) {
    movie.data = arg(c, 1), movie.length = arg(c, 2), movie.pts = c->f[1].ps0;
    ret(c, 0);
}
HLE(h264, H264DECExecute) { ret(c, movie.execute(c, arg(c, 0), arg(c, 1)) ? 0x80 : 0x100); }
HLE(h264, H264DECEnd) { movie.end(c, arg(c, 0)); ret(c, 0); }
HLE(h264, H264DECClose) { movie.close(); ret(c, 0); }

// The game's only DMA copy is one NV12 picture, as unswapped words: done at once, before the game sees the fence.
// The movie player ping-pongs two NV12 buffers without calling GX2Invalidate (on Wii U DMAE writes GPU-coherent memory).
// Drain the render thread before overwriting dst, then invalidate CPU_TEXTURE (0x42) so deko3d re-uploads both planes.
HLE(dmae, DMAECopyMem) {
    const uint32_t dst = arg(c, 0), src = arg(c, 1);
    const uint64_t bytes = uint64_t(arg(c, 2)) * 4;
    if (!dst || !src || arg(c, 3) || dst + bytes > 0x100000000ull || src + bytes > 0x100000000ull) return ret64(c, 0);
    gx2::sync_render_thread();
    memmove(mem::ptr(dst), mem::ptr(src), bytes);
    gx2::emit(gx2::OP_INVALIDATE, {0x42u, dst, uint32_t(bytes)});
    ret64(c, 1);
}
HLE(dmae, DMAEWaitDone) { ret(c, arg(c, 1) != 0); }
#endif
