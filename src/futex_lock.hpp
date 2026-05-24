#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>

class FutexLock {
public:
    void lock() {
        std::unique_lock<std::mutex> wait_lock(wait_mutex_);
        if (state_.load(std::memory_order_acquire) != 0) {
            ++waiters_;
            state_.store(2, std::memory_order_release);
            cv_.wait(wait_lock, [this] {
                return state_.load(std::memory_order_acquire) == 0;
            });
            --waiters_;
        }
        state_.store(waiters_ > 0 ? 2 : 1, std::memory_order_release);
    }

    void unlock() {
        std::lock_guard<std::mutex> wait_lock(wait_mutex_);
        state_.store(0, std::memory_order_release);
        if (waiters_ > 0) {
            cv_.notify_one();
        }
    }

private:
    std::atomic<int> state_{0};
    int waiters_ = 0;
    std::mutex wait_mutex_;
    std::condition_variable cv_;
};
