"""
处理机调度模拟
实现算法：FCFS、SJF、RR、优先级调度
"""

from dataclasses import dataclass
from typing import List, Optional

@dataclass
class Process:
    """进程类"""
    pid: int           # 进程ID
    name: str          # 进程名
    arrival_time: int  # 到达时间
    burst_time: int    # 服务时间
    priority: int      # 优先级（数值越小优先级越高）
    deadline: int = 0  # 截止时间（用于实时调度）

    # 调度结果
    start_time: int = 0      # 开始执行时间
    finish_time: int = 0     # 完成时间
    turnaround_time: int = 0 # 周转时间
    waiting_time: int = 0    # 等待时间
    response_ratio: float = 0 # 带权周转时间

    remaining_time: int = 0  # 剩余服务时间（用于RR算法）
    virtual_runtime: int = 0  # 虚拟运行时间（用于CFS算法）

    def __post_init__(self):
        self.remaining_time = self.burst_time
        self.virtual_runtime = 0  # 初始化虚拟运行时间
        # 如果没有指定截止时间，默认为到达时间+服务时间
        if self.deadline == 0:
            self.deadline = self.arrival_time + self.burst_time


class CPUScheduler:
    """CPU调度器"""

    def __init__(self):
        self.processes: List[Process] = []
        self.execution_log: List[tuple] = []  # (pid, start, end)

    def add_process(self, pid: int, name: str, arrival_time: int,
                    burst_time: int, priority: int = 0, deadline: int = 0):
        """添加进程"""
        process = Process(pid, name, arrival_time, burst_time, priority, deadline)
        self.processes.append(process)

    def reset_processes(self):
        """重置进程状态"""
        self.execution_log = []
        for p in self.processes:
            p.start_time = 0
            p.finish_time = 0
            p.turnaround_time = 0
            p.waiting_time = 0
            p.response_ratio = 0
            p.remaining_time = p.burst_time

    def calculate_metrics(self):
        """计算调度指标"""
        if not self.processes:
            self.cpu_utilization = 0
            self.throughput = 0
            self.avg_response_time = 0
            return

        # 计算基本指标
        total_response_time = 0
        max_finish_time = 0
        min_arrival_time = min(p.arrival_time for p in self.processes)

        for p in self.processes:
            p.turnaround_time = p.finish_time - p.arrival_time
            p.waiting_time = p.turnaround_time - p.burst_time
            p.response_ratio = p.turnaround_time / p.burst_time if p.burst_time > 0 else 0

            # 响应时间：首次开始时间 - 到达时间
            p.response_time = p.start_time - p.arrival_time
            total_response_time += p.response_time

            # 记录最大完成时间
            if p.finish_time > max_finish_time:
                max_finish_time = p.finish_time

        # 正确计算 CPU 利用率
        total_burst = sum(p.burst_time for p in self.processes)
        total_time = max_finish_time - min_arrival_time
        self.cpu_utilization = total_burst / total_time if total_time > 0 else 0

        # 吞吐量
        self.throughput = len(self.processes) / total_time if total_time > 0 else 0

        # 平均响应时间
        self.avg_response_time = total_response_time / len(self.processes)

    def print_results(self, algorithm_name: str):
        """打印调度结果"""
        print(f"\n{'='*60}")
        print(f"调度算法: {algorithm_name}")
        print('='*60)

        # 打印执行顺序
        print("\n进程执行顺序:")
        for pid, start, end in self.execution_log:
            process = next((p for p in self.processes if p.pid == pid), None)
            if process:
                print(f"  [{start:3d} - {end:3d}] 进程 {process.name}")

        # 打印进程详情表
        print("\n进程调度结果:")
        print("-" * 80)
        print(f"{'进程':<8}{'到达':<8}{'服务':<8}{'开始':<8}{'完成':<8}{'周转':<8}{'等待':<8}{'带权周转':<10}")
        print("-" * 80)

        total_turnaround = 0
        total_waiting = 0
        total_response_ratio = 0

        for p in sorted(self.processes, key=lambda x: x.pid):
            print(f"{p.name:<8}{p.arrival_time:<8}{p.burst_time:<8}"
                  f"{p.start_time:<8}{p.finish_time:<8}{p.turnaround_time:<8}"
                  f"{p.waiting_time:<8}{p.response_ratio:<10.2f}")
            total_turnaround += p.turnaround_time
            total_waiting += p.waiting_time
            total_response_ratio += p.response_ratio

        print("-" * 80)

        n = len(self.processes)
        avg_turnaround = total_turnaround / n
        avg_waiting = total_waiting / n
        avg_response_ratio = total_response_ratio / n

        print(f"\n平均周转时间: {avg_turnaround:.2f}")
        print(f"平均等待时间: {avg_waiting:.2f}")
        print(f"平均带权周转时间: {avg_response_ratio:.2f}")

        # 显示新的性能指标
        print(f"\nCPU利用率: {self.cpu_utilization:.2%}")
        print(f"吞吐量: {self.throughput:.4f} 进程/时间单位")
        print(f"平均响应时间: {self.avg_response_time:.2f}")

        # 如果是实时调度算法，显示截止时间错过率
        if 'deadline_miss_rate' in self.__dict__:
            deadline_miss_rate = self.deadline_miss_rate
            print(f"\n截止时间错过率: {deadline_miss_rate:.2%}")
            if 'missed_deadlines' in self.__dict__ and self.missed_deadlines:
                print("错过截止时间的进程:")
                for p in self.missed_deadlines:
                    print(f"  - {p.name}: 截止时间 {p.deadline}, 完成时间 {p.finish_time}")

        return {
            'avg_turnaround': avg_turnaround,
            'avg_waiting': avg_waiting,
            'avg_response_ratio': avg_response_ratio,
            'deadline_miss_rate': getattr(self, 'deadline_miss_rate', 0),
            'cpu_utilization': self.cpu_utilization,
            'throughput': self.throughput,
            'avg_response_time': self.avg_response_time
        }

    # ==================== 调度算法实现 ====================

    def fcfs(self) -> dict:
        """先来先服务调度算法 (First Come First Serve)"""
        self.reset_processes()

        # 按到达时间排序
        ready_queue = sorted(self.processes, key=lambda x: x.arrival_time)
        current_time = 0

        for process in ready_queue:
            # 如果当前时间小于到达时间，CPU空闲
            if current_time < process.arrival_time:
                current_time = process.arrival_time

            process.start_time = current_time
            process.finish_time = current_time + process.burst_time

            self.execution_log.append((process.pid, process.start_time, process.finish_time))
            current_time = process.finish_time

        self.calculate_metrics()
        return self.print_results("先来先服务 (FCFS)")

    def sjf(self) -> dict:
        """短作业优先调度算法 (Shortest Job First)"""
        self.reset_processes()

        processes_copy = self.processes.copy()
        current_time = 0
        completed = []

        while processes_copy:
            # 找出当前时间已到达的进程
            arrived = [p for p in processes_copy if p.arrival_time <= current_time]

            if not arrived:
                # 没有进程到达，时间推进
                current_time = min(p.arrival_time for p in processes_copy)
                continue

            # 选择服务时间最短的进程
            shortest = min(arrived, key=lambda x: x.burst_time)
            processes_copy.remove(shortest)

            shortest.start_time = current_time
            shortest.finish_time = current_time + shortest.burst_time

            self.execution_log.append((shortest.pid, shortest.start_time, shortest.finish_time))
            current_time = shortest.finish_time
            completed.append(shortest)

        self.calculate_metrics()
        return self.print_results("短作业优先 (SJF)")

    def rr(self, time_quantum: int = 2) -> dict:
        """时间片轮转调度算法 (Round Robin)"""
        self.reset_processes()

        # 按到达时间排序
        ready_queue = []
        processes_copy = sorted(self.processes, key=lambda x: x.arrival_time)
        current_time = 0
        process_index = 0

        # 添加第一个到达的进程
        if processes_copy:
            ready_queue.append(processes_copy[0])
            current_time = processes_copy[0].arrival_time
            process_index = 1

        while ready_queue or process_index < len(processes_copy):
            # 添加新到达的进程
            while (process_index < len(processes_copy) and
                   processes_copy[process_index].arrival_time <= current_time):
                ready_queue.append(processes_copy[process_index])
                process_index += 1

            if not ready_queue:
                # 没有就绪进程，时间推进到下一个进程到达
                if process_index < len(processes_copy):
                    current_time = processes_copy[process_index].arrival_time
                    ready_queue.append(processes_copy[process_index])
                    process_index += 1
                continue

            # 取出队首进程
            current_process = ready_queue.pop(0)

            # 记录首次开始时间
            if current_process.remaining_time == current_process.burst_time:
                current_process.start_time = current_time

            # 执行时间片
            exec_time = min(time_quantum, current_process.remaining_time)
            end_time = current_time + exec_time

            self.execution_log.append((current_process.pid, current_time, end_time))

            current_process.remaining_time -= exec_time
            current_time = end_time

            # 添加新到达的进程
            while (process_index < len(processes_copy) and
                   processes_copy[process_index].arrival_time <= current_time):
                ready_queue.append(processes_copy[process_index])
                process_index += 1

            # 如果进程未完成，重新加入队列
            if current_process.remaining_time > 0:
                ready_queue.append(current_process)
            else:
                current_process.finish_time = current_time

        self.calculate_metrics()
        return self.print_results(f"时间片轮转 (RR, 时间片={time_quantum})")

    def priority_scheduling(self) -> dict:
        """优先级调度算法（非抢占式）"""
        self.reset_processes()

        processes_copy = self.processes.copy()
        current_time = 0

        while processes_copy:
            # 找出当前时间已到达的进程
            arrived = [p for p in processes_copy if p.arrival_time <= current_time]

            if not arrived:
                current_time = min(p.arrival_time for p in processes_copy)
                continue

            # 选择优先级最高的进程（数值越小优先级越高）
            highest_priority = min(arrived, key=lambda x: x.priority)
            processes_copy.remove(highest_priority)

            highest_priority.start_time = current_time
            highest_priority.finish_time = current_time + highest_priority.burst_time

            self.execution_log.append((highest_priority.pid,
                                       highest_priority.start_time,
                                       highest_priority.finish_time))
            current_time = highest_priority.finish_time

        self.calculate_metrics()
        return self.print_results("优先级调度 (非抢占式)")

    def priority_preemptive(self) -> dict:
        """优先级调度算法（抢占式）"""
        self.reset_processes()

        processes_copy = self.processes.copy()
        current_time = 0
        current_process = None
        segment_start = 0  # 记录当前进程本段开始时间

        while processes_copy or current_process:
            # 找出当前时间已到达的进程
            arrived = [p for p in processes_copy if p.arrival_time <= current_time]

            if arrived:
                best = min(arrived, key=lambda x: x.priority)

                if current_process is None:
                    # 没有正在运行的进程，直接选最高优先级
                    current_process = best
                    processes_copy.remove(best)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time
                    segment_start = current_time

                elif best.priority < current_process.priority:
                    # 有更高优先级进程到达，发生抢占
                    # 记录当前进程本段执行日志
                    self.execution_log.append((current_process.pid, segment_start, current_time))
                    # 把被抢占的进程放回队列
                    processes_copy.append(current_process)
                    # 切换到新进程
                    current_process = best
                    processes_copy.remove(best)
                    if current_process.remaining_time == current_process.burst_time:
                        current_process.start_time = current_time
                    segment_start = current_time

            if current_process:
                current_process.remaining_time -= 1
                current_time += 1

                if current_process.remaining_time <= 0:
                    # 进程执行完毕
                    current_process.finish_time = current_time
                    self.execution_log.append((current_process.pid, segment_start, current_time))
                    current_process = None
            else:
                # 没有就绪进程，时间推进到下一个进程到达
                if processes_copy:
                    current_time = min(p.arrival_time for p in processes_copy)
                else:
                    break

        self.calculate_metrics()
        return self.print_results("优先级调度 (抢占式)")

    def compare_algorithms(self, time_quantum: int = 2):
        """比较不同调度算法的性能"""
        results = {
            'FCFS': self.fcfs(),
            'SJF': self.sjf(),
            'RR': self.rr(time_quantum),
            'Priority': self.priority_scheduling(),
            'Priority Preemptive': self.priority_preemptive(),
        }

        print("\n" + "="*60)
        print("算法性能比较")
        print("="*60)
        print(f"{'算法':<20}{'平均周转时间':<15}{'平均等待时间':<15}{'平均带权周转':<15}")
        print("-"*80)
        for algo, metrics in results.items():
            print(f"{algo:<20}{metrics['avg_turnaround']:<15.2f}"
                  f"{metrics['avg_waiting']:<15.2f}{metrics['avg_response_ratio']:<15.2f}")

        # 绘制比较图
        self.plot_comparison(results)

        return results

    def plot_comparison(self, results: dict):
        """绘制算法性能比较图（文本版本）"""
        print("\n" + "="*60)
        print("算法性能比较（文本版本）")
        print("="*60)
        print(f"{'算法':<20}{'平均周转时间':<15}{'平均等待时间':<15}{'平均带权周转':<15}")
        print("-"*80)
        for algo, metrics in results.items():
            print(f"{algo:<20}{metrics['avg_turnaround']:<15.2f}"
                  f"{metrics['avg_waiting']:<15.2f}{metrics['avg_response_ratio']:<15.2f}")
        print("="*60)

    def plot_gantt_chart(self):
        """绘制甘特图（文本版本）"""
        print("\n" + "="*60)
        print("进程调度甘特图（文本版本）")
        print("="*60)

        # 按开始时间排序执行日志
        sorted_log = sorted(self.execution_log, key=lambda x: x[1])

        current_time = 0
        print("时间轴: ", end="")
        for pid, start, end in sorted_log:
            process = next((p for p in self.processes if p.pid == pid), None)
            if process:
                # 打印时间轴
                if start > current_time:
                    print(" " * (start - current_time), end="")
                print(f"[{process.name}]", end="")
                current_time = end

        print("\n\n进程执行详情:")
        print("-" * 60)
        print(f"{'进程':<8}{'开始时间':<12}{'结束时间':<12}{'持续时间':<12}")
        print("-" * 60)

        for pid, start, end in sorted_log:
            process = next((p for p in self.processes if p.pid == pid), None)
            if process:
                duration = end - start
                print(f"{process.name:<8}{start:<12}{end:<12}{duration:<12}")

        print("="*60)


def input_processes() -> CPUScheduler:
    """动态输入进程参数"""
    scheduler = CPUScheduler()

    print("\n" + "="*50)
    print("进程参数输入")
    print("="*50)

    n = int(input("请输入进程数量: "))

    for i in range(n):
        print(f"\n--- 进程 {i+1} ---")
        name = input(f"  进程名称: ").strip() or f"P{i+1}"
        arrival_time = int(input(f"  到达时间: "))
        burst_time = int(input(f"  服务时间: "))
        priority = int(input(f"  优先级 (数值越小优先级越高): ") or "0")
        deadline = int(input(f"  截止时间 (0表示默认为到达时间+服务时间): ") or "0")

        scheduler.add_process(i+1, name, arrival_time, burst_time, priority, deadline)

    return scheduler


def use_example_data() -> CPUScheduler:
    """使用示例数据"""
    scheduler = CPUScheduler()

    # 示例进程数据 - 包含截止时间
    example_processes = [
        (1, "P1", 0, 5, 2, 10),
        (2, "P2", 1, 3, 1, 8),
        (3, "P3", 2, 8, 3, 15),
        (4, "P4", 3, 6, 4, 12),
        (5, "P5", 4, 2, 5, 9),
    ]

    for pid, name, arrival, burst, priority, deadline in example_processes:
        scheduler.add_process(pid, name, arrival, burst, priority, deadline)

    print("\n已加载示例数据:")
    print("-" * 60)
    print(f"{'进程':<8}{'到达时间':<12}{'服务时间':<12}{'优先级':<8}{'截止时间':<8}")
    print("-" * 60)
    for p in scheduler.processes:
        print(f"{p.name:<8}{p.arrival_time:<12}{p.burst_time:<12}{p.priority:<8}{p.deadline:<8}")

    return scheduler


def main():
    """主函数"""
    print("="*60)
    print("处理机调度模拟 —— 基础实验")
    print("="*60)
    print("实现算法: FCFS, SJF, RR, 优先级调度(非抢占+抢占)")

    # 选择数据输入方式
    print("\n请选择数据输入方式:")
    print("1. 动态输入进程参数")
    print("2. 使用示例数据")
    choice = input("请输入选择 (1/2): ")

    if choice == "1":
        scheduler = input_processes()  # 动态输入
    else:
        scheduler = use_example_data()  # 使用示例数据

    # 运行所有基础调度算法
    print("\n" + "-"*50)
    print("基础调度算法测试:")
    print("-"*50)

    print("\n1. 先来先服务 (FCFS):")
    scheduler.fcfs()

    print("\n2. 短作业优先 (SJF):")
    scheduler.sjf()

    print("\n3. 时间片轮转 (RR):")
    scheduler.rr(2)

    print("\n4. 优先级调度 (非抢占式):")
    scheduler.priority_scheduling()

    print("\n5. 优先级调度 (抢占式):")
    scheduler.priority_preemptive()

    print("\n6. 算法性能比较:")
    scheduler.compare_algorithms(2)

    print("\n7. 绘制甘特图（文本版本）:")
    scheduler.plot_gantt_chart()

    print("\n程序运行完成。")


if __name__ == "__main__":
    main()
