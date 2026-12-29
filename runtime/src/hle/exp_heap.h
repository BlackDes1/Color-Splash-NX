// A coreinit expanded heap's bookkeeping, kept on the host: first fit from the bottom, or from the top with a negative
// alignment. Test: runtime/tools/exp_heap_test.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

struct ExpHeap {
    uint32_t start, end;                 // managed range
    std::map<uint32_t, uint32_t> free;   // addr -> size
    // Flat open-addressing table for allocated blocks: user addr -> {block start, block size}.
    // Eliminates per-allocation std::unordered_map node malloc/free overhead.
    struct BlockSlot {
        uint32_t key = 0;  // 0 = empty, 1 = tombstone, >= 4 = allocated guest addr
        uint32_t start = 0;
        uint32_t size = 0;
    };
    std::vector<BlockSlot> bslots;
    uint32_t bcount = 0;
    uint32_t bused = 0;  // live + tombstones

    void blocks_clear() {
        bslots.clear();
        bcount = bused = 0;
    }
    void blocks_grow(uint32_t want) {
        uint32_t cap = 64;
        while (cap < want) cap <<= 1;
        std::vector<BlockSlot> next(cap);
        const uint32_t mask = cap - 1;
        for (const auto& s : bslots) {
            if (s.key <= 1) continue;
            uint32_t i = (s.key * 0x9E3779B1u) >> (32 - __builtin_ctz(cap));
            while (next[i].key != 0) i = (i + 1) & mask;
            next[i] = s;
        }
        bslots.swap(next);
        bused = bcount;
    }
    void block_put(uint32_t user, uint32_t bs, uint32_t sz) {
        if (bslots.empty() || (bused + 1) * 10 >= bslots.size() * 6) {
            blocks_grow(std::max<uint32_t>(64, (bcount + 1) * 2));
        }
        const uint32_t mask = uint32_t(bslots.size()) - 1;
        const int shift = 32 - __builtin_ctz(uint32_t(bslots.size()));
        uint32_t i = (user * 0x9E3779B1u) >> shift;
        uint32_t tomb = ~0u;
        for (;;) {
            uint32_t k = bslots[i].key;
            if (k == 0) {
                uint32_t dst = tomb != ~0u ? tomb : i;
                if (tomb == ~0u) bused++;
                bslots[dst] = {user, bs, sz};
                bcount++;
                return;
            }
            if (k == user) {
                bslots[i].start = bs;
                bslots[i].size = sz;
                return;
            }
            if (k == 1 && tomb == ~0u) tomb = i;
            i = (i + 1) & mask;
        }
    }
    bool block_take(uint32_t user, uint32_t& out_start, uint32_t& out_size) {
        if (bslots.empty()) return false;
        const uint32_t mask = uint32_t(bslots.size()) - 1;
        const int shift = 32 - __builtin_ctz(uint32_t(bslots.size()));
        uint32_t i = (user * 0x9E3779B1u) >> shift;
        for (;;) {
            uint32_t k = bslots[i].key;
            if (k == 0) return false;
            if (k == user) {
                out_start = bslots[i].start;
                out_size = bslots[i].size;
                bslots[i].key = 1;
                bcount--;
                return true;
            }
            i = (i + 1) & mask;
        }
    }

    void init(uint32_t s, uint32_t e) {
        start = s;
        end = e;
        free.clear();
        blocks_clear();
        free[s] = e - s;
        index_all();
    }

    // The index: for each page the largest free block that starts in it, and a binary tree of the maxima above (node 1 is
    // the root, page p the node leaves + p). An allocation goes to the first page, from its side, that has a large enough
    // block, instead of along all the free blocks before it: thousands in Color Splash's fragmented main heap, which cost
    // up to 0.5 s of a frame at the start of a battle.
    static constexpr uint32_t kPageBits = 12;
    static constexpr uint32_t kNone = ~0u;
    std::vector<uint32_t> tree;
    uint32_t leaves = 0;

    uint32_t page_of(uint32_t addr) const { return (addr - start) >> kPageBits; }
    uint32_t page_max(uint32_t page) const {
        const uint64_t limit = uint64_t(start) + (uint64_t(page + 1) << kPageBits);
        uint32_t best = 0;
        for (auto it = free.lower_bound(start + (page << kPageBits)); it != free.end() && it->first < limit; ++it)
            best = std::max(best, it->second);
        return best;
    }
    void index_all() {
        const uint32_t pages = page_of(end) + 1;
        for (leaves = 1; leaves < pages;) leaves *= 2;
        tree.assign(leaves * 2, 0);
        for (auto& f : free) {
            uint32_t& leaf = tree[leaves + page_of(f.first)];
            leaf = std::max(leaf, f.second);
        }
        for (uint32_t n = leaves - 1; n; n--) tree[n] = std::max(tree[n * 2], tree[n * 2 + 1]);
    }
    // the free blocks on `page` changed
    void index_page(uint32_t page) {
        uint32_t n = leaves + page;
        uint32_t best = page_max(page);
        while (tree[n] != best) {
            tree[n] = best;
            if (n == 1) break;
            best = std::max(best, tree[n ^ 1]);
            n /= 2;
        }
    }
    void index(uint32_t addr) { index_page(page_of(addr)); }
    // the first page from `page` on, upwards or downwards, with a free block of at least `size`; kNone: none
    uint32_t find_page(uint32_t page, uint32_t size, bool down) const {
        uint32_t n = leaves + page;
        if (tree[n] >= size) return page;
        // up to the first neighbour on that side which has one, then down to its nearest page
        for (;; n /= 2) {
            if (n == 1) return kNone;
            if ((n & 1) == (down ? 1u : 0u) && tree[n ^ 1] >= size) break;
        }
        n ^= 1;
        while (n < leaves) {
            const uint32_t near = n * 2 + (down ? 1 : 0);
            n = tree[near] >= size ? near : near ^ 1;
        }
        return n - leaves;
    }

    uint32_t alloc(uint32_t size, int32_t align) {
        size = (size + 3) & ~3u;
        if (size == 0) size = 4;
        bool from_top = align < 0;
        uint32_t a = (uint32_t)(align < 0 ? -align : align);
        if (a < 4) a = 4;
        if (!from_top) {
            for (uint32_t page = find_page(0, size, false); page != kNone;) {
                for (auto it = free.lower_bound(start + (page << kPageBits)); it != free.end() && page_of(it->first) == page; ++it) {
                    uint32_t bs = it->first, bsz = it->second;
                    uint32_t user = (bs + a - 1) & ~(a - 1);
                    if (user + size > bs + bsz) continue;
                    take(it, user, size);
                    return user;
                }
                page = page + 1 < leaves ? find_page(page + 1, size, false) : kNone;
            }
        } else {
            for (uint32_t page = find_page(leaves - 1, size, true); page != kNone;) {
                for (auto it = page + 1 < leaves ? free.lower_bound(start + ((page + 1) << kPageBits)) : free.end();
                     it != free.begin() && page_of(std::prev(it)->first) == page;) {
                    --it;
                    uint32_t bs = it->first, bsz = it->second;
                    if (bsz < size) continue;
                    uint32_t user = (bs + bsz - size) & ~(a - 1);
                    if (user < bs) continue;
                    take(it, user, size);
                    return user;
                }
                page = page ? find_page(page - 1, size, true) : kNone;
            }
        }
        return 0;
    }

    void take(std::map<uint32_t, uint32_t>::iterator it, uint32_t user, uint32_t size) {
        uint32_t bs = it->first, bsz = it->second;
        uint32_t tail = bs + bsz - (user + size);
        if (user > bs) {
            it->second = user - bs;
            if (tail) free.emplace_hint(std::next(it), user + size, tail);
        } else {
            auto hint = free.erase(it);
            if (tail) free.emplace_hint(hint, user + size, tail);
        }
        block_put(user, user, size);
        const uint32_t p0 = page_of(bs);
        index_page(p0);
        if (tail) {
            const uint32_t p1 = page_of(user + size);
            if (p1 != p0) index_page(p1);
        }
    }

    bool release(uint32_t user) {
        uint32_t s = 0, sz = 0;
        if (!block_take(user, s, sz)) return false;
        // insert and coalesce
        auto n = free.emplace(s, sz).first;
        uint32_t next = s;  // (a block that ends up in the one before it)
        if (n != free.begin()) {
            auto p = std::prev(n);
            if (p->first + p->second == n->first) {
                p->second += n->second;
                free.erase(n);
                n = p;
            }
        }
        auto nx = std::next(n);
        if (nx != free.end() && n->first + n->second == nx->first) {
            n->second += nx->second;
            next = nx->first;
            free.erase(nx);
        }
        const uint32_t p0 = page_of(s), p1 = page_of(n->first), p2 = page_of(next);
        index_page(p0);
        if (p1 != p0) index_page(p1);
        if (p2 != p0 && p2 != p1) index_page(p2);
        return true;
    }

    uint32_t total_free() const {
        uint32_t t = 0;
        for (auto& f : free) t += f.second;
        return t;
    }
    uint32_t largest(uint32_t a) const {
        uint32_t best = 0;
        for (auto& f : free) {
            uint32_t user = (f.first + a - 1) & ~(a - 1);
            if (user < f.first + f.second) best = std::max(best, f.first + f.second - user);
        }
        return best & ~3u;
    }
};
