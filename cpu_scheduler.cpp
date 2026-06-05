/**
  处理机调度模拟
 * 实现算法：FCFS、SJF、RR、优先级调度(非抢占+抢占)
 *
 * 编译: g++ -std=c++17 -O2 cpu_scheduler.cpp -o cpu_scheduler
 * 运行: ./cpu_scheduler
 */



#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ==================== 进程结构 ====================
struct Process {
    int pid;                // 进程ID
    string name;            // 进程名
    int arrival_time;       // 到达时间
    int burst_time;         // 服务时间
    int priority;           // 优先级（数值越小优先级越高）
    int deadline;           // 截止时间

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

    Process(int pid_, const string& name_, int arrival, int burst, int pri, int dl = 0)
        : pid(pid_), name(name_), arrival_time(arrival), burst_time(burst),
          priority(pri), deadline(dl), remaining_time(burst) {
        if (deadline == 0) deadline = arrival_time + burst_time;
    }
};

// ==================== CPU 调度器 ====================
class CPUScheduler {
public:
    void addProcess(int pid, const string& name, int arrival, int burst,
                    int priority = 0, int deadline = 0) {
        processes_.emplace_back(pid, name, arrival, burst, priority, deadline);
    }

    void reset() {
        execution_log_.clear();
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

    // 计算调度指标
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
    // 打印调度结果
    struct Metrics {
        double avg_turnaround, avg_waiting, avg_response_ratio;
        double deadline_miss_rate = 0;
        double cpu_utilization, throughput, avg_response_time;
    };

    Metrics printResults(const string& algo_name) {
        cout << "\n============================================================\n";
        cout << "调度算法: " << algo_name << "\n";
        cout << "============================================================\n";

        // 执行顺序
        cout << "\n进程执行顺序:\n";
        for (auto& [pid, start, end] : execution_log_) {
            auto it = find_if(processes_.begin(), processes_.end(),
                              [pid](const Process& p) { return p.pid == pid; });
            if (it != processes_.end())
                cout << "  [" << setw(3) << start << " - " << setw(3) << end
                     << "] 进程 " << it->name << "\n";
        }

        // 结果表格
        cout << "\n进程调度结果:\n";
        cout << string(80, '-') << "\n";
        cout << left << setw(8) << "进程" << setw(8) << "到达" << setw(8) << "服务"
             << setw(8) << "开始" << setw(8) << "完成" << setw(8) << "周转"
             << setw(8) << "等待" << setw(10) << "带权周转" << "\n";
        cout << string(80, '-') << "\n";

        // 按 pid 排序输出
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
        cout << "\n\nCPU利用率: " << setprecision(2) << m.cpu_utilization * 100 << "%";
        cout << "\n吞吐量: " << setprecision(4) << m.throughput << " 进程/时间单位";
        cout << "\n平均响应时间: " << m.avg_response_time;

        if (deadline_miss_rate_ >= 0) {
            cout << "\n\n截止时间错过率: " << setprecision(2)
                 << deadline_miss_rate_ * 100 << "%";
            if (!missed_deadlines_.empty()) {
                cout << "\n错过截止时间的进程:";
                for (auto* p : missed_deadlines_)
                    cout << "\n  - " << p->name << ": 截止时间 " << p->deadline
                         << ", 完成时间 " << p->finish_time;
            }
        }
        cout << "\n";

        m.deadline_miss_rate = deadline_miss_rate_;
        return m;
    }

    // ============ 调度算法 ============

    Metrics fcfs() {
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

    Metrics sjf() {
        reset();
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;

        while (!remaining.empty()) {
            vector<Process*> arrived;
            for (auto* p : remaining)
                if (p->arrival_time <= current_time) arrived.push_back(p);

            if (arrived.empty()) {
                int min_arrival = numeric_limits<int>::max();
                for (auto* p : remaining) min_arrival = min(min_arrival, p->arrival_time);
                current_time = min_arrival;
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

    Metrics rr(int time_quantum = 2) {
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
            while (idx < (int)sorted.size() && sorted[idx]->arrival_time <= current_time) {
                ready_q.push_back(sorted[idx++]);
            }
            if (ready_q.empty()) {
                if (idx < (int)sorted.size()) {
                    current_time = sorted[idx]->arrival_time;
                    ready_q.push_back(sorted[idx++]);
                }
                continue;
            }

            Process* cur = ready_q.front();
            ready_q.pop_front();

            if (cur->remaining_time == cur->burst_time) cur->start_time = current_time;

            int exec = min(time_quantum, cur->remaining_time);
            int end_time = current_time + exec;
            execution_log_.push_back({cur->pid, current_time, end_time});
            cur->remaining_time -= exec;
            current_time = end_time;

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

    Metrics priorityScheduling() {
        reset();
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;

        while (!remaining.empty()) {
            vector<Process*> arrived;
            for (auto* p : remaining)
                if (p->arrival_time <= current_time) arrived.push_back(p);

            if (arrived.empty()) {
                int min_arrival = numeric_limits<int>::max();
                for (auto* p : remaining) min_arrival = min(min_arrival, p->arrival_time);
                current_time = min_arrival;
                continue;
            }

            auto* hp = *min_element(arrived.begin(), arrived.end(),
                [](Process* a, Process* b) { return a->priority < b->priority; });

            remaining.erase(remove(remaining.begin(), remaining.end(), hp), remaining.end());
            hp->start_time = current_time;
            hp->finish_time = current_time + hp->burst_time;
            execution_log_.push_back({hp->pid, hp->start_time, hp->finish_time});
            current_time = hp->finish_time;
        }
        calculateMetrics();
        return printResults("优先级调度 (非抢占式)");
    }

    Metrics priorityPreemptive() {
        reset();
        vector<Process*> remaining;
        for (auto& p : processes_) remaining.push_back(&p);
        int current_time = 0;
        Process* current = nullptr;
        int segment_start = 0;  // 当前执行段的实际开始时间

        while (!remaining.empty() || current) {
            vector<Process*> arrived;
            for (auto* p : remaining)
                if (p->arrival_time <= current_time) arrived.push_back(p);

            if (!arrived.empty()) {
                auto* hp = *min_element(arrived.begin(), arrived.end(),
                    [](Process* a, Process* b) { return a->priority < b->priority; });

                if (current && hp->priority < current->priority) {
                    // 记录当前进程本段执行
                    execution_log_.push_back({current->pid, segment_start, current_time});
                    // 被抢占的进程放回队列
                    remaining.push_back(current);
                    // 切换到新进程（仅在首次运行时设置 start_time）
                    current = hp;
                    remaining.erase(remove(remaining.begin(), remaining.end(), hp), remaining.end());
                    if (current->remaining_time == current->burst_time)
                        current->start_time = current_time;
                    segment_start = current_time;
                } else if (!current) {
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
                    current = nullptr;
                }
            } else {
                if (!remaining.empty()) {
                    int min_arrival = numeric_limits<int>::max();
                    for (auto* p : remaining) min_arrival = min(min_arrival, p->arrival_time);
                    current_time = min_arrival;
                }
            }
        }
        calculateMetrics();
        return printResults("优先级调度 (抢占式)");
    }

    // 算法横向比较
    void compareAlgorithms(int time_quantum = 2) {
        cout << "\n============================================================\n";
        cout << "算法性能比较\n";
        cout << "============================================================\n";
        cout << left << setw(22) << "算法" << setw(15) << "平均周转时间"
             << setw(15) << "平均等待时间" << setw(15) << "平均带权周转" << "\n";
        cout << string(80, '-') << "\n";

        // 保存当前进程状态
        auto saved = saveProcesses();

        auto print_line = [](const string& name, const Metrics& m) {
            cout << left << setw(22) << name << setw(15) << fixed
                 << setprecision(2) << m.avg_turnaround
                 << setw(15) << m.avg_waiting
                 << setw(15) << m.avg_response_ratio << "\n";
        };

        auto m1 = fcfs();    restoreProcesses(saved); print_line("FCFS", m1);
        auto m2 = sjf();     restoreProcesses(saved); print_line("SJF", m2);
        auto m3 = rr(time_quantum); restoreProcesses(saved); print_line("RR", m3);
        auto m4 = priorityScheduling(); restoreProcesses(saved); print_line("Priority", m4);
        auto m5 = priorityPreemptive(); print_line("Priority(抢占)", m5);
    }

    // 文本甘特图
    void plotGanttChart() {
        cout << "\n============================================================\n";
        cout << "进程调度甘特图（文本版本）\n";
        cout << "============================================================\n";

        auto sorted = execution_log_;
        sort(sorted.begin(), sorted.end(),
             [](auto& a, auto& b) { return get<1>(a) < get<1>(b); });

        cout << "\n进程执行详情:\n";
        cout << string(60, '-') << "\n";
        cout << left << setw(8) << "进程" << setw(12) << "开始时间"
             << setw(12) << "结束时间" << setw(12) << "持续时间" << "\n";
        cout << string(60, '-') << "\n";

        for (auto& [pid, start, end] : sorted) {
            auto it = find_if(processes_.begin(), processes_.end(),
                              [pid](const Process& p) { return p.pid == pid; });
            if (it != processes_.end()) {
                cout << left << setw(8) << it->name << setw(12) << start
                     << setw(12) << end << setw(12) << (end - start) << "\n";
            }
        }
        cout << "============================================================\n";
    }

    void loadExampleData() {
        processes_.clear();
        addProcess(1, "P1", 0, 5, 2, 10);
        addProcess(2, "P2", 1, 3, 1, 8);
        addProcess(3, "P3", 2, 8, 3, 15);
        addProcess(4, "P4", 3, 6, 4, 12);
        addProcess(5, "P5", 4, 2, 5, 9);
        cout << "\n已加载示例数据:\n";
        cout << string(60, '-') << "\n";
        cout << left << setw(8) << "进程" << setw(12) << "到达时间"
             << setw(12) << "服务时间" << setw(8) << "优先级" << setw(8) << "截止时间" << "\n";
        cout << string(60, '-') << "\n";
        for (auto& p : processes_)
            cout << left << setw(8) << p.name << setw(12) << p.arrival_time
                 << setw(12) << p.burst_time << setw(8) << p.priority
                 << setw(8) << p.deadline << "\n";
    }

    void inputProcesses() {
        processes_.clear();
        cout << "\n==================================================\n";
        cout << "进程参数输入\n";
        cout << "==================================================\n";
        int n;
        cout << "请输入进程数量: ";
        cin >> n;
        cin.ignore();

        for (int i = 0; i < n; i++) {
            cout << "\n--- 进程 " << (i + 1) << " ---\n";
            string name;
            cout << "  进程名称: ";
            getline(cin, name);
            if (name.empty()) name = "P" + to_string(i + 1);

            int arrival, burst, priority, deadline;
            cout << "  到达时间: "; cin >> arrival;
            cout << "  服务时间: "; cin >> burst;
            cout << "  优先级 (数值越小优先级越高): "; cin >> priority;
            cout << "  截止时间 (0表示默认): "; cin >> deadline;
            cin.ignore();

            addProcess(i + 1, name, arrival, burst, priority, deadline);
        }
    }

private:
    vector<Process> processes_;
    vector<tuple<int, int, int>> execution_log_;  // (pid, start, end)
    double cpu_utilization_ = 0, throughput_ = 0, avg_response_time_ = 0;
    double deadline_miss_rate_ = -1;
    vector<Process*> missed_deadlines_;

    // 保存/恢复进程状态用于算法比较
    vector<Process> saveProcesses() const { return processes_; }
    void restoreProcesses(const vector<Process>& saved) {
        processes_ = saved;
        execution_log_.clear();
        missed_deadlines_.clear();
        deadline_miss_rate_ = -1;
    }
};

// ==================== 主程序 ====================
int main() {
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif
    cout << "============================================================\n";
    cout << "      操作系统课程设计 - 处理机调度模拟 (C++) -- 基础实验\n";
    cout << "============================================================\n";
    cout << "  实现算法: FCFS, SJF, RR, 优先级调度(非抢占+抢占)\n";

    CPUScheduler scheduler;

    // 加载示例数据
    scheduler.loadExampleData();

    cout << "\n" << string(50, '-');
    cout << "\n基础调度算法测试:\n";
    cout << string(50, '-') << "\n";

    cout << "\n1. 先来先服务 (FCFS):";
    scheduler.fcfs();

    cout << "\n2. 短作业优先 (SJF):";
    scheduler.sjf();

    cout << "\n3. 时间片轮转 (RR):";
    scheduler.rr(2);

    cout << "\n4. 优先级调度 (非抢占式):";
    scheduler.priorityScheduling();

    cout << "\n5. 优先级调度 (抢占式):";
    scheduler.priorityPreemptive();

    cout << "\n6. 算法性能比较:";
    scheduler.compareAlgorithms(2);

    cout << "\n7. 绘制甘特图（文本版本）:";
    scheduler.plotGanttChart();

    cout << "\n程序运行完成。\n";
    return 0;
}
