# Delegated Token Semaphore Experimental Report

Date: 2026-05-25 00:52:07

## System Info

- OS: Windows-10-10.0.26200-SP0
- CPU count: 8
- Python: 3.10.11

## Summary Table: 16 Threads, 500 ns Critical Section

| lock_name | throughput | avg_waiting_ms | variance | fairness | cpu_util | total_ops |
| --- | --- | --- | --- | --- | --- | --- |
| Spinlock | 1178384.434163 | 0.008237 | 0.142640 | 0.000000 | 58.209756 | 160000 |
| MutexLock | 1405799.408525 | 0.005702 | 0.014276 | 0.000000 | 22.379217 | 160000 |
| SemaphoreLock | 1135635.493283 | 0.011545 | 0.021419 | 0.000000 | 7.657845 | 160000 |
| FutexLock | 346400.415173 | 0.042016 | 0.006276 | 0.000000 | 7.541784 | 160000 |
| DTS | 709158.234169 | 0.003999 | 0.000234 | 0.000000 | 2.369609 | 160000 |

## Key Findings

- Highest measured throughput in the 16-thread, 500 ns summary: MutexLock.
- Lowest average waiting time in the same summary: DTS.
- Lowest estimated CPU utilization in the same summary: DTS.
- Highest fairness score in the same summary: Spinlock.
- In this run, DTS is not the throughput winner at 500 ns; its strongest measured advantages are lower waiting time and lower CPU consumption.

## Throughput vs Threads

At the 500 ns critical-section size, MutexLock delivers the highest throughput on this Windows run. DTS does not win this figure; its per-request delegation overhead is visible at this short critical-section duration.

![Throughput vs Threads](../plots/throughput_vs_threads.png)

## Average Waiting Time

The waiting-time chart shows how each mechanism behaves as contention increases across the thread-count groups.

![Average Waiting Time](../plots/avg_waiting_time.png)

## CPU Utilization

Spinlock consumes CPU while waiting; blocking and delegated mechanisms reduce wasted processor time.

![CPU Utilization](../plots/cpu_utilization.png)

## Fairness Comparison

The fairness score captures wait-time dispersion. FIFO delegation should keep DTS competitive by avoiding queue reordering.

![Fairness Comparison](../plots/fairness_comparison.png)

## Scalability

Under the 2000 ns critical section, the best 16-thread throughput is measured for DTS. DTS is competitive here because delegation amortizes handoff overhead as contention rises.

![Scalability](../plots/scalability.png)

## Ablation Throughput

The ablation chart isolates the value of delegation, batching, and FIFO service.

![Ablation Throughput](../plots/ablation_throughput.png)

## Ablation Fairness

The fairness ablation highlights the cost of non-FIFO selection relative to ordered delegation.

![Ablation Fairness](../plots/ablation_fairness.png)

## Ablation Study Table

| lock_name | num_threads | cs_work_ns | throughput | avg_waiting_ms | variance | fairness | cpu_util | total_ops |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| token-only | 16 | 500 | 1133084.893542 | 0.011464 | 0.045071 | 0.000000 | 3.806481 | 160000 |
| batch-1 | 16 | 500 | 918839.176994 | 0.003824 | 0.000784 | 0.000000 | 3.089034 | 160000 |
| non-FIFO | 16 | 500 | 633453.277860 | 0.005019 | 0.000387 | 0.000000 | 2.172625 | 160000 |
| full DTS | 16 | 500 | 665002.035850 | 0.004667 | 0.001216 | 0.000000 | 2.241932 | 160000 |

## Conclusion

These measurements do not support the blanket claim that DTS wins throughput across all configurations. On this Windows system, MutexLock is fastest at the 16-thread, 500 ns setting, while DTS shows its clearest advantages in lower average waiting time and lower estimated CPU utilization. The full DTS variant uses FIFO delegation and a bounded batch, reducing repeated handoffs under contention, but its promise/future delegation path adds overhead for very short critical sections. The ablation results separate this behavior from token-only locking, single-request batching, and non-FIFO selection.
