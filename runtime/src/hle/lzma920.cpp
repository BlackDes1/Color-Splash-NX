// lzma920.rpl: the LZMA SDK's raw decoders, which the game's own 7z reader (02345590) calls for the ink animations in
// content/ink/*.7z. The guest's CLzmaDec keeps what its caller reads and writes (dic, dicPos, dicBufSize, at their places
// in SDK 9.20); everything else lives in a host decoder of the same SDK.
#include "../runtime.h"

#include <cstdlib>
#include <mutex>
#include <unordered_map>

#include "../../third_party/lzma/Lzma2Dec.h"

namespace {
constexpr uint32_t kProbs = 0x10, kDic = 0x14, kDicPos = 0x24, kDicBufSize = 0x28;
const ISzAlloc kAlloc = {[](ISzAllocPtr, size_t n) { return malloc(n); }, [](ISzAllocPtr, void* p) { free(p); }};

// The guest's struct is on its caller's stack; two threads have two stacks.
std::mutex g_lock;
std::unordered_map<uint32_t, CLzma2Dec> g_decoders;
CLzma2Dec& decoder(uint32_t guest) {
    std::lock_guard<std::mutex> l(g_lock);
    auto [it, fresh] = g_decoders.try_emplace(guest);
    if (fresh) Lzma2Dec_CONSTRUCT(&it->second)
    return it->second;  // stays in place when others come and go
}

template <class F> void decode(Cpu* c, F run) {
    const uint32_t guest = arg(c, 0), length = arg(c, 3), status = arg(c, 5);
    CLzmaDec& d = decoder(guest).decoder;
    d.dic = static_cast<Byte*>(mem::ptr(ld32(guest + kDic)));
    d.dicPos = ld32(guest + kDicPos);
    d.dicBufSize = ld32(guest + kDicBufSize);
    SizeT bytes = ld32(length);
    ELzmaStatus state = LZMA_STATUS_NOT_SPECIFIED;
    const SRes result = run(arg(c, 1), static_cast<const Byte*>(mem::ptr(arg(c, 2))), &bytes, ELzmaFinishMode(arg(c, 4)), &state);
    st32(guest + kDicPos, uint32_t(d.dicPos));
    st32(length, uint32_t(bytes));
    st32(status, state);
    if (result) LOG("[lzma] error %d at byte %u of %u", result, uint32_t(d.dicPos), uint32_t(d.dicBufSize));
    ret(c, uint32_t(result));
}
}  // namespace

HLE(lzma920, LzmaDec_AllocateProbs) {
    const SRes result = LzmaDec_AllocateProbs(&decoder(arg(c, 0)).decoder, static_cast<const Byte*>(mem::ptr(arg(c, 1))), arg(c, 2), &kAlloc);
    st32(arg(c, 0) + kProbs, result ? 0 : 1);  // only ever compared with 0
    ret(c, uint32_t(result));
}
HLE(lzma920, LzmaDec_Init) {
    LzmaDec_Init(&decoder(arg(c, 0)).decoder);
    st32(arg(c, 0) + kDicPos, 0);
}
HLE(lzma920, LzmaDec_DecodeToDic) {
    decode(c, [&](auto... a) { return LzmaDec_DecodeToDic(&decoder(arg(c, 0)).decoder, a...); });
}
HLE(lzma920, LzmaDec_FreeProbs) {  // also the end of an LZMA2 stream
    CLzma2Dec& d = decoder(arg(c, 0));
    LOG("[lzma] unpacked %u of %u bytes", uint32_t(d.decoder.dicPos), uint32_t(d.decoder.dicBufSize));
    LzmaDec_FreeProbs(&d.decoder, &kAlloc);
    st32(arg(c, 0) + kProbs, 0);
    std::lock_guard<std::mutex> l(g_lock);
    g_decoders.erase(arg(c, 0));
}
HLE(lzma920, Lzma2Dec_AllocateProbs) {
    const SRes result = Lzma2Dec_AllocateProbs(&decoder(arg(c, 0)), Byte(arg(c, 1)), &kAlloc);
    st32(arg(c, 0) + kProbs, result ? 0 : 1);
    ret(c, uint32_t(result));
}
HLE(lzma920, Lzma2Dec_Init) {
    Lzma2Dec_Init(&decoder(arg(c, 0)));
    st32(arg(c, 0) + kDicPos, 0);
}
HLE(lzma920, Lzma2Dec_DecodeToDic) {
    decode(c, [&](auto... a) { return Lzma2Dec_DecodeToDic(&decoder(arg(c, 0)), a...); });
}
