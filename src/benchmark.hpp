#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

struct BenchmarkResult {
    std::string lock_name;
    int num_threads = 0;
    int cs_work_ns = 0;
    double throughput_ops_per_sec = 0.0;
    double avg_waiting_time_ms = 0.0;
    double waiting_time_variance = 0.0;
    double fairness_score = 0.0;
    double cpu_utilization_percent = 0.0;
    long long total_ops = 0;
};

class BenchmarkRunner {
public:
    BenchmarkRunner(int num_threads, int iterations, int cs_work_ns, std::string lock_name);

    template <typename LockType>
    BenchmarkResult run_lock();

    template <typename DtsType>
    BenchmarkResult run_dts(DtsType& dts);

private:
    using Clock = std::chrono::high_resolution_clock;
    using TimePoint = Clock::time_point;

    static void simulate_work(int work_ns);
    BenchmarkResult summarize(const std::vector<double>& wait_ms,
                              const std::vector<double>& hold_ms,
                              double elapsed_seconds) const;

    int num_threads_;
    int iterations_;
    int cs_work_ns_;
    std::string lock_name_;
};

template <typename LockType>
BenchmarkResult BenchmarkRunner::run_lock() {
    LockType lock;
    long long shared_counter = 0;
    const int total_ops = num_threads_ * iterations_;
    std::vector<double> wait_ms(static_cast<std::size_t>(total_ops), 0.0);
    std::vector<double> hold_ms(static_cast<std::size_t>(total_ops), 0.0);
    std::vector<std::thread> threads;
    threads.reserve(static_cast<std::size_t>(num_threads_));

    const auto start = Clock::now();
    for (int thread_id = 0; thread_id < num_threads_; ++thread_id) {
        threads.emplace_back([&, thread_id] {
            for (int iteration = 0; iteration < iterations_; ++iteration) {
                const int index = thread_id * iterations_ + iteration;
                const auto request_time = Clock::now();
                lock.lock();
                const auto enter_time = Clock::now();
                simulate_work(cs_work_ns_);
                ++shared_counter;
                lock.unlock();
                const auto exit_time = Clock::now();

                wait_ms[static_cast<std::size_t>(index)] =
                    std::chrono::duration<double, std::milli>(enter_time - request_time).count();
                hold_ms[static_cast<std::size_t>(index)] =
                    std::chrono::duration<double, std::milli>(exit_time - enter_time).count();
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }
    const auto end = Clock::now();

    if (shared_counter != total_ops) {
        throw std::runtime_error("benchmark counter mismatch for " + lock_name_);
    }

    const double elapsed_seconds = std::chrono::duration<double>(end - start).count();
    return summarize(wait_ms, hold_ms, elapsed_seconds);
}

template <typename DtsType>
BenchmarkResult BenchmarkRunner::run_dts(DtsType& dts) {
    long long shared_counter = 0;
    const int total_ops = num_threads_ * iterations_;
    std::vector<double> wait_ms(static_cast<std::size_t>(total_ops), 0.0);
    std::vector<double> hold_ms(static_cast<std::size_t>(total_ops), 0.0);
    std::vector<std::thread> threads;
    threads.reserve(static_cast<std::size_t>(num_threads_));

    const auto start = Clock::now();
    for (int thread_id = 0; thread_id < num_threads_; ++thread_id) {
        threads.emplace_back([&, thread_id] {
            for (int iteration = 0; iteration < iterations_; ++iteration) {
                const int index = thread_id * iterations_ + iteration;
                const auto request_time = Clock::now();
                dts.acquire([&, index, request_time] {
                    const auto enter_time = Clock::now();
                    simulate_work(cs_work_ns_);
                    ++shared_counter;
                    const auto exit_time = Clock::now();

                    wait_ms[static_cast<std::size_t>(index)] =
                        std::chrono::duration<double, std::milli>(enter_time - request_time).count();
                    hold_ms[static_cast<std::size_t>(index)] =
                        std::chrono::duration<double, std::milli>(exit_time - enter_time).count();
                });
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }
    const auto end = Clock::now();

    if (shared_counter != total_ops) {
        throw std::runtime_error("benchmark counter mismatch for " + lock_name_);
    }

    const double elapsed_seconds = std::chrono::duration<double>(end - start).count();
    return summarize(wait_ms, hold_ms, elapsed_seconds);
}
