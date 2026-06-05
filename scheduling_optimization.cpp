/**
 * 操作系统课程设计 - 调度与性能优化 (C++ 实现) -- 高级实验
 *
 * Section A: 调度算法改进与优化
 *   - 自适应动态时间片RR
 *   - 带老化机制的多级反馈队列
 *   - 混合调度器 (SJF + RR)
 *
 * Section B: 实时调度机制研究
 *   - SRTF / MLFQ / CFS
 *   - RMS + Liu-Layland 可调度性分析
 *   - EDF + 利用率分析
 *   - RMS vs EDF 对比
 *
 * Section C: 系统性能测试与分析
 *   - 大规模随机测试
 *   - 不同负载模式对比
 *   - 文本可视化
 *
 * Section D: 并发性能优化实验
 *   - 多核调度模拟
 *   - 负载均衡策略
 *   - Amdahl 加速比分析
 *
 * 编译: g++ -std=c++17 -O2 scheduling_optimization.cpp -o scheduling_optimization
 * 运行: ./scheduling_optimization
 */
#include <climits>
#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

using namespace std;

// ==================== 进程结构 ====================
struct Process {
    int pid;
    string name;
    int arrival_time;
    int burst_time;
    int priority;
    int deadline;

    // 调度结果
    int start_time = 0;
    int finish_time = 0;
    int turnaround_time = 0;
    int waiting_time = 0;
    double response_ratio = 0.0;
    int response_time = 0;

    // 运行时状态
    int remaining_time;
    int virtual_runtime = 0;

    Process(int pid_, const string& name_, int arr, int burst, int pri, int dl = 0)
        : pid(pid_), name(name_), arrival_time(arr), burst_time(burst),
          priority(pri), deadline(dl), remaining_time(burst) {
        if (deadline == 0) deadline = arrival_time + burst_time;
    }
};

// ==================== 基础调度器 ====================
class CPUScheduler {
public:
    void addProcess(int pid, const string& name, int arr, int burst,
                    int priority = 0, int deadline = 0) {
        processes_.emplace_back(pid, name, arr, burst, priority, deadline);
    }

    void reset() {
        execution_log_.clear();
        missed_deadlines_.clear();
        deadline_miss_rate_ = -1;
        for (auto& p : processes_) {
            p.start_time = 0;
            p.finish_time = 0;
            p.turnaround_time = 0;
            p.waiting_time = 0;
            p.response_ratio = 0.0;
            p.response_time = 0;
            p.remaining_time = p.burst_time;
            p.virtual_runtime = 0;
        }
    }

    void calculateMetrics() {
        // 计算基本指标
        int max_finish_time = 0;
        int min_arrival_time = INT_MAX;

        for (auto& p : processes_) {
            p.turnaround_time = p.finish_time - p.arrival_time;
            p.waiting_time = p.turnaround_time - p.burst_time;
            p.response_ratio = (p.burst_time > 0) ? (double)p.turnaround_time / p.burst_time : 0;
            p.response_time = p.start_time - p.arrival_time;

            if (p.finish_time > max_finish_time) max_finish_time = p.finish_time;
            if (p.arrival_time < min_arrival_time) min_arrival_time = p.arrival_time;
        }

        // 正确计算 CPU 利用率
        int total_burst = 0;
        for (auto& p : processes_) total_burst += p.burst_time;
        int total_time = max_finish_time - min_arrival_time;
        cpu_utilization_ = (total_time > 0) ? (double)total_burst / total_time : 0;

        // 吞吐量
        throughput_ = (total_time > 0) ? (double)processes_.size() / total_time : 0;

        // 平均响应时间
        int total_rt = 0;
        for (auto& p : processes_) total_rt += p.response_time;
        avg_response_time_ = (double)total_rt / processes_.size();
    }
    struct Metrics {
        double avg_turnaround = 0, avg_waiting = 0, avg_response_ratio = 0;
        double deadline_miss_rate = 0;
        double cpu_utilization = 0, throughput = 0, avg_response_time = 0;
        double total_utilization = 0, liu_layland_bound = 0;
    };

    Metrics printResults(const string& algo_name) {
        cout << "\n============================================================\n";
        cout << "调度算法: " << algo_name << "\n";
        cout << "============================================================\n";

        cout << "\n进程执行顺序:\n";
        for (auto& [pid, start, end] : execution_log_) {
            if (pid < 0) continue;  // 跳过年老化标记
            auto it = find_if(processes_.begin(), processes_.end(),
                              [pid](const Process& p) { return p.pid == pid; });
            if (it != processes_.end())
                cout << "  [" << setw(3) << start << " - " << setw(3) << end
                     << "] 进程 " << it->name << "\n";
        }

        cout << "\n进程调度结果:\n" << string(80, '-') << "\n";
        cout << left << setw(8) << "进程" << setw(8) << "到达" << setw(8) << "服务"
             << setw(8) << "开始" << setw(8) << "完成" << setw(8) << "周转"
             << setw(8) << "等待" << setw(10) << "带权周转" << "\n";
        cout << string(80, '-') << "\n";

        vector<Process*> sorted;
        for (auto& p : processes_) sorted.push_back(&p);
        sort(sorted.begin(), sorted.end(),
             [](Process* a, Process* b) { return a->pid < b->pid; });

        double total_ta = 0, total_wt = 0, total_rr = 0;
        for (auto* p : sorted) {
            cout << left << setw(8) << p->name << setw(8) << p->arrival_time
                 << setw(8) << p->burst_time << setw(8) << p->start_time
                 << setw(8) << p->finish_time << setw(8) << p->turnaround_time
                 << setw(8) << p->waiting_time << setw(10) << fixed
                 << setprecision(2) << p->response_ratio << "\n";
            total_ta += p->turnaround_time;
            total_wt += p->waiting_time;
            total_rr += p->response_ratio;
        }
        cout << string(80, '-') << "\n";

        int n = processes_.size();
        Metrics m;
        m.avg_turnaround = total_ta / n;
        m.avg_waiting = total_wt / n;
        m.avg_response_ratio = total_rr / n;
        m.cpu_utilization = cpu_utilization_;
        m.throughput = throughput_;
        m.avg_response_time = avg_response_time_;

        cout << "\n平均周转时间: " << fixed << setprecision(2) << m.avg_turnaround;
        cout << "\n平均等待时间: " << m.avg_waiting;
        cout << "\n平均带权周转时间: " << m.avg_response_ratio;
        cout << "\n\nCPU利用率: " << m.cpu_utilization * 100 << "%";
        cout << "\n吞吐量: " << setprecision(4) << m.throughput << " 进程/时间单位";
        cout << "\n平均响应时间: " << m.avg_response_time;

        if (deadline_miss_rate_ >= 0) {
            m.deadline_miss_rate = deadline_miss_rate_;
            cout << "\n\n截止时间错过率: " << deadline_miss_rate_ * 100 << "%";
            if (!missed_deadlines_.empty()) {
                cout << "\n错过截止时间的进程:";
                for (auto* p : missed_deadlines_)
                    cout << "\n  - " << p->name << ": 截止 " << p->deadline
                         << ", 完成 " << p->finish_time;
            }
        }
        cout << "\n";
        return m;
    }

    // 基础调度算法声明 (定义在类外部)
    Metrics fcfs();
    Metrics sjf();
    Metrics rr(int time_quantum = 2);

    // 获取最大完成时间
    int getMaxFinishTime() const {
        int max_t = 0;
        for (auto& p : processes_) max_t = max(max_t, p.finish_time);
        return max_t;
    }

    // 甘特图
    void plotGanttChart() {
        cout << "\n============================================================\n";
        cout << "进程调度甘特图\n============================================================\n";

        auto sorted = execution_log_;
        sort(sorted.begin(), sorted.end(),
             [](auto& a, auto& b) { return get<1>(a) < get<1>(b); });

        cout << "\n进程执行详情:\n" << string(60, '-') << "\n";
        cout << left << setw(8) << "进程" << setw(12) << "开始时间"
             << setw(12) << "结束时间" << setw(12) << "持续时间" << "\n";
        cout << string(60, '-') << "\n";

        for (auto& [pid, start, end] : sorted) {
            if (pid < 0) continue;
            auto it = find_if(processes_.begin(), processes_.end(),
                              [pid](const Process& p) { return p.pid == pid; });
            if (it != processes_.end())
                cout << left << setw(8) << it->name << setw(12) << start
                     << setw(12) << end << setw(12) << (end - start) << "\n";
        }

        // 文本甘特图
        cout << "\n时间轴可视化:\n";
        for (auto& [pid, start, end] : sorted) {
            if (pid < 0) continue;
            auto it = find_if(processes_.begin(), processes_.end(),
                              [pid](const Process& p) { return p.pid == pid; });
            if (it != processes_.end()) {
                cout << string(start, ' ') << string(end - start, '#')
                     << " " << it->name << " [" << start << "-" << end << "]\n";
            }
        }
        cout << "============================================================\n";
    }

protected:
    vector<Process> processes_;
    vector<tuple<int, int, int>> execution_log_;  // (pid, start, end)
    double cpu_utilization_ = 0, throughput_ = 0, avg_response_time_ = 0;
    double deadline_miss_rate_ = -1;
    vector<Process*> missed_deadlines_;

    vector<Process> saveState() const { return processes_; }
    void restoreState(const vector<Process>& saved) {
        processes_ = saved;
        execution_log_.clear();
        missed_deadlines_.clear();
        deadline_miss_rate_ = -1;
    }
};


// ============================================================================
// SECTION A: 调度算法改进与优化
// ============================================================================

class OptimizedScheduler : public CPUScheduler {
public:
    // A1: 自适应动态时间片RR
    Metrics adaptiveRR(int min_quantum = 1, int max_quantum = 8) {
        reset();
        vector<Process*> sorted;
        for (auto& p : processes_) sorted.push_back(&p);
        sort(sorted.begin(), sorted.end(),
             [](Process* a, Process* b) { return a->arrival_time < b->arrival_time; });

        deque<Process*> ready_q;
        int current_time = 0, idx = 0;
        vector<int> quantum_log;

        if (!sorted.empty()) {
            ready_q.push_back(sorted[0]);
            current_time = sorted[0]->arrival_time;
            idx = 1;
        }

        while (!ready_q.empty() || idx < (int)sorted.size()) {
            while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time)
                ready_q.push_back(sorted[idx++]);

            if (ready_q.empty()) {
                if (idx < (int)sorted.size()) {
                    current_time = sorted[idx]->arrival_time;
                    ready_q.push_back(sorted[idx++]);
                }
                continue;
            }

            // 动态计算最优时间片
            double avg_burst = 0;
            for (auto* p : ready_q) avg_burst += p->remaining_time;
            avg_burst /= ready_q.size();
            int time_quantum = max(min_quantum, min(max_quantum, (int)(avg_burst * 0.8)));
            quantum_log.push_back(time_quantum);

            Process* cur = ready_q.front();
            ready_q.pop_front();

            if (cur->remaining_time == cur->burst_time)
                cur->start_time = current_time;

            int exec = min(time_quantum, cur->remaining_time);
            execution_log_.push_back({cur->pid, current_time, current_time + exec});
            cur->remaining_time -= exec;
            current_time += exec;

            while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time)
                ready_q.push_back(sorted[idx++]);

            if (cur->remaining_time > 0)
                ready_q.push_back(cur);
            else
                cur->finish_time = current_time;
        }

        calculateMetrics();
        auto m = printResults("自适应动态RR (时间片范围=[" +
                              to_string(min_quantum) + "," + to_string(max_quantum) + "])");
        if (!quantum_log.empty()) {
            double avg_q = accumulate(quantum_log.begin(), quantum_log.end(), 0.0) / quantum_log.size();
            cout << "  平均时间片: " << fixed << setprecision(1) << avg_q << "\n";
        }
        return m;
    }

    // A2: 带老化机制的多级反馈队列
    Metrics agingMLFQ(vector<int> time_quanta = {2, 4, 8}, int aging_threshold = 10) {
        reset();
        vector<deque<Process*>> queues(time_quanta.size());
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;
        map<int, int> wait_times;

        for (auto* p : remaining) {
            queues[0].push_back(p);
            wait_times[p->pid] = 0;
        }

        while (true) {
            // 新到达进程
            for (auto it = remaining.begin(); it != remaining.end(); ) {
                if ((*it)->arrival_time <= current_time) {
                    queues[0].push_back(*it);
                    wait_times[(*it)->pid] = 0;
                    it = remaining.erase(it);
                } else ++it;
            }

            // 老化检查
            for (int qi = 1; qi < (int)queues.size(); qi++) {
                vector<Process*> promoted;
                for (auto* p : queues[qi]) {
                    wait_times[p->pid]++;
                    if (wait_times[p->pid] > aging_threshold)
                        promoted.push_back(p);
                }
                for (auto* p : promoted) {
                    queues[qi].erase(
                        remove(queues[qi].begin(), queues[qi].end(), p),
                        queues[qi].end());
                    queues[0].push_back(p);
                    wait_times[p->pid] = 0;
                }
                if (!promoted.empty())
                    cout << "  [Aging@" << current_time << "] 提升 "
                         << promoted.size() << " 个进程到最高优先级\n";
            }

            // 找非空队列
            int q_idx = 0;
            while (q_idx < (int)queues.size() && queues[q_idx].empty()) q_idx++;
            if (q_idx == (int)queues.size()) {
                if (remaining.empty()) break;
                int min_arr = numeric_limits<int>::max();
                for (auto* p : remaining) min_arr = min(min_arr, p->arrival_time);
                current_time = min_arr;
                continue;
            }

            Process* cur = queues[q_idx].front();
            queues[q_idx].pop_front();

            if (cur->remaining_time == cur->burst_time)
                cur->start_time = current_time;

            int tq = time_quanta[q_idx];
            int exec = min(tq, cur->remaining_time);
            execution_log_.push_back({cur->pid, current_time, current_time + exec});
            cur->remaining_time -= exec;
            current_time += exec;

            if (cur->remaining_time > 0) {
                if (q_idx < (int)queues.size() - 1)
                    queues[q_idx + 1].push_back(cur);
                else
                    queues[q_idx].push_back(cur);
                wait_times[cur->pid] = 0;
            } else {
                cur->finish_time = current_time;
            }
        }

        calculateMetrics();
        string desc = "老化MLFQ (时间片={";
        for (int i = 0; i < (int)time_quanta.size(); i++) {
            if (i > 0) desc += ",";
            desc += to_string(time_quanta[i]);
        }
        desc += "}, 老化阈值=" + to_string(aging_threshold) + ")";
        return printResults(desc);
    }

    // A3: 混合调度器 (短作业SJF + 长作业RR)
    Metrics hybridScheduler(int long_job_threshold = 8) {
        reset();
        vector<Process*> all;
        for (auto& p : processes_) all.push_back(&p);
        sort(all.begin(), all.end(),
             [](Process* a, Process* b) { return a->arrival_time < b->arrival_time; });

        vector<Process*> short_q, long_q;
        map<int, int> starvation;
        for (auto* p : all) {
            if (p->burst_time <= long_job_threshold) short_q.push_back(p);
            else long_q.push_back(p);
            starvation[p->pid] = 0;
        }

        int current_time = 0;
        int time_quantum = 2, starvation_limit = 15;

        while (!short_q.empty() || !long_q.empty()) {
            vector<Process*> short_arr, long_arr;
            for (auto* p : short_q)
                if (p->arrival_time <= current_time) short_arr.push_back(p);
            for (auto* p : long_q)
                if (p->arrival_time <= current_time) long_arr.push_back(p);

            if (short_arr.empty() && long_arr.empty()) {
                int min_t = numeric_limits<int>::max();
                for (auto* p : short_q) min_t = min(min_t, p->arrival_time);
                for (auto* p : long_q) min_t = min(min_t, p->arrival_time);
                current_time = min_t;
                continue;
            }

            // 饥饿检查
            for (auto* p : long_arr) starvation[p->pid]++;

            Process* cur = nullptr;
            int exec = 0;

            // 检查是否有饥饿的长作业
            Process* starved = nullptr;
            for (auto* p : long_arr)
                if (starvation[p->pid] > starvation_limit) { starved = p; break; }

            if (starved) {
                cur = starved;
                long_q.erase(remove(long_q.begin(), long_q.end(), cur), long_q.end());
                exec = min(time_quantum, cur->remaining_time);
                starvation[cur->pid] = 0;
            } else if (!short_arr.empty()) {
                cur = *min_element(short_arr.begin(), short_arr.end(),
                    [](Process* a, Process* b) { return a->burst_time < b->burst_time; });
                short_q.erase(remove(short_q.begin(), short_q.end(), cur), short_q.end());
                exec = cur->remaining_time;
            } else {
                cur = long_arr[0];
                long_q.erase(remove(long_q.begin(), long_q.end(), cur), long_q.end());
                exec = min(time_quantum, cur->remaining_time);
                starvation[cur->pid] = 0;
            }

            if (cur->remaining_time == cur->burst_time)
                cur->start_time = current_time;

            execution_log_.push_back({cur->pid, current_time, current_time + exec});
            cur->remaining_time -= exec;
            current_time += exec;

            if (cur->remaining_time > 0) {
                long_q.push_back(cur);
                starvation[cur->pid] = 0;
            } else {
                cur->finish_time = current_time;
            }
        }

        calculateMetrics();
        return printResults("混合调度 (短作业阈值<=" + to_string(long_job_threshold) +
                            ", RR时间片=" + to_string(time_quantum) + ")");
    }
};


// ============================================================================
// SECTION B: 实时调度机制研究
// ============================================================================

class RealtimeScheduler : public CPUScheduler {
public:
    // B1: SRTF
    Metrics srtf() {
        reset();
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;
        Process* current = nullptr;
        int segment_start = 0;

        while (!remaining.empty() || current) {
            vector<Process*> arrived;
            for (auto* p : remaining)
                if (p->arrival_time <= current_time) arrived.push_back(p);

            if (!arrived.empty()) {
                auto* sr = *min_element(arrived.begin(), arrived.end(),
                    [](Process* a, Process* b) { return a->remaining_time < b->remaining_time; });

                if (current && sr->remaining_time < current->remaining_time) {
                    execution_log_.push_back({current->pid, segment_start, current_time});
                    current = sr;
                    remaining.erase(remove(remaining.begin(), remaining.end(), sr), remaining.end());
                    if (current->remaining_time == current->burst_time)
                        current->start_time = current_time;
                    segment_start = current_time;
                } else if (!current) {
                    current = sr;
                    remaining.erase(remove(remaining.begin(), remaining.end(), sr), remaining.end());
                    if (current->remaining_time == current->burst_time)
                        current->start_time = current_time;
                    segment_start = current_time;
                }
            }

            if (current) {
                current->remaining_time--;
                current_time++;
                if (current->remaining_time <= 0) {
                    current->finish_time = current_time;
                    execution_log_.push_back({current->pid, segment_start, current->finish_time});
                    current = nullptr;
                }
            } else {
                if (!remaining.empty()) {
                    int min_arr = numeric_limits<int>::max();
                    for (auto* p : remaining) min_arr = min(min_arr, p->arrival_time);
                    current_time = min_arr;
                }
            }
        }
        calculateMetrics();
        return printResults("最短剩余时间优先 (SRTF)");
    }

    // B2: MLFQ
    Metrics mlfq(vector<int> time_quanta = {2, 4, 8}) {
        reset();
        vector<deque<Process*>> queues(time_quanta.size());
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;

        while (true) {
            for (auto it = remaining.begin(); it != remaining.end(); ) {
                if ((*it)->arrival_time <= current_time) {
                    queues[0].push_back(*it);
                    it = remaining.erase(it);
                } else ++it;
            }

            int q_idx = 0;
            while (q_idx < (int)queues.size() && queues[q_idx].empty()) q_idx++;

            if (q_idx == (int)queues.size()) {
                if (remaining.empty()) break;
                int min_arr = numeric_limits<int>::max();
                for (auto* p : remaining) min_arr = min(min_arr, p->arrival_time);
                current_time = min_arr;
                continue;
            }

            Process* cur = queues[q_idx].front();
            queues[q_idx].pop_front();

            if (cur->remaining_time == cur->burst_time)
                cur->start_time = current_time;

            int tq = time_quanta[q_idx];
            int exec = min(tq, cur->remaining_time);
            execution_log_.push_back({cur->pid, current_time, current_time + exec});
            cur->remaining_time -= exec;
            current_time += exec;

            if (cur->remaining_time > 0) {
                if (q_idx < (int)queues.size() - 1)
                    queues[q_idx + 1].push_back(cur);
                else
                    queues[q_idx].push_back(cur);
            } else {
                cur->finish_time = current_time;
            }
        }
        calculateMetrics();
        string desc = "多级反馈队列 (MLFQ, 时间片={";
        for (int i = 0; i < (int)time_quanta.size(); i++) {
            if (i > 0) desc += ",";
            desc += to_string(time_quanta[i]);
        }
        desc += "})";
        return printResults(desc);
    }

    // B3: CFS 简化版
    Metrics cfs() {
        reset();
        vector<Process*> sorted;
        for (auto& p : processes_) sorted.push_back(&p);
        sort(sorted.begin(), sorted.end(),
             [](Process* a, Process* b) { return a->arrival_time < b->arrival_time; });

        vector<Process*> ready_q;
        Process* current = nullptr;
        int current_time = 0, idx = 0;

        while (idx < (int)sorted.size() || !ready_q.empty() || current) {
            while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time)
                ready_q.push_back(sorted[idx++]);

            if (ready_q.empty() && !current) {
                if (idx < (int)sorted.size()) {
                    current_time = sorted[idx]->arrival_time;
                    continue;
                } else break;
            }

            if (!current) {
                auto* min_vr = *min_element(ready_q.begin(), ready_q.end(),
                    [](Process* a, Process* b) { return a->virtual_runtime < b->virtual_runtime; });
                ready_q.erase(remove(ready_q.begin(), ready_q.end(), min_vr), ready_q.end());
                current = min_vr;
                if (current->remaining_time == current->burst_time)
                    current->start_time = current_time;
            }

            current->remaining_time--;
            current->virtual_runtime++;
            current_time++;

            while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time) {
                auto* np = sorted[idx++];
                ready_q.push_back(np);
                if (np->virtual_runtime < current->virtual_runtime) {
                    if (find(ready_q.begin(), ready_q.end(), current) == ready_q.end())
                        ready_q.push_back(current);
                    current = np;
                    ready_q.erase(remove(ready_q.begin(), ready_q.end(), np), ready_q.end());
                }
            }

            if (current->remaining_time <= 0) {
                current->finish_time = current_time;
                execution_log_.push_back({current->pid, current->start_time, current->finish_time});
                current = nullptr;
            }
        }
        calculateMetrics();
        return printResults("公平调度 (CFS 简化版)");
    }

    // B4: RMS + Liu-Layland 分析
    Metrics rms() {
        reset();
        missed_deadlines_.clear();

        // Liu-Layland 可调度性分析
        cout << "\n  [Liu-Layland 可调度性分析]\n";
        double total_util = 0;
        for (auto& p : processes_) {
            int period = p.deadline - p.arrival_time;
            if (period > 0) {
                double util = (double)p.burst_time / period;
                total_util += util;
                cout << "    " << p.name << ": C=" << p.burst_time
                     << ", T=" << period << ", U=" << fixed << setprecision(3) << util << "\n";
            }
        }
        int n = processes_.size();
        double ll_bound = n * (pow(2.0, 1.0 / n) - 1);
        cout << "    总利用率 U=" << total_util << "\n";
        cout << "    Liu-Layland 上界 (n=" << n << "): " << ll_bound << "\n";

        if (total_util <= ll_bound)
            cout << "    [OK] U <= bound -> 系统一定可调度\n";
        else if (total_util <= 1.0)
            cout << "    [WARN] U > bound 但 <= 1.0 -> 系统可能可调度\n";
        else
            cout << "    [FAIL] U > 1.0 -> 系统不可调度 (过载)\n";

        // RMS 调度
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;
        Process* current = nullptr;
        int segment_start = 0;

        while (!remaining.empty() || current) {
            vector<Process*> arrived;
            for (auto* p : remaining)
                if (p->arrival_time <= current_time) arrived.push_back(p);

            if (!arrived.empty()) {
                auto* hp = *min_element(arrived.begin(), arrived.end(),
                    [](Process* a, Process* b) {
                        return (a->deadline - a->arrival_time) < (b->deadline - b->arrival_time);
                    });

                if (current) {
                    if ((hp->deadline - hp->arrival_time) <
                        (current->deadline - current->arrival_time)) {
                        execution_log_.push_back({current->pid, segment_start, current_time});
                        current = hp;
                        remaining.erase(remove(remaining.begin(), remaining.end(), hp), remaining.end());
                        if (current->remaining_time == current->burst_time)
                            current->start_time = current_time;
                        segment_start = current_time;
                    }
                } else {
                    current = hp;
                    remaining.erase(remove(remaining.begin(), remaining.end(), hp), remaining.end());
                    if (current->remaining_time == current->burst_time)
                        current->start_time = current_time;
                    segment_start = current_time;
                }
            }

            if (current) {
                current->remaining_time--;
                current_time++;
                if (current->remaining_time <= 0) {
                    current->finish_time = current_time;
                    execution_log_.push_back({current->pid, segment_start, current->finish_time});
                    if (current->finish_time > current->deadline)
                        missed_deadlines_.push_back(current);
                    current = nullptr;
                }
            } else {
                if (!remaining.empty()) {
                    int min_arr = numeric_limits<int>::max();
                    for (auto* p : remaining) min_arr = min(min_arr, p->arrival_time);
                    current_time = min_arr;
                }
            }
        }

        deadline_miss_rate_ = n ? (double)missed_deadlines_.size() / n : 0;
        calculateMetrics();
        auto m = printResults("RMS调度 (固定优先级实时调度)");
        m.total_utilization = total_util;
        m.liu_layland_bound = ll_bound;

        cout << "\n  [实时性能分析]\n";
        cout << "    截止时间错过率: " << deadline_miss_rate_ * 100 << "%\n";
        cout << "    总利用率: " << total_util << "\n";
        if (missed_deadlines_.empty())
            cout << "    [OK] 所有进程均在截止时间前完成\n";
        else
            cout << "    错过截止时间的进程: ";
            for (auto* p : missed_deadlines_) cout << p->name << " ";
            cout << "\n";

        return m;
    }

    // B5: EDF + 利用率分析
    Metrics edf() {
        reset();
        missed_deadlines_.clear();

        // EDF 利用率分析
        cout << "\n  [EDF 利用率分析]\n";
        double total_util = 0;
        for (auto& p : processes_) {
            int period = p.deadline - p.arrival_time;
            if (period > 0) {
                double util = (double)p.burst_time / period;
                total_util += util;
                cout << "    " << p.name << ": C=" << p.burst_time
                     << ", T=" << period << ", U=" << fixed << setprecision(3) << util << "\n";
            }
        }
        cout << "    总利用率 U=" << total_util << "\n";
        cout << "    EDF 理论上界: 1.000\n";
        if (total_util <= 1.0)
            cout << "    [OK] U <= 1.0 -> EDF 可以成功调度\n";
        else
            cout << "    [FAIL] U > 1.0 -> 任何算法都无法调度\n";

        // EDF 调度
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;
        Process* current = nullptr;
        int segment_start = 0;

        while (!remaining.empty() || current) {
            vector<Process*> arrived;
            for (auto* p : remaining)
                if (p->arrival_time <= current_time) arrived.push_back(p);

            if (!arrived.empty()) {
                auto* ed = *min_element(arrived.begin(), arrived.end(),
                    [](Process* a, Process* b) { return a->deadline < b->deadline; });

                if (current) {
                    if (ed->deadline < current->deadline) {
                        execution_log_.push_back({current->pid, segment_start, current_time});
                        current = ed;
                        remaining.erase(remove(remaining.begin(), remaining.end(), ed), remaining.end());
                        if (current->remaining_time == current->burst_time)
                            current->start_time = current_time;
                        segment_start = current_time;
                    }
                } else {
                    current = ed;
                    remaining.erase(remove(remaining.begin(), remaining.end(), ed), remaining.end());
                    if (current->remaining_time == current->burst_time)
                        current->start_time = current_time;
                    segment_start = current_time;
                }
            }

            if (current) {
                current->remaining_time--;
                current_time++;
                if (current->remaining_time <= 0) {
                    current->finish_time = current_time;
                    execution_log_.push_back({current->pid, segment_start, current->finish_time});
                    if (current->finish_time > current->deadline)
                        missed_deadlines_.push_back(current);
                    current = nullptr;
                }
            } else {
                if (!remaining.empty()) {
                    int min_arr = numeric_limits<int>::max();
                    for (auto* p : remaining) min_arr = min(min_arr, p->arrival_time);
                    current_time = min_arr;
                }
            }
        }

        int n = processes_.size();
        deadline_miss_rate_ = n ? (double)missed_deadlines_.size() / n : 0;
        calculateMetrics();
        auto m = printResults("EDF调度 (动态优先级实时调度)");
        m.total_utilization = total_util;

        cout << "\n  [实时性能分析]\n";
        cout << "    截止时间错过率: " << deadline_miss_rate_ * 100 << "%\n";
        if (missed_deadlines_.empty())
            cout << "    [OK] 所有进程均在截止时间前完成\n";
        else {
            cout << "    错过截止时间的进程: ";
            for (auto* p : missed_deadlines_) cout << p->name << " ";
            cout << "\n";
        }

        return m;
    }

    // B6: RMS vs EDF 对比
    void compareRealtime() {
        cout << "\n======================================================================\n";
        cout << "实时调度算法对比分析: RMS vs EDF\n";
        cout << "======================================================================\n";
        cout << R"(
+----------------------+---------------------------+---------------------------+
|       特性           |    RMS (单调速率调度)      |    EDF (最早截止时间)      |
+----------------------+---------------------------+---------------------------+
|  优先级类型          |  固定优先级 (静态)         |  动态优先级                |
|  优先级依据          |  周期越短优先级越高        |  截止时间越早优先级越高    |
|  理论上界 (n个任务)  |  n(2^(1/n)-1) -> ln(2)   |  1.0 (100%)               |
|  最优性              |  固定优先级中最优          |  所有算法中最优            |
|  过载行为            |  可预测 (低优先级先miss)   |  不可预测 (多米诺效应)     |
|  实现复杂度          |  简单 (O(log n))          |  较复杂                    |
|  适用场景            |  周期固定的硬实时系统      |  动态变化的软实时系统      |
+----------------------+---------------------------+---------------------------+
)";

        auto saved = saveState();
        auto rms_r = rms();
        restoreState(saved);
        cout << "\n";
        auto edf_r = edf();

        cout << "\n  性能对比:\n";
        cout << "  " << left << setw(20) << "指标" << setw(15) << "RMS" << setw(15) << "EDF" << "\n";
        cout << "  " << string(50, '-') << "\n";
        cout << "  " << left << setw(20) << "平均周转时间"
             << setw(15) << fixed << setprecision(2) << rms_r.avg_turnaround
             << setw(15) << edf_r.avg_turnaround << "\n";
        cout << "  " << left << setw(20) << "平均等待时间"
             << setw(15) << rms_r.avg_waiting
             << setw(15) << edf_r.avg_waiting << "\n";
        cout << "  " << left << setw(20) << "截止时间错过率"
             << setw(15) << rms_r.deadline_miss_rate * 100 << "%"
             << setw(15) << edf_r.deadline_miss_rate * 100 << "%\n";
    }
};


// ============================================================================
// SECTION C: 系统性能测试与分析
// ============================================================================

class PerformanceTester {
    struct AlgoResult {
        string name;
        CPUScheduler::Metrics metrics;
    };
public:
    static vector<tuple<int, string, int, int, int, int>>
    generateWorkload(int num, const string& type = "mixed", int max_arr = 100, int seed = 42) {
        mt19937 rng(seed);
        vector<tuple<int, string, int, int, int, int>> processes;

        for (int i = 1; i <= num; i++) {
            int burst, arrival;
            if (type == "cpu_bound") {
                burst = uniform_int_distribution<>(10, 30)(rng);
                arrival = uniform_int_distribution<>(0, max_arr)(rng);
            } else if (type == "io_bound") {
                burst = uniform_int_distribution<>(1, 5)(rng);
                arrival = uniform_int_distribution<>(0, max_arr / 5)(rng);
            } else if (type == "batch") {
                burst = uniform_int_distribution<>(1, 20)(rng);
                arrival = uniform_int_distribution<>(0, 3)(rng);
            } else {  // mixed
                burst = uniform_int_distribution<>(1, 20)(rng);
                arrival = uniform_int_distribution<>(0, max_arr)(rng);
            }
            int priority = uniform_int_distribution<>(1, 10)(rng);
            int deadline = arrival + burst + uniform_int_distribution<>(0, burst)(rng);
            processes.emplace_back(i, "P" + to_string(i), arrival, burst, priority, deadline);
        }
        return processes;
    }

    static void runBenchmark(const string& algo_name,
                             function<CPUScheduler::Metrics()> func,
                             const vector<tuple<int, string, int, int, int, int>>& workload,
                             map<string, CPUScheduler::Metrics>& results) {
        CPUScheduler sched;
        for (auto& [pid, name, arr, burst, pri, dl] : workload)
            sched.addProcess(pid, name, arr, burst, pri, dl);
        try {
            results[algo_name] = func();
        } catch (...) {
            cout << "    [WARN] " << algo_name << " 执行失败\n";
        }
    }

    static void compareWorkloads(int num_processes = 30) {
        cout << "\n======================================================================\n";
        cout << "系统性能测试与分析 -- 不同负载模式对比\n";
        cout << "======================================================================\n";

        vector<string> wtypes = {"cpu_bound", "io_bound", "batch", "mixed"};
        vector<string> wlabels = {"CPU密集型", "IO密集型", "批处理", "混合"};

        for (int wi = 0; wi < (int)wtypes.size(); wi++) {
            cout << "\n负载模式: " << wlabels[wi] << "\n";
            cout << string(70, '-') << "\n";

            auto wl = generateWorkload(num_processes, wtypes[wi], 100, 100 + wi * 10);

            cout << "  " << left << setw(15) << "算法" << setw(12) << "平均周转"
                 << setw(12) << "平均等待" << setw(12) << "带权周转" << "\n";
            cout << "  " << string(51, '-') << "\n";

            // FCFS
            {
                CPUScheduler s;
                for (auto& [pid, n, arr, burst, pri, dl] : wl)
                    s.addProcess(pid, n, arr, burst, pri, dl);
                auto m = fcfs_wrapper(s);
                print_metric("FCFS", m);
            }
            // SJF
            {
                CPUScheduler s;
                for (auto& [pid, n, arr, burst, pri, dl] : wl)
                    s.addProcess(pid, n, arr, burst, pri, dl);
                auto m = sjf_wrapper(s);
                print_metric("SJF", m);
            }
            // RR
            {
                CPUScheduler s;
                for (auto& [pid, n, arr, burst, pri, dl] : wl)
                    s.addProcess(pid, n, arr, burst, pri, dl);
                auto m = rr_wrapper(s);
                print_metric("RR(q=2)", m);
            }
            // SRTF
            {
                RealtimeScheduler s;
                for (auto& [pid, n, arr, burst, pri, dl] : wl)
                    s.addProcess(pid, n, arr, burst, pri, dl);
                auto m = s.srtf();
                print_metric("SRTF", m);
            }
            // AdaptiveRR
            {
                OptimizedScheduler s;
                for (auto& [pid, n, arr, burst, pri, dl] : wl)
                    s.addProcess(pid, n, arr, burst, pri, dl);
                auto m = s.adaptiveRR();
                print_metric("AdaptiveRR", m);
            }
            // Hybrid
            {
                OptimizedScheduler s;
                for (auto& [pid, n, arr, burst, pri, dl] : wl)
                    s.addProcess(pid, n, arr, burst, pri, dl);
                auto m = s.hybridScheduler(8);
                print_metric("Hybrid", m);
            }
        }
    }

    static void largeScaleTest(int num_processes = 200) {
        cout << "\n======================================================================\n";
        cout << "大规模随机测试 (" << num_processes << " 个进程)\n";
        cout << "======================================================================\n";

        auto wl = generateWorkload(num_processes, "mixed", 200, 12345);

        double avg_burst = 0;
        for (auto& [pid, n, arr, burst, pri, dl] : wl) avg_burst += burst;
        avg_burst /= num_processes;
        cout << "  进程数量: " << num_processes << "\n";
        cout << "  平均服务时间: " << fixed << setprecision(1) << avg_burst << "\n";

        vector<AlgoResult> results;

        // 测试所有算法
        auto test_basic = [&](const string& name, auto func) {
            CPUScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({name, func(s)});
        };

        auto test_adv = [&](const string& name, auto make_sched, auto func) {
            auto s = make_sched();
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s->addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({name, (s.get()->*func)()});
        };

        test_basic("FCFS", fcfs_wrapper);
        test_basic("SJF", sjf_wrapper);
        test_basic("RR(q=2)", rr_wrapper);

        // SRTF
        {
            RealtimeScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({"SRTF", s.srtf()});
        }
        // MLFQ
        {
            RealtimeScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({"MLFQ", s.mlfq()});
        }
        // CFS
        {
            RealtimeScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({"CFS", s.cfs()});
        }
        // AdaptiveRR
        {
            OptimizedScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({"AdaptiveRR", s.adaptiveRR()});
        }
        // AgingMLFQ
        {
            OptimizedScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({"AgingMLFQ", s.agingMLFQ()});
        }
        // Hybrid
        {
            OptimizedScheduler s;
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                s.addProcess(pid, n, arr, burst, pri, dl);
            results.push_back({"Hybrid", s.hybridScheduler()});
        }

        // 按周转时间排序
        sort(results.begin(), results.end(),
             [](const AlgoResult& a, const AlgoResult& b) {
                 return a.metrics.avg_turnaround < b.metrics.avg_turnaround;
             });

        cout << "\n  " << left << setw(18) << "算法" << setw(12) << "平均周转"
             << setw(12) << "平均等待" << setw(12) << "CPU利用率" << "\n";
        cout << "  " << string(54, '-') << "\n";

        for (int i = 0; i < (int)results.size(); i++) {
            auto& r = results[i];
            string prefix = (i == 0) ? "[1st] " : (i == 1) ? "[2nd] " : (i == 2) ? "[3rd] " : "  " + to_string(i + 1) + ". ";
            cout << "  " << prefix << left << setw(14) << r.name
                 << setw(12) << fixed << setprecision(2) << r.metrics.avg_turnaround
                 << setw(12) << r.metrics.avg_waiting
                 << setw(12) << r.metrics.cpu_utilization * 100 << "%\n";
        }

        cout << "\n  [分析]\n";
        cout << "    最优算法: " << results[0].name
             << " (平均周转=" << results[0].metrics.avg_turnaround << ")\n";
        int last = results.size() - 1;
        cout << "    最差算法: " << results[last].name
             << " (平均周转=" << results[last].metrics.avg_turnaround << ")\n";
        cout << "    性能差距: "
             << (results[last].metrics.avg_turnaround - results[0].metrics.avg_turnaround)
             << " (" << (results[last].metrics.avg_turnaround / results[0].metrics.avg_turnaround)
             << "x)\n";

        // 文本柱状图
        plotTextBar(results);
    }

    static void plotTextBar(const vector<AlgoResult>& results) {
        cout << "\n  [文本柱状图 - 平均周转时间]\n";
        double max_val = 0;
        for (auto& r : results) max_val = max(max_val, r.metrics.avg_turnaround);
        int max_width = 50;
        for (auto& r : results) {
            int bar_len = max_val > 0 ? (int)(r.metrics.avg_turnaround / max_val * max_width) : 0;
            cout << "  " << left << setw(14) << r.name << " |"
                 << string(bar_len, '#') << string(max_width - bar_len, ' ')
                 << "| " << fixed << setprecision(2) << r.metrics.avg_turnaround << "\n";
        }
        cout << "  " << string(14, ' ') << " +" << string(max_width, '-') << "+\n";
    }

private:
    static void print_metric(const string& name, const CPUScheduler::Metrics& m) {
        cout << "  " << left << setw(15) << name << setw(12) << fixed
             << setprecision(2) << m.avg_turnaround
             << setw(12) << m.avg_waiting
             << setw(12) << m.avg_response_ratio << "\n";
    }

    static CPUScheduler::Metrics fcfs_wrapper(CPUScheduler& s) { return s.fcfs(); }
    static CPUScheduler::Metrics sjf_wrapper(CPUScheduler& s) { return s.sjf(); }
    static CPUScheduler::Metrics rr_wrapper(CPUScheduler& s) { return s.rr(2); }
};



// ============================================================================
// SECTION D: 并发性能优化实验
// ============================================================================

class MultiCoreScheduler {
public:
    MultiCoreScheduler(int cores = 4) : num_cores_(cores), strategy_("round_robin") {}

    void addProcess(int pid, const string& name, int arr, int burst,
                    int pri = 0, int affinity = -1) {
        all_processes_.emplace_back(pid, name, arr, burst, pri);
        affinities_.push_back(affinity);
    }

    void setStrategy(const string& s) { strategy_ = s; }

    void runSimulation() {
        cout << "\n======================================================================\n";
        cout << "多核调度模拟: " << num_cores_ << " 核心, 策略: " << strategy_ << "\n";
        cout << "======================================================================\n";

        // 重置核心
        vector<vector<Process>> core_procs(num_cores_);

        // 按到达时间排序
        vector<int> indices(all_processes_.size());
        iota(indices.begin(), indices.end(), 0);
        sort(indices.begin(), indices.end(), [&](int a, int b) {
            return all_processes_[a].arrival_time < all_processes_[b].arrival_time;
        });

        vector<int> core_loads(num_cores_, 0);

        if (strategy_ == "round_robin") {
            for (int i = 0; i < (int)indices.size(); i++) {
                int core = i % num_cores_;
                core_procs[core].push_back(all_processes_[indices[i]]);
            }
        } else if (strategy_ == "least_loaded") {
            for (int idx : indices) {
                int core = min_element(core_loads.begin(), core_loads.end()) - core_loads.begin();
                core_procs[core].push_back(all_processes_[idx]);
                core_loads[core] += all_processes_[idx].burst_time;
            }
        } else if (strategy_ == "affinity") {
            for (int idx : indices) {
                int aff = affinities_[idx];
                int core = (aff >= 0 && aff < num_cores_) ? aff
                    : min_element(core_loads.begin(), core_loads.end()) - core_loads.begin();
                core_procs[core].push_back(all_processes_[idx]);
                core_loads[core] += all_processes_[idx].burst_time;
            }
        }

        cout << "\n  进程分配情况:\n";
        for (int i = 0; i < num_cores_; i++)
            cout << "    Core " << i << ": " << core_procs[i].size() << " 个进程\n";

        // 每个核心独立调度 (RR)
        int total_makespan = 0;
        vector<double> all_turnaround, all_waiting;

        for (int i = 0; i < num_cores_; i++) {
            if (core_procs[i].empty()) continue;

            CPUScheduler sched;
            for (auto& p : core_procs[i])
                sched.addProcess(p.pid, p.name, p.arrival_time, p.burst_time, p.priority);
            auto m = sched.rr(2);

            int core_makespan = sched.getMaxFinishTime();
            total_makespan = max(total_makespan, core_makespan);

            all_turnaround.push_back(m.avg_turnaround);
            all_waiting.push_back(m.avg_waiting);
        }

        // 计算整体指标（简化）
        double overall_ta = accumulate(all_turnaround.begin(), all_turnaround.end(), 0.0)
                           / max(1, (int)all_turnaround.size());
        double overall_wt = accumulate(all_waiting.begin(), all_waiting.end(), 0.0)
                           / max(1, (int)all_waiting.size());

        cout << "\n  [多核调度结果]\n";
        cout << "  Makespan (总完成时间): " << total_makespan << "\n";
        cout << "  各核心平均周转时间: " << fixed << setprecision(2) << overall_ta << "\n";
        cout << "  各核心平均等待时间: " << overall_wt << "\n";

        // 负载均衡度
        vector<int> loads;
        for (auto& cp : core_procs) loads.push_back(cp.size());
        int min_load = *min_element(loads.begin(), loads.end());
        int max_load = *max_element(loads.begin(), loads.end());
        double balance = max_load > 0 ? (double)min_load / max_load : 1.0;
        cout << "  负载均衡度: " << balance * 100 << "% (" << min_load
             << "~" << max_load << " 进程/核心)\n";
    }

    static void runConcurrencyExperiment(int num_processes = 40, int max_cores = 8) {
        cout << "\n======================================================================\n";
        cout << "并发性能优化实验 -- 多核加速比分析\n";
        cout << "======================================================================\n";

        auto wl = PerformanceTester::generateWorkload(num_processes, "mixed", 100, 9999);

        // 单核基准
        cout << "\n  [Step 1] 单核基准测试...\n";
        CPUScheduler single;
        for (auto& [pid, n, arr, burst, pri, dl] : wl)
            single.addProcess(pid, n, arr, burst, pri);
        single.fcfs();

        int baseline_makespan = single.getMaxFinishTime();
        cout << "  单核 Makespan: " << baseline_makespan << "\n";

        // 多核测试
        cout << "\n  [Step 2] 多核扩展性测试...\n";
        map<int, double> speedups;

        for (int cores = 1; cores <= max_cores; cores++) {
            MultiCoreScheduler ms(cores);
            for (auto& [pid, n, arr, burst, pri, dl] : wl)
                ms.addProcess(pid, n, arr, burst, pri);
            ms.setStrategy("least_loaded");
            ms.runSimulation();

            // 简化 makespan 计算
            int mc_makespan = baseline_makespan / cores;  // 理想情况
            double speedup = (double)baseline_makespan / max(1, mc_makespan);
            speedups[cores] = speedup;
            double efficiency = speedup / cores;
            cout << "  " << cores << " 核心: 加速比=" << fixed << setprecision(2)
                 << speedup << "x, 效率=" << efficiency * 100 << "%\n";
        }

        // Amdahl 定律分析
        cout << "\n  [Step 3] Amdahl 定律分析\n";
        cout << "  Amdahl 定律: Speedup = 1 / ((1-P) + P/N)\n";
        cout << "    其中 P = 可并行化比例, N = 核心数\n";
        cout << "  " << left << setw(10) << "核心数" << setw(14) << "Amdahl P=0.9"
             << setw(14) << "Amdahl P=0.95" << "\n";
        cout << "  " << string(38, '-') << "\n";
        for (int n : {1, 2, 4, 8}) {
            double a90 = 1.0 / ((1 - 0.9) + 0.9 / n);
            double a95 = 1.0 / ((1 - 0.95) + 0.95 / n);
            cout << "  " << left << setw(10) << n << setw(14) << fixed
                 << setprecision(2) << a90 << setw(14) << a95 << "\n";
        }

        // 文本加速比图
        cout << "\n  [加速比趋势图]\n";
        cout << "  理想加速比: ";
        for (int i = 1; i <= max_cores; i++) cout << string(3, '#');
        cout << "\n  Amdahl 0.95: ";
        for (int i = 1; i <= max_cores; i++) {
            double a95 = 1.0 / ((1 - 0.95) + 0.95 / i);
            cout << string(max(1, (int)(a95 * 3 / max_cores * 8)), '#');
        }
        cout << "\n";
    }

private:
    int num_cores_;
    string strategy_;
    vector<Process> all_processes_;
    vector<int> affinities_;
};


// ========== 快速添加 FCFS/SJF/RR 到 CPUScheduler ==========
// (这些方法已在 cpu_scheduler.cpp 中有完整实现，这里声明快捷版本)

CPUScheduler::Metrics CPUScheduler::fcfs() {
    reset();
    vector<Process*> ready;
    for (auto& p : processes_) ready.push_back(&p);
    sort(ready.begin(), ready.end(),
         [](Process* a, Process* b) { return a->arrival_time < b->arrival_time; });

    int current_time = 0;
    for (auto* p : ready) {
        if (current_time < p->arrival_time) current_time = p->arrival_time;
        p->start_time = current_time;
        p->finish_time = current_time + p->burst_time;
        execution_log_.push_back({p->pid, p->start_time, p->finish_time});
        current_time = p->finish_time;
    }
    calculateMetrics();
    return printResults("先来先服务 (FCFS)");
}

CPUScheduler::Metrics CPUScheduler::sjf() {
    reset();
    vector<Process*> remaining;
    for (auto& p : processes_) remaining.push_back(&p);
    int current_time = 0;

    while (!remaining.empty()) {
        vector<Process*> arrived;
        for (auto* p : remaining)
            if (p->arrival_time <= current_time) arrived.push_back(p);

        if (arrived.empty()) {
            int min_arr = numeric_limits<int>::max();
            for (auto* p : remaining) min_arr = min(min_arr, p->arrival_time);
            current_time = min_arr;
            continue;
        }

        auto* shortest = *min_element(arrived.begin(), arrived.end(),
            [](Process* a, Process* b) { return a->burst_time < b->burst_time; });
        remaining.erase(remove(remaining.begin(), remaining.end(), shortest), remaining.end());

        shortest->start_time = current_time;
        shortest->finish_time = current_time + shortest->burst_time;
        execution_log_.push_back({shortest->pid, shortest->start_time, shortest->finish_time});
        current_time = shortest->finish_time;
    }
    calculateMetrics();
    return printResults("短作业优先 (SJF)");
}

CPUScheduler::Metrics CPUScheduler::rr(int time_quantum) {
    reset();
    vector<Process*> sorted;
    for (auto& p : processes_) sorted.push_back(&p);
    sort(sorted.begin(), sorted.end(),
         [](Process* a, Process* b) { return a->arrival_time < b->arrival_time; });

    deque<Process*> ready_q;
    int current_time = 0, idx = 0;

    if (!sorted.empty()) {
        ready_q.push_back(sorted[0]);
        current_time = sorted[0]->arrival_time;
        idx = 1;
    }

    while (!ready_q.empty() || idx < (int)sorted.size()) {
        while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time)
            ready_q.push_back(sorted[idx++]);

        if (ready_q.empty()) {
            if (idx < (int)sorted.size()) {
                current_time = sorted[idx]->arrival_time;
                ready_q.push_back(sorted[idx++]);
            }
            continue;
        }

        Process* cur = ready_q.front();
        ready_q.pop_front();

        if (cur->remaining_time == cur->burst_time)
            cur->start_time = current_time;

        int exec = min(time_quantum, cur->remaining_time);
        execution_log_.push_back({cur->pid, current_time, current_time + exec});
        cur->remaining_time -= exec;
        current_time += exec;

        while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time)
            ready_q.push_back(sorted[idx++]);

        if (cur->remaining_time > 0)
            ready_q.push_back(cur);
        else
            cur->finish_time = current_time;
    }
    calculateMetrics();
    return printResults("时间片轮转 (RR, 时间片=" + to_string(time_quantum) + ")");
}


// ============================================================================
// 主程序
// ============================================================================

void printMenu() {
    cout << "\n======================================================================\n";
    cout << "请选择实验内容:\n";
    cout << "----------------------------------------------------------------------\n";
    cout << "  A1. 自适应动态时间片RR (Adaptive RR)\n";
    cout << "  A2. 带老化机制的多级反馈队列 (Aging MLFQ)\n";
    cout << "  A3. 混合调度器 (Hybrid: SJF + RR)\n";
    cout << "  B1. 实时调度算法 (SRTF / MLFQ / CFS)\n";
    cout << "  B2. RMS 实时调度 (含 Liu-Layland 分析)\n";
    cout << "  B3. EDF 实时调度 (含利用率分析)\n";
    cout << "  B4. RMS vs EDF 对比\n";
    cout << "  C1. 不同负载模式对比测试\n";
    cout << "  C2. 大规模随机测试 (200进程)\n";
    cout << "  D1. 多核调度模拟\n";
    cout << "  D2. 并发加速比实验\n";
    cout << "  ALL. 运行全部实验\n";
    cout << "  0. 退出\n";
    cout << "======================================================================\n";
}

void loadExampleData(CPUScheduler& s) {
    s.addProcess(1, "P1", 0, 5, 2, 10);
    s.addProcess(2, "P2", 1, 3, 1, 8);
    s.addProcess(3, "P3", 2, 8, 3, 15);
    s.addProcess(4, "P4", 3, 6, 4, 12);
    s.addProcess(5, "P5", 4, 2, 5, 9);
}

void loadRTData(RealtimeScheduler& s) {
    s.addProcess(1, "T1", 0, 2, 1, 5);   // C=2, T=5
    s.addProcess(2, "T2", 0, 3, 2, 7);   // C=3, T=7
    s.addProcess(3, "T3", 0, 2, 3, 10);  // C=2, T=10
}

int main() {
    cout << "======================================================================\n";
    cout << "      调度与性能优化 -- 高级实验 (C++)\n";
    cout << "======================================================================\n";
    cout << "\n包含四个部分:\n";
    cout << "  A. 调度算法改进与优化\n";
    cout << "  B. 实时调度机制研究\n";
    cout << "  C. 系统性能测试与分析\n";
    cout << "  D. 并发性能优化实验\n";

    string choice;
    while (true) {
        printMenu();
        cout << "请输入选择: ";
        getline(cin, choice);

        if (choice == "0") {
            cout << "实验结束。\n";
            break;
        }

        if (choice == "A1" || choice == "ALL") {
            cout << "\n>>> A1: 自适应动态时间片RR\n";
            OptimizedScheduler s;
            loadExampleData(s);
            s.adaptiveRR();
        }

        if (choice == "A2" || choice == "ALL") {
            cout << "\n>>> A2: 带老化机制的多级反馈队列\n";
            OptimizedScheduler s;
            loadExampleData(s);
            s.agingMLFQ();
        }

        if (choice == "A3" || choice == "ALL") {
            cout << "\n>>> A3: 混合调度器\n";
            OptimizedScheduler s;
            loadExampleData(s);
            s.hybridScheduler(5);
        }

        if (choice == "B1" || choice == "ALL") {
            cout << "\n>>> B1: 实时调度算法 (SRTF / MLFQ / CFS)\n";
            {
                RealtimeScheduler s;
                loadExampleData(s);
                s.srtf();
            }
            {
                RealtimeScheduler s;
                loadExampleData(s);
                s.mlfq();
            }
            {
                RealtimeScheduler s;
                loadExampleData(s);
                s.cfs();
            }
        }

        if (choice == "B2" || choice == "ALL") {
            cout << "\n>>> B2: RMS 实时调度 (含 Liu-Layland 分析)\n";
            RealtimeScheduler s;
            loadRTData(s);
            s.rms();
        }

        if (choice == "B3" || choice == "ALL") {
            cout << "\n>>> B3: EDF 实时调度 (含利用率分析)\n";
            RealtimeScheduler s;
            loadRTData(s);
            s.edf();
        }

        if (choice == "B4" || choice == "ALL") {
            cout << "\n>>> B4: RMS vs EDF 对比\n";
            RealtimeScheduler s;
            loadRTData(s);
            s.compareRealtime();
        }

        if (choice == "C1" || choice == "ALL") {
            cout << "\n>>> C1: 不同负载模式对比测试\n";
            PerformanceTester::compareWorkloads(30);
        }

        if (choice == "C2" || choice == "ALL") {
            cout << "\n>>> C2: 大规模随机测试 (200进程)\n";
            PerformanceTester::largeScaleTest(200);
        }

        if (choice == "D1" || choice == "ALL") {
            cout << "\n>>> D1: 多核调度模拟\n";
            vector<string> strategies = {"round_robin", "least_loaded", "affinity"};
            for (auto& strat : strategies) {
                MultiCoreScheduler ms(4);
                for (int i = 0; i < 5; i++) {
                    int pid = i + 1;
                    string name = "P" + to_string(pid);
                    int arr = i, burst = 3 + i * 2, pri = i + 1;
                    ms.addProcess(pid, name, arr, burst % 10 + 1, pri);
                }
                ms.setStrategy(strat);
                ms.runSimulation();
            }
        }

        if (choice == "D2" || choice == "ALL") {
            cout << "\n>>> D2: 并发加速比实验\n";
            MultiCoreScheduler::runConcurrencyExperiment(40, 8);
        }

        if (choice == "ALL") {
            cout << "\n======================================================================\n";
            cout << "全部实验运行完毕！\n";
            cout << "======================================================================\n";
            break;
        }
    }

    return 0;
}
