#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

class DelegatedTokenSemaphore {
public:
    struct Config {
        bool delegation_enabled = true;
        std::size_t max_batch_size = 64;
        bool fifo_queue = true;
    };

    explicit DelegatedTokenSemaphore(Config config = {}) : config_(config) {
        if (config_.max_batch_size == 0) {
            config_.max_batch_size = 1;
        }
    }

    DelegatedTokenSemaphore(const DelegatedTokenSemaphore&) = delete;
    DelegatedTokenSemaphore& operator=(const DelegatedTokenSemaphore&) = delete;

    void acquire(std::function<void()> critical_section) {
        acquire_impl(std::move(critical_section));
    }

    template <typename Function,
              typename = std::enable_if_t<std::is_invocable_r_v<void, Function&>>>
    void acquire(Function&& critical_section) {
        acquire_impl(std::forward<Function>(critical_section));
    }

    static DelegatedTokenSemaphore token_only() {
        return DelegatedTokenSemaphore(Config{false, 1, true});
    }

    static DelegatedTokenSemaphore batch_one() {
        return DelegatedTokenSemaphore(Config{true, 1, true});
    }

    static DelegatedTokenSemaphore non_fifo(std::size_t max_batch_size = 64) {
        return DelegatedTokenSemaphore(Config{true, max_batch_size, false});
    }

private:
    struct DelegatedRequest {
        std::function<void()> task;
        std::promise<void> done;
        std::atomic<bool> claimed{false};
    };

    template <typename Function>
    void acquire_impl(Function&& critical_section) {
        bool expected = true;
        if (token_available_.compare_exchange_strong(
                expected, false, std::memory_order_acquire, std::memory_order_relaxed)) {
            run_as_combiner(std::forward<Function>(critical_section));
            return;
        }

        if (!config_.delegation_enabled) {
            acquire_token_only(std::forward<Function>(critical_section));
            return;
        }

        delegate_and_wait(std::function<void()>(std::forward<Function>(critical_section)));
    }

    template <typename Function>
    void acquire_token_only(Function&& critical_section) {
        for (;;) {
            bool expected = true;
            if (token_available_.compare_exchange_weak(
                    expected, false, std::memory_order_acquire, std::memory_order_relaxed)) {
                try {
                    critical_section();
                    token_available_.store(true, std::memory_order_release);
                    wake_all();
                } catch (...) {
                    token_available_.store(true, std::memory_order_release);
                    wake_all();
                    throw;
                }
                return;
            }

            std::unique_lock<std::mutex> lock(wait_mutex_);
            token_cv_.wait(lock, [this] {
                return token_available_.load(std::memory_order_acquire);
            });
        }
    }

    void delegate_and_wait(std::function<void()> critical_section) {
        auto request = std::make_shared<DelegatedRequest>();
        request->task = std::move(critical_section);
        std::future<void> future = request->done.get_future();
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            delegation_queue_.push_back(request);
        }

        wake_all();
        for (;;) {
            if (future.wait_for(std::chrono::nanoseconds(0)) == std::future_status::ready) {
                future.get();
                return;
            }

            bool expected = true;
            if (token_available_.compare_exchange_strong(
                    expected, false, std::memory_order_acquire, std::memory_order_relaxed)) {
                run_promoted_combiner(request);
                future.get();
                return;
            }

            std::unique_lock<std::mutex> lock(wait_mutex_);
            token_cv_.wait(lock, [&] {
                return token_available_.load(std::memory_order_acquire) ||
                       future.wait_for(std::chrono::nanoseconds(0)) == std::future_status::ready;
            });
        }
    }

    template <typename Function>
    void run_as_combiner(Function&& own_critical_section) {
        try {
            own_critical_section();
            drain_delegation_queue();
            token_available_.store(true, std::memory_order_release);
            wake_all();
        } catch (...) {
            token_available_.store(true, std::memory_order_release);
            wake_all();
            throw;
        }
    }

    void run_promoted_combiner(const std::shared_ptr<DelegatedRequest>& own_request) {
        try {
            run_request(own_request);
            drain_delegation_queue();
            token_available_.store(true, std::memory_order_release);
            wake_all();
        } catch (...) {
            token_available_.store(true, std::memory_order_release);
            wake_all();
            throw;
        }
    }

    void drain_delegation_queue() {
        for (std::size_t processed = 0; processed < config_.max_batch_size; ++processed) {
            std::shared_ptr<DelegatedRequest> request;
            if (!try_pop_request(request)) {
                break;
            }

            run_request(request);
        }
    }

    void run_request(const std::shared_ptr<DelegatedRequest>& request) {
        if (!request || request->claimed.exchange(true, std::memory_order_acq_rel)) {
            return;
        }

        try {
            request->task();
            request->done.set_value();
        } catch (...) {
            request->done.set_exception(std::current_exception());
        }
    }

    bool try_pop_request(std::shared_ptr<DelegatedRequest>& request) {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (delegation_queue_.empty()) {
            return false;
        }

        if (config_.fifo_queue || delegation_queue_.size() == 1) {
            request = std::move(delegation_queue_.front());
            delegation_queue_.pop_front();
            return true;
        }

        thread_local std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<std::size_t> dist(0, delegation_queue_.size() - 1);
        const std::size_t index = dist(rng);
        auto it = delegation_queue_.begin() + static_cast<std::ptrdiff_t>(index);
        request = std::move(*it);
        delegation_queue_.erase(it);
        return true;
    }

    void wake_all() {
        token_cv_.notify_all();
    }

    Config config_;
    std::atomic<bool> token_available_{true};
    std::mutex queue_mutex_;
    std::deque<std::shared_ptr<DelegatedRequest>> delegation_queue_;
    std::mutex wait_mutex_;
    std::condition_variable token_cv_;
};

