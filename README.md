# Delegated Token Semaphore (DTS)

Experimental implementation of **Delegated Token Semaphore (DTS)**, a synchronization mechanism for multiprocessor operating systems, with benchmark comparisons against common lock designs on Windows.

Research paper: [Delegated Token Semaphore manuscript on IJIRT](https://ijirt.org/article?manuscript=190334)

## What This Project Contains

This repository implements and evaluates:

- Spinlock using `std::atomic_flag`
- POSIX-style mutex wrapper using `std::mutex`
- Binary semaphore lock using C++20 `std::counting_semaphore`
- Futex-style lock simulated with atomics and condition variables on Windows
- Delegated Token Semaphore using token ownership, FIFO delegation, and combiner-side batching

The benchmark records throughput, average waiting time, wait-time variance, fairness score, estimated CPU utilization, and total operations.

## Project Layout

```text
src/
  spinlock.hpp
  mutex_lock.hpp
  semaphore_lock.hpp
  futex_lock.hpp
  dts.hpp
  benchmark.hpp
  benchmark.cpp
  main.cpp
results/
  benchmark_results.csv
  ablation_results.csv
  experiment_report.md
plots/
  throughput_vs_threads.png
  avg_waiting_time.png
  cpu_utilization.png
  fairness_comparison.png
  scalability.png
  ablation_throughput.png
  ablation_fairness.png
CMakeLists.txt
run_experiments.py
plot_results.py
generate_report.py
```

## Requirements

- Windows 10/11
- CMake 3.16 or newer
- C++20 compiler:
  - Visual Studio 2022 Build Tools with the C++ workload, or
  - MinGW-w64 GCC with C++20 support
- Python 3.10+
- Python packages:

```powershell
pip install matplotlib pandas seaborn
```

## Quick Start

From the repository root:

```powershell
python run_experiments.py
```

The script will:

1. Create `build/`, `results/`, and `plots/`
2. Configure and build the C++ benchmark with CMake
3. Run correctness tests for all lock types
4. Run the full benchmark matrix
5. Generate CSV files, plots, and a Markdown report

## Manual Build

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
.\build\Release\dts_benchmark.exe
python plot_results.py
python generate_report.py
```

Depending on the CMake generator, the binary may also appear at:

```text
build\dts_benchmark.exe
```

## Benchmark Matrix

The full benchmark evaluates:

- Lock types: Spinlock, MutexLock, SemaphoreLock, FutexLock, DTS
- Threads: 2, 4, 8, 16
- Critical-section work: 100 ns, 500 ns, 2000 ns
- Repeats: 5 per configuration
- Iterations: 10,000 per thread

It also runs a DTS ablation study:

- Token-only DTS
- Batch size 1
- Non-FIFO delegation queue
- Full FIFO DTS

## Reading The Results

Generated artifacts:

- `results/benchmark_results.csv`
- `results/ablation_results.csv`
- `results/experiment_report.md`
- Seven PNG charts in `plots/`

The current Windows results show that DTS is not universally the highest-throughput mechanism. At very short critical-section durations, Windows `std::mutex` can outperform DTS because DTS pays delegation overhead. DTS is most useful in the high-contention region where batching reduces handoff overhead and lowers waiting time and CPU consumption.

## DTS Implementation Notes

`src/dts.hpp` implements:

- Atomic token manager
- Thread-safe delegation queue
- Combiner execution path
- FIFO batching of delegated critical sections
- Blocking waiter path using futures rather than busy-waiting

The default full DTS batch size is **64 delegated requests** per combiner pass.

## License

This project is released under the MIT License. See [LICENSE](LICENSE).
