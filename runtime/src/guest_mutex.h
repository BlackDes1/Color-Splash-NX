// OSMutex's host side (threads.cpp): recursive, owned by a thread. Taking and giving back a mutex nobody waits for is one
// atomic step each; only a thread that has to wait uses the host mutex and the condition variable. The game's heaps lock and
// unlock about 1,000 times a frame. Test: runtime/tools/guest_mutex_test.cpp.
#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>

struct HMutex {
    std::mutex m;  // held around the wait; the owner does not hold it
    std::condition_variable cv;
    std::atomic<const void*> owner{nullptr};
    int count = 0;                     // the owner's alone (owner's store and load order it between owners)
    std::atomic<uint32_t> waiters{0};  // threads waiting for it: an unlock wakes one only if there are any (on the
                                       // Switch a condition-variable signal is a kernel call even with no waiter)

    bool try_lock(const void* self) {
        const void* seen = owner.load(std::memory_order_relaxed);
        if (seen == self) {
            count++;
            return true;
        }
        if (seen || !owner.compare_exchange_strong(seen, self)) return false;
        count = 1;
        return true;
    }
    // wait(lk, free): returns, with lk held, when free() was true
    template <class Wait> void lock(const void* self, Wait wait) {
        if (try_lock(self)) return;
        std::unique_lock<std::mutex> lk(m);
        // counted before the owner is looked at again; unlock() clears the owner before it looks at the count: one of the
        // two sees the other (both sequentially consistent)
        waiters.fetch_add(1);
        while (!try_lock(self)) wait(lk, [this] { return owner.load() == nullptr; });
        waiters.fetch_sub(1);
    }
    void unlock() {
        if (--count > 0) return;
        count = 0;
        owner.store(nullptr);
        if (!waiters.load()) return;
        { std::lock_guard<std::mutex> lk(m); }  // a waiter between its look at the owner and its wait
        cv.notify_one();
    }
};
