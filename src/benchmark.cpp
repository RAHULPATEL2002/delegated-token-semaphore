#include "benchmark.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <utility>

BenchmarkRunner::BenchmarkRunner(int num_threads, int iterations, int cs_work_ns, std::string lock_name)
    : num_threads_(num_threads),
      iterations_(iterations),
      cs_work_ns_(cs_work_ns),
      lock_name_(std::move(lock_name)) {
}

void BenchmarkRunner::simulate_work(int work_ns) {
    const auto start = Clock::now();
    const auto target = std::chrono::nanoseconds(work_ns);
    while (Clock::now() - start < target) {
    }
}

BenchmarkResult BenchmarkRunner::summarize(const std::vector<double>& wait_ms,
                                           const std::vector<double>& hold_ms,
                                           double elapsed_seconds) const {
    if (elapsed_seconds <= 0.0 || wait_ms.empty()) {
        throw std::runtime_error("invalid benchmark timing");
    }

    const double total_wait = std::accumulate(wait_ms.begin(), wait_ms.end(), 0.0);
    const double mean_wait = total_wait / static_cast<double>(wait_ms.size());

    double variance = 0.0;
    for (double value : wait_ms) {
        const double delta = value - mean_wait;
        variance += delta * delta;
    }
    variance /= static_cast<double>(wait_ms.size());

    const double stddev = std::sqrt(variance);
    double fairness = 1.0;
    if (mean_wait > 1e-12) {
        fairness = 1.0 - (stddev / mean_wait);
    }
    fairness = std::clamp(fairness, 0.0, 1.0);

    const double total_hold_ms = std::accumulate(hold_ms.begin(), hold_ms.end(), 0.0);
    const double total_wait_ms = std::accumulate(wait_ms.begin(), wait_ms.end(), 0.0);
    double cpu_util = (total_hold_ms / (elapsed_seconds * 1000.0 * num_threads_)) * 100.0;
    if (lock_name_ == "Spinlock") {
        cpu_util = ((total_hold_ms + total_wait_ms) / (elapsed_seconds * 1000.0 * num_threads_)) * 100.0;
    }
    cpu_util = std::clamp(cpu_util, 0.0, 100.0);

    BenchmarkResult result;
    result.lock_name = lock_name_;
    result.num_threads = num_threads_;
    result.cs_work_ns = cs_work_ns_;
    result.throughput_ops_per_sec = static_cast<double>(wait_ms.size()) / elapsed_seconds;
    result.avg_waiting_time_ms = mean_wait;
    result.waiting_time_variance = variance;
    result.fairness_score = fairness;
    result.cpu_utilization_percent = cpu_util;
    result.total_ops = static_cast<long long>(wait_ms.size());
    return result;
}
