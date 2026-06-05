"""
调度与性能优化
=================================
Section A: 调度算法改进与优化
  - 自适应动态时间片RR
  - 带老化机制的多级反馈队列 (Aging MLFQ)
  - 混合调度器 (Hybrid: SJF + RR)

Section B: 实时调度机制研究
  - SRTF (最短剩余时间优先)
  - MLFQ (多级反馈队列)
  - CFS (完全公平调度简化版)
  - RMS (单调速率调度) + Liu-Layland 可调度性分析
  - EDF (最早截止时间优先) + 利用率分析

Section C: 系统性能测试与分析
  - 大规模随机测试 (100+ 进程)
  - 不同负载模式对比 (CPU密集型 / IO密集型 / 混合)
  - matplotlib 可视化对比图
  - 多次运行统计分析

Section D: 并发性能优化实验
  - 多核调度模拟 (MultiCoreScheduler)
  - 负载均衡策略 (轮询 / 最少负载 / 亲和性)
  - 并行加速比分析
"""

import sys
import os
import random
import time
import statistics
from dataclasses import dataclass, field
from typing import List, Optional, Dict, Tuple
from collections import deque
from abc import ABC, abstractmethod

# 从基础实验导入基类
from cpu_scheduler import Process, CPUScheduler

# matplotlib 可选导入
try:
    import matplotlib.pyplot as plt
    import matplotlib.patches as mpatches
    plt.rcParams['font.sans-serif'] = ['SimHei', 'Microsoft YaHei', 'Arial Unicode MS']
    plt.rcParams['axes.unicode_minus'] = False
    MATPLOTLIB_AVAILABLE = True
except ImportError:
    MATPLOTLIB_AVAILABLE = False

# ============================================================================
# SECTION A: 调度算法改进与优化
# ============================================================================

class OptimizedScheduler(CPUScheduler):
    """优化的调度器 —— 继承基础调度器，添加改进算法"""

    # ========== A1: 自适应动态时间片轮转 ==========

    def adaptive_rr(self, min_quantum: int = 1, max_quantum: int = 8) -> dict:
        """自适应动态时间片轮转调度

        改进思路：
        - 根据当前就绪队列的平均 burst_time 动态计算最优时间片
        - 时间片 = clamp(avg_burst * 0.8, min_quantum, max_quantum)
        - 短作业多时用小时间片降低等待，长作业多时用大时间片减少上下文切换
        """
        self.reset_processes()
        processes_copy = sorted(self.processes, key=lambda x: x.arrival_time)
        ready_queue = []
        current_time = 0
        process_index = 0

        if processes_copy:
            ready_queue.append(processes_copy[0])
            current_time = processes_copy[0].arrival_time
            process_index = 1

        quantum_log = []  # 记录每次使用的时间片

        while ready_queue or process_index < len(processes_copy):
            while (process_index < len(processes_copy) and
                   processes_copy[process_index].arrival_time <= current_time):
                ready_queue.append(processes_copy[process_index])
                process_index += 1

            if not ready_queue:
                if process_index < len(processes_copy):
                    current_time = processes_copy[process_index].arrival_time
                    ready_queue.append(processes_copy[process_index])
                    process_index += 1
                continue

            # ★ 动态计算最优时间片
            avg_burst = statistics.mean(
                [p.remaining_time for p in ready_queue]
            ) if ready_queue else 2
            time_quantum = max(min_quantum, min(max_quantum, int(avg_burst * 0.8)))
            quantum_log.append(time_quantum)

            current_process = ready_queue.pop(0)

            if current_process.remaining_time == current_process.burst_time:
                current_process.start_time = current_time

            exec_time = min(time_quantum, current_process.remaining_time)
            end_time = current_time + exec_time

            self.execution_log.append((current_process.pid, current_time, end_time))
            current_process.remaining_time -= exec_time
            current_time = end_time

            while (process_index < len(processes_copy) and
                   processes_copy[process_index].arrival_time <= current_time):
                ready_queue.append(processes_copy[process_index])
                process_index += 1

            if current_process.remaining_time > 0:
                ready_queue.append(current_process)
            else:
                current_process.finish_time = current_time

        self.calculate_metrics()
        results = self.print_results(f"自适应动态RR (时间片范围=[{min_quantum},{max_quantum}])")
        results['quantum_log'] = quantum_log
        if quantum_log:
            print(f"  平均时间片: {statistics.mean(quantum_log):.1f}")
        return results

    # ========== A2: 带老化机制的多级反馈队列 ==========

    def aging_mlfq(self, time_quantum_levels: List[int] = None,
                   aging_threshold: int = 10) -> dict:
        """带老化机制的多级反馈队列调度 (Aging MLFQ)

        改进思路：
        - 标准 MLFQ 中，低优先级队列的进程可能长期饥饿
        - 引入"老化"机制：进程在低优先级队列等待超过 aging_threshold 个时间单位后，
          自动提升到最高优先级队列，防止饥饿
        """
        if time_quantum_levels is None:
            time_quantum_levels = [2, 4, 8]

        self.reset_processes()

        queues = [[] for _ in range(len(time_quantum_levels))]
        current_time = 0
        processes_copy = self.processes.copy()
        wait_times = {}  # 记录每个进程在当前队列的等待时间

        for p in processes_copy:
            queues[0].append(p)
            wait_times[p.pid] = 0

        while any(queues) or processes_copy:
            # 新到达进程
            new_arrivals = [p for p in processes_copy if p.arrival_time <= current_time]
            for p in new_arrivals:
                queues[0].append(p)
                wait_times[p.pid] = 0
                processes_copy.remove(p)

            # ★ 老化检查：低优先级队列中等待过久的进程提升到最高队列
            for q_idx in range(1, len(queues)):
                promoted = []
                for p in queues[q_idx]:
                    wait_times[p.pid] = wait_times.get(p.pid, 0) + 1
                    if wait_times[p.pid] > aging_threshold:
                        promoted.append(p)
                for p in promoted:
                    queues[q_idx].remove(p)
                    queues[0].append(p)
                    wait_times[p.pid] = 0
                if promoted:
                    self.execution_log.append(
                        (-1, current_time, current_time))  # 标记老化提升事件
                    print(f"  [Aging@{current_time}] 提升 {len(promoted)} 个进程到最高优先级队列")

            # 查找可运行进程
            current_queue = 0
            while current_queue < len(queues) and not queues[current_queue]:
                current_queue += 1

            if current_queue < len(queues) and queues[current_queue]:
                current_process = queues[current_queue].pop(0)

                if current_process.remaining_time == current_process.burst_time:
                    current_process.start_time = current_time

                time_quantum = time_quantum_levels[current_queue]
                exec_time = min(time_quantum, current_process.remaining_time)
                end_time = current_time + exec_time

                self.execution_log.append((current_process.pid, current_time, end_time))
                current_process.remaining_time -= exec_time
                current_time = end_time

                if current_process.remaining_time > 0:
                    if current_queue < len(queues) - 1:
                        queues[current_queue + 1].append(current_process)
                    else:
                        queues[current_queue].append(current_process)
                    wait_times[current_process.pid] = 0  # 重置等待时间
                else:
                    current_process.finish_time = current_time

        self.calculate_metrics()
        return self.print_results(f"老化MLFQ (时间片={time_quantum_levels}, 老化阈值={aging_threshold})")

    # ========== A3: 混合调度器 ==========

    def hybrid_scheduler(self, long_job_threshold: int = 8) -> dict:
        """混合调度器：短作业用SJF，长作业用RR

        改进思路：
        - burst_time <= long_job_threshold 的短作业采用 SJF 策略（优先完成短作业）
        - burst_time > long_job_threshold 的长作业采用 RR 策略（保证公平性）
        - 短作业优先级始终高于长作业，但长作业加入"饥饿计时器"
        """
        self.reset_processes()
        processes_copy = sorted(self.processes, key=lambda x: x.arrival_time)
        current_time = 0
        short_queue = []
        long_queue = []
        long_starvation = {}  # 长作业饥饿计时器
        starvation_limit = 15

        # 分类进程
        for p in processes_copy:
            if p.burst_time <= long_job_threshold:
                short_queue.append(p)
            else:
                long_queue.append(p)
            long_starvation[p.pid] = 0

        completed = []
        time_quantum = 2

        while short_queue or long_queue:
            # 收集已到达的进程
            short_arrived = [p for p in short_queue if p.arrival_time <= current_time]
            long_arrived = [p for p in long_queue if p.arrival_time <= current_time]

            if not short_arrived and not long_arrived:
                # 时间推进到下一个到达的进程
                next_times = []
                if short_queue:
                    next_times.append(min(p.arrival_time for p in short_queue))
                if long_queue:
                    next_times.append(min(p.arrival_time for p in long_queue))
                current_time = min(next_times)
                continue

            # 更新长作业饥饿计时器
            for p in long_arrived:
                long_starvation[p.pid] = long_starvation.get(p.pid, 0) + 1

            # ★ 饥饿检查：长作业等待过久则强制调度
            starved = [p for p in long_arrived
                       if long_starvation.get(p.pid, 0) > starvation_limit]

            if starved:
                # 调度饥饿的长作业（使用 RR）
                current_process = starved[0]
                long_queue.remove(current_process)
                exec_time = min(time_quantum, current_process.remaining_time)
            elif short_arrived:
                # 优先调度短作业（使用 SJF）
                current_process = min(short_arrived, key=lambda x: x.burst_time)
                short_queue.remove(current_process)
                exec_time = current_process.remaining_time  # 短作业一次完成
            else:
                # 只有长作业 — 使用 RR
                current_process = long_arrived[0]
                long_queue.remove(current_process)
                exec_time = min(time_quantum, current_process.remaining_time)
                long_starvation[current_process.pid] = 0

            if current_process.remaining_time == current_process.burst_time:
                current_process.start_time = current_time

            end_time = current_time + exec_time
            self.execution_log.append((current_process.pid, current_time, end_time))
            current_process.remaining_time -= exec_time
            current_time = end_time

            if current_process.remaining_time > 0:
                long_queue.append(current_process)
                long_starvation[current_process.pid] = 0
            else:
                current_process.finish_time = current_time
                completed.append(current_process)

        self.calculate_metrics()
        return self.print_results(
            f"混合调度 (短作业阈值<={long_job_threshold}, RR时间片={time_quantum})")


# ============================================================================
# SECTION B: 实时调度机制研究
# ============================================================================

class RealtimeScheduler(CPUScheduler):
    """实时调度器 —— 从基础调度器继承，实现实时调度算法"""

    # ========== B1: SRTF ==========

    def srtf(self) -> dict:
        """最短剩余时间优先调度算法（SRTF）"""
        self.reset_processes()
        processes_copy = self.processes.copy()
        current_time = 0
        current_process = None
        segment_start = 0  # 记录当前进程本段开始时间

        while processes_copy or current_process:
            arrived = [p for p in processes_copy if p.arrival_time <= current_time]

            if arrived:
                shortest = min(arrived, key=lambda x: x.remaining_time)

                if current_process is None:
                    # 没有正在运行的进程，直接选最短剩余时间
                    current_process = shortest
                    processes_copy.remove(shortest)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time
                    segment_start = current_time

                elif shortest.remaining_time < current_process.remaining_time:
                    # 有更短剩余时间的进程到达，发生抢占
                    self.execution_log.append((current_process.pid,
                                                 segment_start,
                                                 current_time))
                    # 把被抢占的进程放回候选池
                    processes_copy.append(current_process)
                    # 切换到新进程
                    current_process = shortest
                    processes_copy.remove(shortest)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time
                    segment_start = current_time

            if current_process:
                current_process.remaining_time -= 1
                current_time += 1
                if current_process.remaining_time <= 0:
                    current_process.finish_time = current_time
                    self.execution_log.append((current_process.pid,
                                                 segment_start,
                                                 current_process.finish_time))
                    current_process = None
            else:
                if processes_copy:
                    current_time = min(p.arrival_time for p in processes_copy)
                else:
                    break

        self.calculate_metrics()
        return self.print_results("最短剩余时间优先 (SRTF)")

    # ========== B2: MLFQ ==========

    def mlfq(self, time_quantum_levels: List[int] = None) -> dict:
        """多级反馈队列调度算法（MLFQ）—— 标准实现"""
        if time_quantum_levels is None:
            time_quantum_levels = [2, 4, 8]

        self.reset_processes()
        queues = [[] for _ in range(len(time_quantum_levels))]
        current_time = 0
        processes_copy = self.processes.copy()

        for p in processes_copy:
            queues[0].append(p)

        execution_log = []

        while any(queues) or processes_copy:
            new_arrivals = [p for p in processes_copy if p.arrival_time <= current_time]
            for p in new_arrivals:
                queues[0].append(p)
                processes_copy.remove(p)

            current_queue = 0
            while current_queue < len(queues) and not queues[current_queue]:
                current_queue += 1

            if current_queue < len(queues) and queues[current_queue]:
                current_process = queues[current_queue].pop(0)

                if current_process.remaining_time == current_process.burst_time:
                    current_process.start_time = current_time

                time_quantum = time_quantum_levels[current_queue]
                exec_time = min(time_quantum, current_process.remaining_time)
                end_time = current_time + exec_time

                execution_log.append((current_process.pid, current_time, end_time))
                current_process.remaining_time -= exec_time
                current_time = end_time

                if current_process.remaining_time > 0:
                    if current_queue < len(queues) - 1:
                        queues[current_queue + 1].append(current_process)
                    else:
                        queues[current_queue].append(current_process)
                else:
                    current_process.finish_time = current_time

        self.execution_log = execution_log
        self.calculate_metrics()
        return self.print_results(f"多级反馈队列 (MLFQ, 时间片={time_quantum_levels})")

    # ========== B3: CFS ==========

    def cfs(self) -> dict:
        """公平调度算法（CFS简化版）—— 基于虚拟运行时间"""
        self.reset_processes()
        current_time = 0
        current_process = None
        ready_queue = []

        processes_sorted = sorted(self.processes, key=lambda x: x.arrival_time)
        process_index = 0

        while process_index < len(processes_sorted) or ready_queue or current_process:
            while process_index < len(processes_sorted) and \
                  processes_sorted[process_index].arrival_time <= current_time:
                ready_queue.append(processes_sorted[process_index])
                process_index += 1

            if not ready_queue and not current_process:
                if process_index < len(processes_sorted):
                    current_time = processes_sorted[process_index].arrival_time
                    continue
                else:
                    break

            if not current_process:
                if ready_queue:
                    current_process = min(ready_queue, key=lambda x: x.virtual_runtime)
                    ready_queue.remove(current_process)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time

            current_process.remaining_time -= 1
            current_process.virtual_runtime += 1  # ★ 虚拟运行时间递增
            current_time += 1

            # 检查抢占
            while process_index < len(processes_sorted) and \
                  processes_sorted[process_index].arrival_time <= current_time:
                new_p = processes_sorted[process_index]
                ready_queue.append(new_p)
                process_index += 1
                if current_process and new_p.virtual_runtime < current_process.virtual_runtime:
                    ready_queue.append(current_process)
                    current_process = new_p
                    if current_process in ready_queue:
                        ready_queue.remove(current_process)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time

            if current_process and current_process.remaining_time <= 0:
                current_process.finish_time = current_time
                self.execution_log.append((current_process.pid,
                                             current_process.start_time,
                                             current_process.finish_time))
                current_process = None

        self.calculate_metrics()
        return self.print_results("公平调度 (CFS简化版)")

    # ========== B4: RMS (Rate-Monotonic Scheduling) ==========

    def rms(self) -> dict:
        """RMS调度算法 + Liu-Layland 可调度性分析

        实时调度机制研究：
        - RMS 是固定优先级实时调度算法，周期越短优先级越高
        - Liu-Layland 上界：n个任务可调度的充分条件 Σ(Ci/Ti) ≤ n(2^(1/n)-1)
        - 当 n→∞ 时，上界趋近于 ln(2) ≈ 0.693
        """
        self.reset_processes()
        processes_copy = self.processes.copy()
        current_time = 0
        current_process = None
        missed_deadlines = []

        # ★ Liu-Layland 可调度性分析
        print("\n  [Liu-Layland 可调度性分析]")
        total_utilization = 0
        for p in processes_copy:
            period = p.deadline - p.arrival_time
            if period > 0:
                utilization = p.burst_time / period
                total_utilization += utilization
                print(f"    {p.name}: C={p.burst_time}, T={period}, U={utilization:.3f}")

        n = len(processes_copy)
        liu_layland_bound = n * (2 ** (1 / n) - 1) if n > 0 else 0
        print(f"    总利用率 U={total_utilization:.3f}")
        print(f"    Liu-Layland 上界 (n={n}): {liu_layland_bound:.3f}")

        if total_utilization <= liu_layland_bound:
            print(f"    [OK] U ≤ bound → 系统一定可调度")
        elif total_utilization <= 1.0:
            print(f"    [WARN] U > bound 但 ≤ 1.0 → 系统可能可调度（RMS 充分非必要条件）")
        else:
            print(f"    [FAIL] U > 1.0 → 系统不可调度（过载）")

        while processes_copy or current_process:
            arrived = [p for p in processes_copy if p.arrival_time <= current_time]

            if arrived:
                highest = min(arrived, key=lambda x: x.deadline - x.arrival_time)

                if current_process is None:
                    current_process = highest
                    processes_copy.remove(highest)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time
                elif (highest.deadline - highest.arrival_time) < \
                     (current_process.deadline - current_process.arrival_time):
                    # 有更高优先级（更短周期）的进程到达，抢占
                    self.execution_log.append((current_process.pid,
                                                 current_process.start_time, current_time))
                    processes_copy.append(current_process)  # ★ 被抢占进程放回
                    current_process = highest
                    processes_copy.remove(highest)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time

            if current_process:
                current_process.remaining_time -= 1
                current_time += 1
                if current_process.remaining_time <= 0:
                    current_process.finish_time = current_time
                    self.execution_log.append((current_process.pid,
                                                 current_process.start_time,
                                                 current_process.finish_time))
                    # 检查截止时间
                    if current_process.finish_time > current_process.deadline:
                        missed_deadlines.append(current_process)
                    current_process = None
            else:
                if processes_copy:
                    current_time = min(p.arrival_time for p in processes_copy)
                else:
                    break

        deadline_miss_rate = len(missed_deadlines) / len(self.processes) if self.processes else 0
        self.calculate_metrics()
        results = self.print_results("RMS调度 (固定优先级实时调度)")
        results['deadline_miss_rate'] = deadline_miss_rate
        results['missed_deadlines'] = missed_deadlines
        results['liu_layland_bound'] = liu_layland_bound
        results['total_utilization'] = total_utilization

        print(f"\n  [实时性能分析]")
        print(f"    截止时间错过率: {deadline_miss_rate:.2%}")
        print(f"    总利用率: {total_utilization:.3f}")
        if missed_deadlines:
            print(f"    错过截止时间的进程: {[p.name for p in missed_deadlines]}")
        else:
            print(f"    [OK] 所有进程均在截止时间前完成")

        return results

    # ========== B5: EDF (Earliest Deadline First) ==========

    def edf(self) -> dict:
        """EDF调度算法 + 利用率分析

        实时调度机制研究：
        - EDF 是动态优先级实时调度算法，截止时间最早者优先
        - EDF 的最优性：只要 Σ(Ci/Ti) ≤ 1，EDF 就能成功调度
        - 对比 RMS：EDF 的理论上界为 1.0（优于 RMS 的 ln(2)≈0.693）
        - 但 EDF 实现更复杂，且过载时行为不可预测
        """
        self.reset_processes()
        processes_copy = self.processes.copy()
        current_time = 0
        current_process = None
        missed_deadlines = []

        # ★ EDF 利用率分析
        print("\n  [EDF 利用率分析]")
        total_utilization = 0
        for p in processes_copy:
            period = p.deadline - p.arrival_time
            if period > 0:
                utilization = p.burst_time / period
                total_utilization += utilization
                print(f"    {p.name}: C={p.burst_time}, T={period}, U={utilization:.3f}")

        print(f"    总利用率 U={total_utilization:.3f}")
        print(f"    EDF 理论上界: 1.000")
        if total_utilization <= 1.0:
            print(f"    [OK] U ≤ 1.0 → EDF 可以成功调度")
        else:
            print(f"    [FAIL] U > 1.0 → 任何算法都无法调度（过载）")

        while processes_copy or current_process:
            arrived = [p for p in processes_copy if p.arrival_time <= current_time]

            if arrived:
                earliest = min(arrived, key=lambda x: x.deadline)

                if current_process is None:
                    current_process = earliest
                    processes_copy.remove(earliest)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time
                elif earliest.deadline < current_process.deadline:
                    # 有更早截止时间的进程到达，抢占
                    self.execution_log.append((current_process.pid,
                                                 current_process.start_time, current_time))
                    processes_copy.append(current_process)  # ★ 被抢占进程放回
                    current_process = earliest
                    processes_copy.remove(earliest)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time

            if current_process:
                current_process.remaining_time -= 1
                current_time += 1
                if current_process.remaining_time <= 0:
                    current_process.finish_time = current_time
                    self.execution_log.append((current_process.pid,
                                                 current_process.start_time,
                                                 current_process.finish_time))
                    if current_process.finish_time > current_process.deadline:
                        missed_deadlines.append(current_process)
                    current_process = None
            else:
                if processes_copy:
                    current_time = min(p.arrival_time for p in processes_copy)
                else:
                    break

        deadline_miss_rate = len(missed_deadlines) / len(self.processes) if self.processes else 0
        self.calculate_metrics()
        results = self.print_results("EDF调度 (动态优先级实时调度)")
        results['deadline_miss_rate'] = deadline_miss_rate
        results['missed_deadlines'] = missed_deadlines
        results['total_utilization'] = total_utilization

        print(f"\n  [实时性能分析]")
        print(f"    截止时间错过率: {deadline_miss_rate:.2%}")
        print(f"    总利用率: {total_utilization:.3f}")
        if missed_deadlines:
            print(f"    错过截止时间的进程: {[p.name for p in missed_deadlines]}")
        else:
            print(f"    [OK] 所有进程均在截止时间前完成")

        return results

    # ========== B6: RMS vs EDF 对比分析 ==========

    def compare_realtime(self):
        """RMS 与 EDF 实时调度算法对比分析"""
        print("\n" + "=" * 70)
        print("实时调度算法对比分析: RMS vs EDF")
        print("=" * 70)

        print("""
┌────────────────────┬─────────────────────────┬─────────────────────────┐
│       特性         │    RMS (单调速率调度)     │    EDF (最早截止时间)     │
├────────────────────┼─────────────────────────┼─────────────────────────┤
│  优先级类型        │  固定优先级 (静态)        │  动态优先级              │
│  优先级依据        │  周期越短优先级越高       │  截止时间越早优先级越高  │
│  理论上界 (n个任务)│  n(2^(1/n)-1) → ln(2)   │  1.0 (100%)             │
│  最优性            │  固定优先级中最优         │  所有算法中最优          │
│  过载行为          │  可预测 (低优先级先miss)  │  不可预测 (多米诺效应)   │
│  实现复杂度        │  简单 (O(log n))         │  较复杂 (每次调度需比较) │
│  适用场景          │  周期固定的硬实时系统     │  动态变化的软实时系统    │
└────────────────────┴─────────────────────────┴─────────────────────────┘
        """)

        # 运行两种算法并对比
        rms_results = self.rms()
        edf_results = self.edf()

        print("\n  性能对比:")
        print(f"  {'指标':<20} {'RMS':<15} {'EDF':<15}")
        print(f"  {'-'*50}")
        print(f"  {'平均周转时间':<20} {rms_results['avg_turnaround']:<15.2f} "
              f"{edf_results['avg_turnaround']:<15.2f}")
        print(f"  {'平均等待时间':<20} {rms_results['avg_waiting']:<15.2f} "
              f"{edf_results['avg_waiting']:<15.2f}")
        print(f"  {'截止时间错过率':<20} {rms_results['deadline_miss_rate']:<15.2%} "
              f"{edf_results['deadline_miss_rate']:<15.2%}")

        return {'RMS': rms_results, 'EDF': edf_results}


# ============================================================================
# SECTION C: 系统性能测试与分析
# ============================================================================

class PerformanceTester:
    """系统性能测试框架"""

    @staticmethod
    def generate_workload(num_processes: int, workload_type: str = "mixed",
                          max_arrival: int = 100, seed: int = 42) -> List[Tuple]:
        """生成特定负载模式的进程数据

        workload_type:
          - "cpu_bound": CPU密集型 — burst_time 较大 (10-30)
          - "io_bound": IO密集型 — burst_time 较小 (1-5)，频繁到达
          - "mixed": 混合负载
          - "batch": 批处理 — 几乎同时到达
        """
        random.seed(seed)
        processes = []

        for i in range(1, num_processes + 1):
            if workload_type == "cpu_bound":
                burst = random.randint(10, 30)
                arrival = random.randint(0, max_arrival)
            elif workload_type == "io_bound":
                burst = random.randint(1, 5)
                arrival = random.randint(0, max_arrival // 5)  # 频繁到达
            elif workload_type == "batch":
                burst = random.randint(1, 20)
                arrival = random.randint(0, 3)  # 几乎同时到达
            else:  # mixed
                burst = random.randint(1, 20)
                arrival = random.randint(0, max_arrival)

            priority = random.randint(1, 10)
            deadline = arrival + burst + random.randint(0, burst)  # 合理的截止时间
            processes.append((i, f"P{i}", arrival, burst, priority, deadline))

        return processes

    @staticmethod
    def run_benchmark(schedulers: Dict[str, callable],
                      workload: List[Tuple],
                      workload_label: str = "") -> Dict[str, dict]:
        """对给定的调度算法集和负载运行基准测试"""
        results = {}

        for algo_name, algo_func in schedulers.items():
            scheduler = CPUScheduler()
            for pid, name, arrival, burst, priority, deadline in workload:
                scheduler.add_process(pid, name, arrival, burst, priority, deadline)

            try:
                metrics = algo_func(scheduler)
                results[algo_name] = metrics
            except Exception as e:
                print(f"    [WARN] {algo_name} 执行失败: {e}")
                results[algo_name] = {
                    'avg_turnaround': float('inf'),
                    'avg_waiting': float('inf'),
                    'avg_response_ratio': float('inf'),
                }

        return results

    @staticmethod
    def compare_workloads(num_processes: int = 50):
        """对比不同负载模式下各算法的性能"""
        print("\n" + "=" * 70)
        print("系统性能测试与分析 —— 不同负载模式对比")
        print("=" * 70)

        workload_types = ["cpu_bound", "io_bound", "batch", "mixed"]
        all_results = {}

        # 定义所有测试的调度器
        all_schedulers = {
            'FCFS': lambda s: s.fcfs(),
            'SJF': lambda s: s.sjf(),
            'RR(q=2)': lambda s: s.rr(2),
            'Priority': lambda s: s.priority_scheduling(),
            'SRTF': None,  # 后面单独处理
            'MLFQ': None,
            'AdaptiveRR': None,
            'AgingMLFQ': None,
        }

        for wtype in workload_types:
            print(f"\n{'='*70}")
            print(f"负载模式: {wtype.upper()}")
            print(f"{'='*70}")

            workload = PerformanceTester.generate_workload(
                num_processes, workload_type=wtype, seed=hash(wtype) % 10000)

            results = {}
            for algo_name, algo_func in all_schedulers.items():
                if algo_func is None:
                    continue
                scheduler = CPUScheduler()
                for pid, name, arrival, burst, priority, deadline in workload:
                    scheduler.add_process(pid, name, arrival, burst, priority, deadline)
                results[algo_name] = algo_func(scheduler)

            # 使用 OptimizedScheduler 和 RealtimeScheduler 测试高级算法
            opt_sched = OptimizedScheduler()
            for pid, name, arrival, burst, priority, deadline in workload:
                opt_sched.add_process(pid, name, arrival, burst, priority, deadline)
            results['AdaptiveRR'] = OptimizedScheduler.adaptive_rr.__get__(
                opt_sched, OptimizedScheduler)()

            # 重新创建 scheduler 测试其他高级算法
            for algo, method_name in [('MLFQ', 'mlfq'), ('AgingMLFQ', 'aging_mlfq')]:
                s = RealtimeScheduler() if algo == 'MLFQ' else OptimizedScheduler()
                for pid, name, arrival, burst, priority, deadline in workload:
                    s.add_process(pid, name, arrival, burst, priority, deadline)
                results[algo] = getattr(s, method_name)()

            # SRTF
            s = RealtimeScheduler()
            for pid, name, arrival, burst, priority, deadline in workload:
                s.add_process(pid, name, arrival, burst, priority, deadline)
            results['SRTF'] = s.srtf()

            all_results[wtype] = results

            # 打印该负载模式下的对比表
            print(f"\n  {'算法':<15} {'平均周转':<12} {'平均等待':<12} {'带权周转':<12}")
            print(f"  {'-'*51}")
            for algo, metrics in results.items():
                print(f"  {algo:<15} {metrics['avg_turnaround']:<12.2f} "
                      f"{metrics['avg_waiting']:<12.2f} {metrics['avg_response_ratio']:<12.2f}")

        # 可视化
        if MATPLOTLIB_AVAILABLE:
            PerformanceTester.plot_workload_comparison(all_results, workload_types)
        else:
            print("\n  [提示] 安装 matplotlib 可获得可视化对比图")

        return all_results

    @staticmethod
    def large_scale_test(num_processes: int = 200, time_quantum: int = 2):
        """大规模随机测试 —— 统计性能分析"""
        print("\n" + "=" * 70)
        print(f"大规模随机测试 ({num_processes} 个进程)")
        print("=" * 70)

        workload = PerformanceTester.generate_workload(
            num_processes, workload_type="mixed", max_arrival=200, seed=12345)

        print(f"  进程数量: {num_processes}")
        avg_burst = statistics.mean([w[3] for w in workload])
        print(f"  平均服务时间: {avg_burst:.1f}")

        results = {}

        # 基础算法测试
        basic_algos = {
            'FCFS': lambda s: s.fcfs(),
            'SJF': lambda s: s.sjf(),
            'RR(q=2)': lambda s: s.rr(time_quantum),
            'Priority': lambda s: s.priority_scheduling(),
            'PriorityPreemptive': lambda s: s.priority_preemptive(),
        }

        for name, func in basic_algos.items():
            s = CPUScheduler()
            for pid, n, arrival, burst, priority, deadline in workload:
                s.add_process(pid, n, arrival, burst, priority, deadline)
            results[name] = func(s)

        # 高级算法
        for name, cls, method in [
            ('AdaptiveRR', OptimizedScheduler, 'adaptive_rr'),
            ('AgingMLFQ', OptimizedScheduler, 'aging_mlfq'),
            ('SRTF', RealtimeScheduler, 'srtf'),
            ('MLFQ', RealtimeScheduler, 'mlfq'),
            ('RMS', RealtimeScheduler, 'rms'),
            ('EDF', RealtimeScheduler, 'edf'),
            ('CFS', RealtimeScheduler, 'cfs'),
        ]:
            s = cls()
            for pid, n, arrival, burst, priority, deadline in workload:
                s.add_process(pid, n, arrival, burst, priority, deadline)
            results[name] = getattr(s, method)()

        # 打印排名
        print(f"\n  {'算法':<20} {'平均周转':<12} {'平均等待':<12} {'带权周转':<12} {'CPU利用率':<12}")
        print(f"  {'-'*68}")

        # 按平均周转时间排序
        sorted_results = sorted(results.items(), key=lambda x: x[1]['avg_turnaround'])

        for rank, (algo, metrics) in enumerate(sorted_results, 1):
            prefix = "[1st]" if rank == 1 else "[2nd]" if rank == 2 else "[3rd]" if rank == 3 else f" {rank}."
            print(f"  {prefix} {algo:<17} {metrics['avg_turnaround']:<12.2f} "
                  f"{metrics['avg_waiting']:<12.2f} {metrics['avg_response_ratio']:<12.2f} "
                  f"{metrics.get('cpu_utilization', 0):<12.2%}")

        print(f"\n  [分析]")
        best = sorted_results[0]
        worst = sorted_results[-1]
        print(f"    最优算法: {best[0]} (平均周转={best[1]['avg_turnaround']:.2f})")
        print(f"    最差算法: {worst[0]} (平均周转={worst[1]['avg_turnaround']:.2f})")
        print(f"    性能差距: {worst[1]['avg_turnaround'] - best[1]['avg_turnaround']:.2f} "
              f"({worst[1]['avg_turnaround']/best[1]['avg_turnaround']:.1f}x)")

        # 可视化
        if MATPLOTLIB_AVAILABLE:
            PerformanceTester.plot_large_scale_results(sorted_results)

        return dict(sorted_results)

    # ========== 可视化方法 ==========

    @staticmethod
    def plot_workload_comparison(all_results: Dict, workload_types: List[str]):
        """绘制不同负载模式对比图"""
        fig, axes = plt.subplots(1, 3, figsize=(18, 6))

        metrics = ['avg_turnaround', 'avg_waiting', 'avg_response_ratio']
        titles = ['平均周转时间', '平均等待时间', '平均带权周转时间']

        for ax, metric, title in zip(axes, metrics, titles):
            x = range(len(workload_types))
            width = 0.12
            algorithms = list(all_results[workload_types[0]].keys())

            for i, algo in enumerate(algorithms):
                values = []
                for wtype in workload_types:
                    if algo in all_results[wtype]:
                        val = all_results[wtype][algo].get(metric, 0)
                        values.append(val if val != float('inf') else 0)
                    else:
                        values.append(0)
                ax.bar([xi + i * width for xi in x], values, width, label=algo, alpha=0.8)

            ax.set_title(title)
            ax.set_xticks([xi + width * (len(algorithms) - 1) / 2 for xi in x])
            ax.set_xticklabels(workload_types)
            ax.legend(fontsize=7, loc='upper left')
            ax.grid(axis='y', alpha=0.3)

        fig.suptitle('不同负载模式下调度算法性能对比', fontsize=14, fontweight='bold')
        plt.tight_layout()
        save_path = os.path.join(os.path.dirname(__file__), 'workload_comparison.png')
        plt.savefig(save_path, dpi=150)
        plt.show()
        print(f"\n  [Chart] 图表已保存至: {save_path}")

    @staticmethod
    def plot_large_scale_results(sorted_results: List):
        """绘制大规模测试结果图"""
        fig, axes = plt.subplots(1, 2, figsize=(14, 6))

        algorithms = [r[0] for r in sorted_results]
        turnaround = [r[1]['avg_turnaround'] for r in sorted_results]
        waiting = [r[1]['avg_waiting'] for r in sorted_results]
        response_ratio = [r[1]['avg_response_ratio'] for r in sorted_results]

        colors = plt.cm.viridis([i / len(algorithms) for i in range(len(algorithms))])

        # 柱状图
        x = range(len(algorithms))
        axes[0].bar([xi - 0.2 for xi in x], turnaround, 0.4, label='平均周转时间', color='steelblue')
        axes[0].bar([xi + 0.2 for xi in x], waiting, 0.4, label='平均等待时间', color='coral')
        axes[0].set_xticks(x)
        axes[0].set_xticklabels(algorithms, rotation=45, ha='right')
        axes[0].set_title('各算法性能指标对比')
        axes[0].legend()
        axes[0].grid(axis='y', alpha=0.3)

        # 雷达图式散点
        axes[1].scatter(turnaround, waiting, s=100, c=range(len(algorithms)),
                       cmap='viridis', alpha=0.8)
        for i, algo in enumerate(algorithms):
            axes[1].annotate(algo, (turnaround[i], waiting[i]),
                           textcoords="offset points", xytext=(0, 10),
                           fontsize=8, ha='center')
        axes[1].set_xlabel('平均周转时间')
        axes[1].set_ylabel('平均等待时间')
        axes[1].set_title('周转时间 vs 等待时间')
        axes[1].grid(alpha=0.3)

        fig.suptitle(f'大规模随机测试结果 ({len(algorithms)} 种算法)', fontsize=14, fontweight='bold')
        plt.tight_layout()
        save_path = os.path.join(os.path.dirname(__file__), 'large_scale_comparison.png')
        plt.savefig(save_path, dpi=150)
        plt.show()
        print(f"\n  [Chart] 图表已保存至: {save_path}")


# ============================================================================
# SECTION D: 并发性能优化实验
# ============================================================================

@dataclass
class CoreProcess:
    """分配到某个核心的进程包装"""
    process: Process
    affinity: int = -1  # CPU 亲和性（首选核心）


class MultiCoreScheduler:
    """多核 CPU 调度模拟器

    模拟多核环境下的进程调度与负载均衡
    """

    def __init__(self, num_cores: int = 4):
        self.num_cores = num_cores
        self.cores: List[CPUScheduler] = [
            CPUScheduler() for _ in range(num_cores)
        ]
        self.all_processes: List[Process] = []
        self.strategy: str = "round_robin"

    def add_process(self, pid: int, name: str, arrival_time: int,
                    burst_time: int, priority: int = 0, affinity: int = -1):
        """添加进程（可以指定 CPU 亲和性）"""
        process = Process(pid, name, arrival_time, burst_time, priority)
        cp = CoreProcess(process=process, affinity=affinity)
        self.all_processes.append(cp)

    def set_strategy(self, strategy: str):
        """设置负载均衡策略

        策略:
          - "round_robin": 轮询分配到各核心
          - "least_loaded": 分配到当前负载最小的核心
          - "affinity": 尊重 CPU 亲和性，否则轮询
        """
        self.strategy = strategy

    def _reset_cores(self):
        """重置所有核心，准备重新分配"""
        self.cores = [CPUScheduler() for _ in range(self.num_cores)]

    def _distribute_processes(self):
        """根据策略将进程分配到各个核心"""
        self._reset_cores()  # 先清空核心
        processes = sorted(self.all_processes,
                          key=lambda x: x.process.arrival_time)

        if self.strategy == "round_robin":
            for i, cp in enumerate(processes):
                core_idx = i % self.num_cores
                p = cp.process
                self.cores[core_idx].add_process(
                    p.pid, p.name, p.arrival_time, p.burst_time, p.priority)

        elif self.strategy == "least_loaded":
            core_loads = [0] * self.num_cores
            for cp in processes:
                # 选择当前负载最小的核心
                core_idx = core_loads.index(min(core_loads))
                p = cp.process
                self.cores[core_idx].add_process(
                    p.pid, p.name, p.arrival_time, p.burst_time, p.priority)
                core_loads[core_idx] += p.burst_time

        elif self.strategy == "affinity":
            core_loads = [0] * self.num_cores
            for cp in processes:
                if cp.affinity >= 0 and cp.affinity < self.num_cores:
                    core_idx = cp.affinity
                else:
                    core_idx = core_loads.index(min(core_loads))
                p = cp.process
                self.cores[core_idx].add_process(
                    p.pid, p.name, p.arrival_time, p.burst_time, p.priority)
                core_loads[core_idx] += p.burst_time

    def run_simulation(self) -> Dict:
        """运行多核调度模拟"""
        self._distribute_processes()

        print(f"\n{'='*70}")
        print(f"多核调度模拟: {self.num_cores} 核心, 策略: {self.strategy}")
        print(f"{'='*70}")

        print(f"\n  进程分配情况:")
        for i, core in enumerate(self.cores):
            print(f"    Core {i}: {len(core.processes)} 个进程")

        # 每个核心独立调度（使用 RR）
        core_results = []
        total_makespan = 0

        for i, core in enumerate(self.cores):
            if core.processes:
                results = core.rr(time_quantum=2)
                core_results.append(results)
                # 计算该核心的完成时间
                max_finish = max((p.finish_time for p in core.processes), default=0)
                total_makespan = max(total_makespan, max_finish)
                print(f"    Core {i}: makespan={max_finish}")
            else:
                core_results.append(None)

        # 计算整体指标
        all_avg_turnaround = []
        all_avg_waiting = []
        for r in core_results:
            if r:
                all_avg_turnaround.append(r['avg_turnaround'])
                all_avg_waiting.append(r['avg_waiting'])

        overall_turnaround = statistics.mean(all_avg_turnaround) if all_avg_turnaround else 0
        overall_waiting = statistics.mean(all_avg_waiting) if all_avg_waiting else 0

        print(f"\n  [多核调度结果]")
        print(f"  Makespan (总完成时间): {total_makespan}")
        print(f"  各核心平均周转时间: {overall_turnaround:.2f}")
        print(f"  各核心平均等待时间: {overall_waiting:.2f}")

        # 计算负载均衡度
        core_loads = [len(core.processes) for core in self.cores]
        if max(core_loads) > 0:
            load_balance = min(core_loads) / max(core_loads) if max(core_loads) > 0 else 1
            print(f"  负载均衡度: {load_balance:.2%} ({min(core_loads)}~{max(core_loads)} 进程/核心)")

        return {
            'total_makespan': total_makespan,
            'overall_turnaround': overall_turnaround,
            'overall_waiting': overall_waiting,
            'core_results': core_results,
            'load_balance': load_balance if max(core_loads) > 0 else 1,
        }

    @staticmethod
    def run_concurrency_experiment(num_processes: int = 40,
                                   max_cores: int = 8):
        """并发性能优化实验 —— 测试不同核心数下的加速比"""
        print("\n" + "=" * 70)
        print("并发性能优化实验 —— 多核加速比分析")
        print("=" * 70)

        workload = PerformanceTester.generate_workload(
            num_processes, workload_type="mixed", max_arrival=100, seed=9999)

        # 单核基准
        print("\n  [Step 1] 单核基准测试...")
        single_core = CPUScheduler()
        for pid, name, arrival, burst, priority, deadline in workload:
            single_core.add_process(pid, name, arrival, burst, priority)
        single_core.fcfs()
        baseline_makespan = max(p.finish_time for p in single_core.processes)
        print(f"  单核 Makespan: {baseline_makespan}")

        # 多核测试
        print(f"\n  [Step 2] 多核扩展性测试...")
        results = {}
        for num_cores in range(1, max_cores + 1):
            ms = MultiCoreScheduler(num_cores=num_cores)
            for pid, name, arrival, burst, priority, deadline in workload:
                ms.add_process(pid, name, arrival, burst, priority)
            ms.set_strategy("least_loaded")
            result = ms.run_simulation()

            speedup = baseline_makespan / result['total_makespan'] if result['total_makespan'] > 0 else 0
            efficiency = speedup / num_cores

            results[num_cores] = {
                **result,
                'speedup': speedup,
                'efficiency': efficiency,
            }
            print(f"  {num_cores} 核心: 加速比={speedup:.2f}x, 效率={efficiency:.2%}")

        # Amdahl's Law 分析
        print(f"\n  [Step 3] Amdahl 定律分析")
        print(f"  Amdahl 定律: Speedup = 1 / ((1-P) + P/N)")
        print(f"    其中 P = 可并行化比例, N = 核心数")
        print(f"  {'核心数':<10} {'实测加速比':<12} {'Amdahl P=0.9':<14} {'Amdahl P=0.95':<14}")
        print(f"  {'-'*50}")
        for n in [1, 2, 4, 8]:
            actual = results[min(n, max_cores)]['speedup']
            amdahl_90 = 1 / ((1 - 0.9) + 0.9 / n)
            amdahl_95 = 1 / ((1 - 0.95) + 0.95 / n)
            print(f"  {n:<10} {actual:<12.2f} {amdahl_90:<14.2f} {amdahl_95:<14.2f}")

        # 负载均衡策略对比
        print(f"\n  [Step 4] 负载均衡策略对比 (4核心)...")
        strategy_results = {}
        for strategy in ["round_robin", "least_loaded", "affinity"]:
            ms = MultiCoreScheduler(num_cores=4)
            for pid, name, arrival, burst, priority, deadline in workload:
                # 给部分进程设置 CPU 亲和性
                affinity = pid % 4 if strategy == "affinity" else -1
                ms.add_process(pid, name, arrival, burst, priority, affinity)
            ms.set_strategy(strategy)
            r = ms.run_simulation()
            strategy_results[strategy] = r
            print(f"  {strategy}: makespan={r['total_makespan']}, "
                  f"负载均衡度={r['load_balance']:.2%}")

        # 可视化
        if MATPLOTLIB_AVAILABLE:
            MultiCoreScheduler.plot_speedup(results)

        return {
            'baseline_makespan': baseline_makespan,
            'multi_core_results': results,
            'strategy_comparison': strategy_results,
        }

    @staticmethod
    def plot_speedup(results: Dict):
        """绘制加速比图"""
        fig, axes = plt.subplots(1, 2, figsize=(14, 5))

        cores = sorted(results.keys())
        speedups = [results[c]['speedup'] for c in cores]
        efficiencies = [results[c]['efficiency'] for c in cores]

        # 加速比
        axes[0].plot(cores, speedups, 'b-o', linewidth=2, markersize=8, label='实测加速比')
        axes[0].plot(cores, cores, 'k--', alpha=0.5, label='理想加速比')
        # Amdahl P=0.95
        amdahl_95 = [1 / ((1 - 0.95) + 0.95 / n) for n in cores]
        axes[0].plot(cores, amdahl_95, 'r--', alpha=0.6, label='Amdahl P=0.95')
        axes[0].set_xlabel('核心数')
        axes[0].set_ylabel('加速比')
        axes[0].set_title('多核加速比 (Speedup)')
        axes[0].legend()
        axes[0].grid(alpha=0.3)

        # 效率
        axes[1].bar(cores, efficiencies, color='steelblue', alpha=0.8)
        axes[1].axhline(y=1.0, color='k', linestyle='--', alpha=0.5, label='理想效率=100%')
        axes[1].set_xlabel('核心数')
        axes[1].set_ylabel('并行效率')
        axes[1].set_title('并行效率 (Efficiency = Speedup / N)')
        axes[1].legend()
        axes[1].grid(axis='y', alpha=0.3)

        fig.suptitle('并发性能优化 —— 多核扩展性分析', fontsize=14, fontweight='bold')
        plt.tight_layout()
        save_path = os.path.join(os.path.dirname(__file__), 'concurrency_speedup.png')
        plt.savefig(save_path, dpi=150)
        plt.show()
        print(f"\n  [Chart] 图表已保存至: {save_path}")


# ============================================================================
# 主程序
# ============================================================================

def main():
    """调度与性能优化 —— 高级实验主程序"""
    print("=" * 70)
    print("调度与性能优化 —— 高级实验")
    print("=" * 70)
    print("""
包含四个部分:
  A. 调度算法改进与优化
  B. 实时调度机制研究
  C. 系统性能测试与分析
  D. 并发性能优化实验
""")

    # 示例进程
    example_processes = [
        (1, "P1", 0, 5, 2, 10),
        (2, "P2", 1, 3, 1, 8),
        (3, "P3", 2, 8, 3, 15),
        (4, "P4", 3, 6, 4, 12),
        (5, "P5", 4, 2, 5, 9),
    ]

    while True:
        print("\n" + "=" * 70)
        print("请选择实验内容:")
        print("-" * 70)
        print("  A1. 自适应动态时间片RR (Adaptive RR)")
        print("  A2. 带老化机制的多级反馈队列 (Aging MLFQ)")
        print("  A3. 混合调度器 (Hybrid: SJF + RR)")
        print("  B1. 实时调度算法 (SRTF / MLFQ / CFS)")
        print("  B2. RMS 实时调度 (含 Liu-Layland 分析)")
        print("  B3. EDF 实时调度 (含利用率分析)")
        print("  B4. RMS vs EDF 对比")
        print("  C1. 不同负载模式对比测试")
        print("  C2. 大规模随机测试 (200进程)")
        print("  D1. 多核调度模拟")
        print("  D2. 并发加速比实验")
        print("  ALL. 运行全部实验")
        print("  0. 退出")
        print("=" * 70)

        choice = input("请输入选择: ").strip().upper()

        if choice == '0':
            print("实验结束。")
            break

        if choice in ('A1', 'A2', 'A3', 'B1', 'B2', 'B3', 'B4', 'ALL'):
            # 加载示例数据
            opt = OptimizedScheduler()
            rt = RealtimeScheduler()
            for pid, name, arrival, burst, priority, deadline in example_processes:
                opt.add_process(pid, name, arrival, burst, priority, deadline)
                rt.add_process(pid, name, arrival, burst, priority, deadline)

        # ===== Section A =====
        if choice == 'A1' or choice == 'ALL':
            print("\n>>> A1: 自适应动态时间片RR")
            opt.adaptive_rr()

        if choice == 'A2' or choice == 'ALL':
            print("\n>>> A2: 带老化机制的多级反馈队列")
            opt.aging_mlfq()

        if choice == 'A3' or choice == 'ALL':
            print("\n>>> A3: 混合调度器")
            opt.hybrid_scheduler(long_job_threshold=5)

        # ===== Section B =====
        if choice == 'B1' or choice == 'ALL':
            print("\n>>> B1: 实时调度算法 (SRTF / MLFQ / CFS)")
            rt.srtf()
            rt.mlfq()
            rt.cfs()

        if choice == 'B2' or choice == 'ALL':
            print("\n>>> B2: RMS 实时调度 (含 Liu-Layland 分析)")
            # 使用更合适的实时调度示例数据
            rt2 = RealtimeScheduler()
            rt_tasks = [
                (1, "T1", 0, 2, 1, 5),  # C=2, T=5
                (2, "T2", 0, 3, 2, 7),  # C=3, T=7
                (3, "T3", 0, 2, 3, 10), # C=2, T=10
            ]
            for pid, name, arrival, burst, priority, deadline in rt_tasks:
                rt2.add_process(pid, name, arrival, burst, priority, deadline)
            rt2.rms()

        if choice == 'B3' or choice == 'ALL':
            print("\n>>> B3: EDF 实时调度 (含利用率分析)")
            rt3 = RealtimeScheduler()
            rt_tasks = [
                (1, "T1", 0, 2, 1, 5),
                (2, "T2", 0, 3, 2, 7),
                (3, "T3", 0, 2, 3, 10),
            ]
            for pid, name, arrival, burst, priority, deadline in rt_tasks:
                rt3.add_process(pid, name, arrival, burst, priority, deadline)
            rt3.edf()

        if choice == 'B4' or choice == 'ALL':
            print("\n>>> B4: RMS vs EDF 对比")
            rt4 = RealtimeScheduler()
            for pid, name, arrival, burst, priority, deadline in rt_tasks:
                rt4.add_process(pid, name, arrival, burst, priority, deadline)
            rt4.compare_realtime()

        # ===== Section C =====
        if choice == 'C1' or choice == 'ALL':
            print("\n>>> C1: 不同负载模式对比测试")
            PerformanceTester.compare_workloads(num_processes=30)

        if choice == 'C2' or choice == 'ALL':
            print("\n>>> C2: 大规模随机测试 (200进程)")
            PerformanceTester.large_scale_test(num_processes=200)

        # ===== Section D =====
        if choice == 'D1' or choice == 'ALL':
            print("\n>>> D1: 多核调度模拟")
            ms = MultiCoreScheduler(num_cores=4)
            for pid, name, arrival, burst, priority, deadline in example_processes:
                ms.add_process(pid, name, arrival, burst, priority)
            for strategy in ["round_robin", "least_loaded", "affinity"]:
                ms.set_strategy(strategy)
                ms.run_simulation()

        if choice == 'D2' or choice == 'ALL':
            print("\n>>> D2: 并发加速比实验")
            MultiCoreScheduler.run_concurrency_experiment(
                num_processes=40, max_cores=8)

        if choice == 'ALL':
            print("\n" + "=" * 70)
            print("全部实验运行完毕！")
            print("=" * 70)
            break


if __name__ == "__main__":
    main()
