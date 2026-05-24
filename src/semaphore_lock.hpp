#pragma once

#if __has_include(<semaphore>)
#include <semaphore>
#define DTS_HAS_STD_SEMAPHORE 1
#else
#define DTS_HAS_STD_SEMAPHORE 0
#endif

#include <condition_variable>
#include <mutex>

class SemaphoreLock {
public:
    void lock() {
#if DTS_HAS_STD_SEMAPHORE
        semaphore_.acquire();
#else
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return available_; });
        available_ = false;
#endif
    }

    void unlock() {
#if DTS_HAS_STD_SEMAPHORE
        semaphore_.release();
#else
        {
            std::lock_guard<std::mutex> lock(mutex_);
            available_ = true;
        }
        cv_.notify_one();
#endif
    }

private:
#if DTS_HAS_STD_SEMAPHORE
    std::counting_semaphore<1> semaphore_{1};
#else
    std::mutex mutex_;
    std::condition_variable cv_;
    bool available_ = true;
#endif
};

