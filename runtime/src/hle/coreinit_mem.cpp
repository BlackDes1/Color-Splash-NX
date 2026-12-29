// coreinit MEM heaps (expanded heap, frame heap) and memory utilities.
// Heap bookkeeping is kept host-side; the guest heap handle is the heap's start address.
#include <map>
#include <mutex>
#include <unordered_map>

#include "../runtime.h"
#include "../overlay/hostui.h"
#include "../write_watch.h"
#include "exp_heap.h"

namespace {

struct FrmHeap {
    uint32_t start, end, head, tail;
};

std::mutex g_mem_mutex;
std::unordered_map<uint32_t, ExpHeap*> g_exp;
uint32_t g_last_exp_addr = 0;
ExpHeap* g_last_exp_ptr = nullptr;
std::unordered_map<uint32_t, FrmHeap*> g_frm;
uint32_t g_default_heap = 0, g_mem1_heap = 0, g_fg_heap = 0;

inline ExpHeap* find_exp(uint32_t heap) {
    if (heap && heap == g_last_exp_addr) return g_last_exp_ptr;
    auto it = g_exp.find(heap);
    if (it == g_exp.end()) return nullptr;
    g_last_exp_addr = heap;
    g_last_exp_ptr = it->second;
    return it->second;
}

constexpr uint32_t kHeapHeader = 0x40;

uint32_t create_exp(uint32_t start, uint32_t size) {
    auto* h = new ExpHeap();
    h->init(start + kHeapHeader, start + size);
    st32(start, 0x45585048);  // "EXPH"
    // Color Splash's delete operator walks the guest heap tree (0x02414908) and checks the exclusive end
    st32(start + 0x18, h->start);
    st32(start + 0x1c, h->end);
    g_exp[start] = h;
    return start;
}

uint32_t create_frm(uint32_t start, uint32_t size) {
    auto* h = new FrmHeap{start + kHeapHeader, start + size, start + kHeapHeader, start + size};
    st32(start, 0x46524D48);  // "FRMH"
    st32(start + 0x18, h->start);
    st32(start + 0x1c, h->end);
    g_frm[start] = h;
    return start;
}

uint32_t exp_alloc(uint32_t heap, uint32_t size, int32_t align) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    ExpHeap* h = find_exp(heap);
    if (!h) {
        LOG("[mem] alloc from unknown exp heap %08X", heap);
        return 0;
    }
    uint32_t p = h->alloc(size, align);
    TRACE("[mem] exp alloc heap=%08X size=%X align=%d -> %08X", heap, size, align, p);
    if (!p) LOG("[mem] exp heap %08X out of memory (size %X align %d, free %X)", heap, size, align, h->total_free());
    return p;
}

uint32_t frm_alloc(uint32_t heap, uint32_t size, int32_t align) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    auto it = g_frm.find(heap);
    if (it == g_frm.end()) return 0;
    FrmHeap* h = it->second;
    uint32_t a = (uint32_t)(align < 0 ? -align : align);
    if (a < 4) a = 4;
    size = (size + 3) & ~3u;
    if (align >= 0) {
        uint32_t p = (h->head + a - 1) & ~(a - 1);
        if (p + size > h->tail) return 0;
        h->head = p + size;
        return p;
    }
    uint32_t p = (h->tail - size) & ~(a - 1);
    if (p < h->head) return 0;
    h->tail = p;
    return p;
}

}  // namespace

// called at boot by main
void mem_setup_heaps(uint32_t data_end) {
    uint32_t start = (data_end + 0xFFF) & ~0xFFFu;
    g_default_heap = create_exp(start, mem::kMem2End - start);
    g_mem1_heap = create_frm(mem::kMem1, mem::kMem1Size);
    g_fg_heap = create_frm(mem::kFgBucket, mem::kFgBucketSize);
    LOG("[mem] default heap %08X-%08X", start, mem::kMem2End);
}

uint32_t mem_default_alloc(uint32_t size, int32_t align) { return exp_alloc(g_default_heap, size, align); }
void mem_default_free(uint32_t p) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    g_exp[g_default_heap]->release(p);
}

// default heap function pointers (data imports)
static void default_alloc(Cpu* c) { ret(c, mem_default_alloc(arg(c, 0), 0x40)); }
static void default_alloc_ex(Cpu* c) { ret(c, mem_default_alloc(arg(c, 0), (int32_t)arg(c, 1))); }
static void default_free(Cpu* c) { if (arg(c, 0)) mem_default_free(arg(c, 0)); }

void mem_init_data_imports(uint32_t alloc_slot, uint32_t alloc_ex_slot, uint32_t free_slot) {
    if (alloc_slot) st32(alloc_slot, dispatch::register_host(default_alloc, "MEMAllocFromDefaultHeap"));
    if (alloc_ex_slot) st32(alloc_ex_slot, dispatch::register_host(default_alloc_ex, "MEMAllocFromDefaultHeapEx"));
    if (free_slot) st32(free_slot, dispatch::register_host(default_free, "MEMFreeToDefaultHeap"));
}

HLE(coreinit, MEMCreateExpHeapEx) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    TRACE("[mem] MEMCreateExpHeapEx(%08X, %X)", arg(c, 0), arg(c, 1));
    ret(c, create_exp(arg(c, 0), arg(c, 1)));
}
HLE(coreinit, MEMDestroyExpHeap) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    auto it = g_exp.find(arg(c, 0));
    if (it != g_exp.end()) {
        if (g_last_exp_addr == arg(c, 0)) { g_last_exp_addr = 0; g_last_exp_ptr = nullptr; }
        delete it->second;
        g_exp.erase(it);
    }
    ret(c, arg(c, 0));
}
HLE(coreinit, MEMInitAllocatorForExpHeap) {
    const uint32_t a=arg(c,0);
    std::string skip;
    const bool disabled=c->lr==0x0243348C && hostui::get("skipIntroMovie",skip) && skip=="1";
    if(disabled) LOG("[movie] skipping intro by request");
    st32(a+4,disabled ? 0 : arg(c,1));
    st32(a+8,arg(c,2));
}
HLE(coreinit, MEMAllocFromAllocator) {
    const auto a=arg(c,0),heap=ld32(a+4);
    ret(c,heap ? exp_alloc(heap,arg(c,1),int32_t(ld32(a+8))) : 0);
}
HLE(coreinit, MEMFreeToAllocator) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    if (uint32_t p = arg(c, 1))
        if (ExpHeap* h = find_exp(ld32(arg(c, 0) + 4))) h->release(p);
}
HLE(coreinit, MEMAllocFromExpHeapEx) {
    uint32_t size = arg(c,1);
    ret(c, exp_alloc(arg(c,0),size,(int32_t)arg(c,2)));
}
HLE(coreinit, MEMFreeToExpHeap) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    if (uint32_t p = arg(c, 1))
        if (ExpHeap* h = find_exp(arg(c, 0))) h->release(p);
}
HLE(coreinit, MEMGetAllocatableSizeForExpHeapEx) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    auto it = g_exp.find(arg(c, 0));
    int32_t a = (int32_t)arg(c, 1);
    uint32_t r = it == g_exp.end() ? 0 : it->second->largest((uint32_t)(a < 0 ? -a : a) | 4);
    TRACE("[mem] allocatable(heap=%08X align=%d) -> %X", arg(c, 0), a, r);
    ret(c, r);
}
HLE(coreinit, MEMGetTotalFreeSizeForExpHeap) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    auto it = g_exp.find(arg(c, 0));
    ret(c, it == g_exp.end() ? 0 : it->second->total_free());
}

HLE(coreinit, MEMCreateFrmHeapEx) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    TRACE("[mem] MEMCreateFrmHeapEx(%08X, %X)", arg(c, 0), arg(c, 1));
    ret(c, create_frm(arg(c, 0), arg(c, 1)));
}
HLE(coreinit, MEMDestroyFrmHeap) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    g_frm.erase(arg(c, 0));
    ret(c, arg(c, 0));
}
HLE(coreinit, MEMAllocFromFrmHeapEx) {
    uint32_t p = frm_alloc(arg(c, 0), arg(c, 1), (int32_t)arg(c, 2));
    TRACE("[mem] frm alloc heap=%08X size=%X align=%d -> %08X", arg(c, 0), arg(c, 1), (int32_t)arg(c, 2), p);
    ret(c, p);
}
HLE(coreinit, MEMGetAllocatableSizeForFrmHeapEx) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    auto it = g_frm.find(arg(c, 0));
    if (it == g_frm.end()) { ret(c, 0); return; }
    uint32_t a = (uint32_t)std::abs((int32_t)arg(c, 1));
    if (a < 4) a = 4;
    uint32_t p = (it->second->head + a - 1) & ~(a - 1);
    uint32_t r = p < it->second->tail ? it->second->tail - p : 0;
    TRACE("[mem] frm allocatable(heap=%08X) -> %X", arg(c, 0), r);
    ret(c, r);
}

HLE(coreinit, MEMGetBaseHeapHandle) {
    // base heap slots: 0 = MEM1, 1 = MEM2 (default heap), 8 = foreground bucket
    uint32_t arena = arg(c, 0);
    ret(c, arena == 0 ? g_mem1_heap : arena == 1 ? g_default_heap : arena == 8 ? g_fg_heap : 0);
}

#ifdef WWHD_WRITE_WATCH
#include <functional>
void wwhd_ww_block(const char* name, uint32_t lr, uint32_t dst, uint32_t n, const std::function<void()>& op);  // guest_write_watch.cpp
#endif
#ifdef WWHD_WRITE_WATCH
HLE(coreinit, OSBlockMove) { wwhd_ww_block("OSBlockMove", c->lr, arg(c, 0), arg(c, 2), [&] { memmove(mem::ptr(arg(c, 0)), mem::ptr(arg(c, 1)), arg(c, 2)); }); ret(c, arg(c, 0)); }
#else
HLE(coreinit, OSBlockMove) { memmove(mem::ptr(arg(c, 0)), mem::ptr(arg(c, 1)), arg(c, 2)); ret(c, arg(c, 0)); }
#endif
#ifdef WWHD_WRITE_WATCH
HLE(coreinit, OSBlockSet) { wwhd_ww_block("OSBlockSet", c->lr, arg(c, 0), arg(c, 2), [&] { memset(mem::ptr(arg(c, 0)), (int)arg(c, 1), arg(c, 2)); }); ret(c, arg(c, 0)); }
#else
HLE(coreinit, OSBlockSet) { memset(mem::ptr(arg(c, 0)), (int)arg(c, 1), arg(c, 2)); ret(c, arg(c, 0)); }
#endif
#ifdef WWHD_WRITE_WATCH
HLE(coreinit, memcpy) { wwhd_ww_block("memcpy", c->lr, arg(c, 0), arg(c, 2), [&] { memcpy(mem::ptr(arg(c, 0)), mem::ptr(arg(c, 1)), arg(c, 2)); }); ret(c, arg(c, 0)); }
#else
HLE(coreinit, memcpy) { memcpy(mem::ptr(arg(c, 0)), mem::ptr(arg(c, 1)), arg(c, 2)); ret(c, arg(c, 0)); }
#endif
#ifdef WWHD_WRITE_WATCH
HLE(coreinit, memmove) { wwhd_ww_block("memmove", c->lr, arg(c, 0), arg(c, 2), [&] { memmove(mem::ptr(arg(c, 0)), mem::ptr(arg(c, 1)), arg(c, 2)); }); ret(c, arg(c, 0)); }
#else
HLE(coreinit, memmove) { memmove(mem::ptr(arg(c, 0)), mem::ptr(arg(c, 1)), arg(c, 2)); ret(c, arg(c, 0)); }
#endif
#ifdef WWHD_WRITE_WATCH
HLE(coreinit, memset) { wwhd_ww_block("memset", c->lr, arg(c, 0), arg(c, 2), [&] { memset(mem::ptr(arg(c, 0)), (int)arg(c, 1), arg(c, 2)); }); ret(c, arg(c, 0)); }
#else
HLE(coreinit, memset) { memset(mem::ptr(arg(c, 0)), (int)arg(c, 1), arg(c, 2)); ret(c, arg(c, 0)); }
#endif

// caches are coherent on the host. Flushes and stores are the game saying "the GPU will read what I
// wrote here": a hint for the Vulkan buffer cache (write_watch.h; a no-op unless it is on).
HLE(coreinit, DCFlushRange) { wwatch::hint(arg(c, 0), arg(c, 1)); }
HLE(coreinit, DCFlushRangeNoSync) { wwatch::hint(arg(c, 0), arg(c, 1)); }
HLE(coreinit, DCInvalidateRange) {}
HLE(coreinit, DCStoreRange) { wwatch::hint(arg(c, 0), arg(c, 1)); }
HLE(coreinit, DCStoreRangeNoSync) { wwatch::hint(arg(c, 0), arg(c, 1)); }
HLE(coreinit, DCZeroRange) { memset(mem::ptr(arg(c, 0) & ~31u), 0, ((arg(c, 0) & 31) + arg(c, 1) + 31) & ~31u); }
HLE(coreinit, OSIsAddressRangeDCValid) { ret(c, 1); }

// ---------------------------------------------------------------- save states: heap bookkeeping
#include <algorithm>
#include <vector>

#include "../savestate.h"
#include "state_metadata_validation.h"
void mem_ss_save(ss::Writer& w) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    w.u32(g_default_heap);
    w.u32(g_mem1_heap);
    w.u32(g_fg_heap);
    std::vector<uint32_t> keys;
    for (auto& [k, h] : g_exp) keys.push_back(k);
    std::sort(keys.begin(), keys.end());
    w.u32((uint32_t)keys.size());
    for (uint32_t k : keys) {
        ExpHeap* h = g_exp[k];
        w.u32(k);
        w.u32(h->start);
        w.u32(h->end);
        w.u32((uint32_t)h->free.size());
        for (auto& [a, n] : h->free) { w.u32(a); w.u32(n); }
        std::vector<std::pair<uint32_t, std::pair<uint32_t, uint32_t>>> b;
        b.reserve(h->bcount);
        for (const auto& sl : h->bslots)
            if (sl.key > 1) b.push_back({sl.key, {sl.start, sl.size}});
        std::sort(b.begin(), b.end());
        w.u32((uint32_t)b.size());
        for (auto& [u, v] : b) { w.u32(u); w.u32(v.first); w.u32(v.second); }
    }
    keys.clear();
    for (auto& [k, h] : g_frm) keys.push_back(k);
    std::sort(keys.begin(), keys.end());
    w.u32((uint32_t)keys.size());
    for (uint32_t k : keys) {
        w.u32(k);
        w.pod(*g_frm[k]);
    }
}

bool mem_ss_validate(ss::Reader r, std::string& why) {
    static_assert(sizeof(FrmHeap)==4*sizeof(uint32_t),"update full-state heap preflight for a new frame-heap schema");
    if (!ss::metadata::heaps(r)) { why = "corrupt mem section"; return false; }
    return true;
}

bool mem_ss_check(ss::Reader r, std::string& why) {
    if (!mem_ss_validate(r,why)) return false;
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    uint32_t d = r.u32(), m1 = r.u32(), fg = r.u32();
    if (d != g_default_heap || m1 != g_mem1_heap || fg != g_fg_heap) { why = "the base heaps differ (different game build?)"; return false; }
    return r.ok;
}

void mem_ss_load(ss::Reader& r) {
    std::lock_guard<std::mutex> lk(g_mem_mutex);
    g_default_heap = r.u32();
    g_mem1_heap = r.u32();
    g_fg_heap = r.u32();
    for (auto& [k, h] : g_exp) delete h;
    g_exp.clear();
    g_last_exp_addr = 0;
    g_last_exp_ptr = nullptr;
    uint32_t n = r.u32();
    for (uint32_t i = 0; i < n && r.ok; i++) {
        uint32_t k = r.u32();
        auto* h = new ExpHeap();
        h->start = r.u32();
        h->end = r.u32();
        uint32_t nf = r.u32();
        for (uint32_t j = 0; j < nf && r.ok; j++) {
            uint32_t a = r.u32();
            h->free[a] = r.u32();
        }
        uint32_t nb = r.u32();
        for (uint32_t j = 0; j < nb && r.ok; j++) {
            uint32_t u = r.u32(), s = r.u32(), z = r.u32();
            h->block_put(u, s, z);
        }
        h->index_all();
        g_exp[k] = h;
    }
    for (auto& [k, h] : g_frm) delete h;
    g_frm.clear();
    n = r.u32();
    for (uint32_t i = 0; i < n && r.ok; i++) {
        uint32_t k = r.u32();
        g_frm[k] = new FrmHeap(r.pod<FrmHeap>());
    }
}

// Block heaps keep their descriptor separate from the managed memory.
namespace { std::unordered_map<uint32_t, ExpHeap> block_heaps; }
HLE(coreinit, MEMInitBlockHeap) {
    std::lock_guard lock(g_mem_mutex);
    uint32_t handle = arg(c,0), start = arg(c,1), end = arg(c,2);
    if (!handle || start >= end) return ret(c,0);
    auto& heap = block_heaps[handle];
    heap = {};
    heap.init(start,end);
    st32(handle,0x424c4b48); // BLKH has an external backing range.
    st32(handle+0x18,start);
    st32(handle+0x1c,end);
    ret(c,handle);
}
HLE(coreinit, MEMAddBlockHeapTracking) {
    // Metadata grows on the host as needed.
    std::lock_guard lock(g_mem_mutex);
    ret(c,block_heaps.contains(arg(c,0)) ? 0 : -1);
}
HLE(coreinit, MEMAllocFromBlockHeapEx) {
    std::lock_guard lock(g_mem_mutex);
    auto i = block_heaps.find(arg(c,0));
    ret(c,i == block_heaps.end() ? 0 : i->second.alloc(arg(c,1),int32_t(arg(c,2))));
}
HLE(coreinit, MEMFreeToBlockHeap) {
    std::lock_guard lock(g_mem_mutex);
    auto i = block_heaps.find(arg(c,0));
    ret(c,i != block_heaps.end() && i->second.release(arg(c,1)) ? 0 : -1);
}
HLE(coreinit, MEMGetAllocatableSizeForBlockHeapEx) {
    std::lock_guard lock(g_mem_mutex);
    auto i = block_heaps.find(arg(c,0));
    uint32_t a = arg(c,1);
    if (int32_t(a)<0) a = 0u-a;
    ret(c,i == block_heaps.end() ? 0 : i->second.largest(a ? a : 4));
}
