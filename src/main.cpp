#include "benchmark.hpp"
#include "dts.hpp"
#include "futex_lock.hpp"
#include "mutex_lock.hpp"
#include "semaphore_lock.hpp"
#include "spinlock.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

template <typename LockType>
bool correctness_lock(const std::string& name) {
    constexpr int num_threads = 8;
    constexpr int increments = 1000;
    LockType lock;
    long long counter = 0;
    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < increments; ++i) {
                lock.lock();
                ++counter;
                lock.unlock();
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    const bool ok = counter == static_cast<long long>(num_threads * increments);
    std::cerr << "Correctness " << name << ": " << (ok ? "PASS" : "FAIL") << std::endl;
    return ok;
}

bool correctness_dts(const std::string& name, DelegatedTokenSemaphore& dts) {
    constexpr int num_threads = 8;
    constexpr int increments = 1000;
    long long counter = 0;
    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < increments; ++i) {
                dts.acquire([&] {
                    ++counter;
                });
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    const bool ok = counter == static_cast<long long>(num_threads * increments);
    std::cerr << "Correctness " << name << ": " << (ok ? "PASS" : "FAIL") << std::endl;
    return ok;
}

void correctness_test() {
    bool all_ok = true;
    all_ok &= correctness_lock<Spinlock>("Spinlock");
    all_ok &= correctness_lock<MutexLock>("MutexLock");
    all_ok &= correctness_lock<SemaphoreLock>("SemaphoreLock");
    all_ok &= correctness_lock<FutexLock>("FutexLock");
    DelegatedTokenSemaphore dts;
    all_ok &= correctness_dts("DTS", dts);

    if (!all_ok) {
        throw std::runtime_error("one or more correctness tests failed");
    }
}

BenchmarkResult average_results(const std::vector<BenchmarkResult>& results) {
    if (results.empty()) {
        throw std::runtime_error("cannot average empty benchmark result set");
    }

    BenchmarkResult avg = results.front();
    avg.throughput_ops_per_sec = 0.0;
    avg.avg_waiting_time_ms = 0.0;
    avg.waiting_time_variance = 0.0;
    avg.fairness_score = 0.0;
    avg.cpu_utilization_percent = 0.0;
    avg.total_ops = 0;

    for (const auto& result : results) {
        avg.throughput_ops_per_sec += result.throughput_ops_per_sec;
        avg.avg_waiting_time_ms += result.avg_waiting_time_ms;
        avg.waiting_time_variance += result.waiting_time_variance;
        avg.fairness_score += result.fairness_score;
        avg.cpu_utilization_percent += result.cpu_utilization_percent;
        avg.total_ops += result.total_ops;
    }

    const double n = static_cast<double>(results.size());
    avg.throughput_ops_per_sec /= n;
    avg.avg_waiting_time_ms /= n;
    avg.waiting_time_variance /= n;
    avg.fairness_score /= n;
    avg.cpu_utilization_percent /= n;
    avg.total_ops /= static_cast<long long>(results.size());
    return avg;
}

void write_header(std::ofstream& file) {
    file << "lock_name,num_threads,cs_work_ns,throughput,avg_waiting_ms,variance,fairness,cpu_util,total_ops\n";
}

void write_result(std::ofstream& file, const BenchmarkResult& result) {
    file << result.lock_name << ','
         << result.num_threads << ','
         << result.cs_work_ns << ','
         << std::fixed << std::setprecision(6)
         << result.throughput_ops_per_sec << ','
         << result.avg_waiting_time_ms << ','
         << result.waiting_time_variance << ','
         << result.fairness_score << ','
         << result.cpu_utilization_percent << ','
         << result.total_ops << '\n';
    file.flush();
}

template <typename LockType>
BenchmarkResult run_average_lock(const std::string& name, int threads, int iterations, int cs_work_ns, int repeats) {
    std::vector<BenchmarkResult> results;
    results.reserve(static_cast<std::size_t>(repeats));
    for (int repeat = 0; repeat < repeats; ++repeat) {
        BenchmarkRunner runner(threads, iterations, cs_work_ns, name);
        results.push_back(runner.run_lock<LockType>());
    }
    return average_results(results);
}

BenchmarkResult run_average_dts(const std::string& name,
                                DelegatedTokenSemaphore::Config config,
                                int threads,
                                int iterations,
                                int cs_work_ns,
                                int repeats) {
    std::vector<BenchmarkResult> results;
    results.reserve(static_cast<std::size_t>(repeats));
    for (int repeat = 0; repeat < repeats; ++repeat) {
        DelegatedTokenSemaphore dts(config);
        BenchmarkRunner runner(threads, iterations, cs_work_ns, name);
        results.push_back(runner.run_dts(dts));
    }
    return average_results(results);
}

void run_full_matrix() {
    const std::vector<int> thread_counts{2, 4, 8, 16};
    const std::vector<int> cs_work_values{100, 500, 2000};
    constexpr int iterations = 10000;
    constexpr int repeats = 5;

    std::ofstream file("results/benchmark_results.csv");
    write_header(file);

    for (int threads : thread_counts) {
        for (int cs_work_ns : cs_work_values) {
            std::cerr << "Benchmark threads=" << threads << " cs_work_ns=" << cs_work_ns << std::endl;
            std::cerr << "  Spinlock" << std::endl;
            write_result(file, run_average_lock<Spinlock>("Spinlock", threads, iterations, cs_work_ns, repeats));
            std::cerr << "  MutexLock" << std::endl;
            write_result(file, run_average_lock<MutexLock>("MutexLock", threads, iterations, cs_work_ns, repeats));
            std::cerr << "  SemaphoreLock" << std::endl;
            write_result(file, run_average_lock<SemaphoreLock>("SemaphoreLock", threads, iterations, cs_work_ns, repeats));
            std::cerr << "  FutexLock" << std::endl;
            write_result(file, run_average_lock<FutexLock>("FutexLock", threads, iterations, cs_work_ns, repeats));
            std::cerr << "  DTS" << std::endl;
            write_result(file, run_average_dts("DTS",
                                               DelegatedTokenSemaphore::Config{true, 64, true},
                                               threads,
                                               iterations,
                                               cs_work_ns,
                                               repeats));
        }
    }
}

void run_ablation_study() {
    constexpr int threads = 16;
    constexpr int iterations = 10000;
    constexpr int cs_work_ns = 500;
    constexpr int repeats = 5;

    std::ofstream file("results/ablation_results.csv");
    write_header(file);

    write_result(file, run_average_dts("token-only",
                                       DelegatedTokenSemaphore::Config{false, 1, true},
                                       threads,
                                       iterations,
                                       cs_work_ns,
                                       repeats));
    write_result(file, run_average_dts("batch-1",
                                       DelegatedTokenSemaphore::Config{true, 1, true},
                                       threads,
                                       iterations,
                                       cs_work_ns,
                                       repeats));
    write_result(file, run_average_dts("non-FIFO",
                                       DelegatedTokenSemaphore::Config{true, 64, false},
                                       threads,
                                       iterations,
                                       cs_work_ns,
                                       repeats));
    write_result(file, run_average_dts("full DTS",
                                       DelegatedTokenSemaphore::Config{true, 64, true},
                                       threads,
                                       iterations,
                                       cs_work_ns,
                                       repeats));
}

} // namespace

int main() {
    try {
        std::filesystem::create_directories("results");
        std::filesystem::create_directories("plots");

        correctness_test();
        run_full_matrix();
        run_ablation_study();

        std::cerr << "Benchmark CSV files written to results/." << std::endl;
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "ERROR: " << ex.what() << '\n';
        return 1;
    }
}
