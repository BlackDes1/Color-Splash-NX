// guest_mutex.h under load: four threads, recursive locks, a counter only the mutex protects.
//   c++ -std=c++20 -O2 -pthread -Iruntime/src runtime/tools/guest_mutex_test.cpp -o t && ./t
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

#include "guest_mutex.h"

int main() {
    HMutex mx;
    long counter = 0, busy = 0;
    const int kThreads = 4, kRounds = 1000000;
    auto wait = [&](std::unique_lock<std::mutex>& lk, auto free) { mx.cv.wait(lk, free); };
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; t++)
        threads.emplace_back([&, t] {
            const void* self = &threads + t + 1;
            for (int i = 0; i < kRounds; i++) {
                if (i % 7 == 3) {
                    if (!mx.try_lock(self)) { mx.lock(self, wait); }
                } else
                    mx.lock(self, wait);
                mx.lock(self, wait);  // recursive
                if (busy++) abort();
                counter++;
                if (i % 1000 == 0) std::this_thread::yield();
                busy--;
                mx.unlock();
                mx.unlock();
            }
        });
    for (auto& t : threads) t.join();
    if (counter != long(kThreads) * kRounds || mx.owner.load() || mx.waiters.load() || mx.count) return puts("FAILED"), 1;
    puts("guest_mutex_test: ok");
}
