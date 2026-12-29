// exp_heap.h against the plain walk over all free blocks it replaces: the same addresses for the same calls.
#include <chrono>
#include <cstdio>
#include <random>

#include "../src/hle/exp_heap.h"

static uint32_t plain(const ExpHeap& h, uint32_t size, int32_t align) {
    size = (size + 3) & ~3u;
    if (!size) size = 4;
    const uint32_t a = std::max<uint32_t>(align < 0 ? -align : align, 4);
    if (align >= 0) {
        for (auto& [bs, bsz] : h.free)
            if (const uint32_t user = (bs + a - 1) & ~(a - 1); user + size <= bs + bsz) return user;
    } else {
        for (auto it = h.free.rbegin(); it != h.free.rend(); ++it)
            if (const uint32_t user = (it->first + it->second - size) & ~(a - 1); it->second >= size && user >= it->first) return user;
    }
    return 0;
}

int main() {
    std::mt19937 rnd(1);
    uint64_t calls = 0, full = 0;
    size_t most = 0;
    for (uint32_t heapSize : {0x40u, 0xFFCu, 0x1000u, 0x1004u, 0x23450u, 0x400000u, 0x2000000u}) {
        for (int round = 0; round < 6; round++) {
            ExpHeap h;
            const uint32_t start = 0x10000040 + (rnd() % 0x3000 & ~3u);
            h.init(start, start + heapSize);
            std::vector<uint32_t> live;
            for (int i = 0; i < 40000; i++) {
                if (i == 20000) h.index_all();  // (as after a save state)
                if (live.empty() || rnd() % 100 < (i / 4000 % 2 ? 45u : 60u)) {
                    const uint32_t size = rnd() % 50 == 0 ? rnd() % (heapSize / 4 + 1) : rnd() % 4 ? rnd() % 200 : rnd() % 9000;
                    const int32_t align = (4 << rnd() % (rnd() % 8 ? 5 : 12)) * (rnd() % 2 ? 1 : -1);
                    const uint32_t want = plain(h, size, align), got = h.alloc(size, align);
                    calls++;
                    if (want != got) return printf("heap %X call %d: size %X align %d: %08X, not %08X\n", heapSize, i, size, align, got, want), 1;
                    if (got) live.push_back(got); else full++;
                } else {
                    std::swap(live[rnd() % live.size()], live.back());
                    if (!h.release(live.back())) return printf("a live block is unknown\n"), 1;
                    live.pop_back();
                }
                most = std::max(most, h.free.size());
                if (i % 512 == 0) {
                    const auto tree = h.tree;
                    h.index_all();
                    if (tree != h.tree) return printf("heap %X call %d: the index is wrong\n", heapSize, i), 1;
                }
            }
            for (uint32_t p : live) h.release(p);
            if (h.free.size() != 1 || h.total_free() != heapSize || h.tree[1] != heapSize) return printf("not empty at the end\n"), 1;
        }
    }
    printf("exp_heap: %llu allocations the same (%llu of them full), up to %zu free blocks\n", (unsigned long long)calls,
           (unsigned long long)full, most);
}
