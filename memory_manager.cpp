/**
   内存管理模拟
 * 实现：
 *   动态分区管理：首次适应(FF)、最佳适应(BF)、最坏适应(WF)
 *   页面置换算法：FIFO、LRU、OPT
 *
 * 编译: g++ -std=c++17 -O2 memory_manager.cpp -o memory_manager
 * 运行: ./memory_manager
 */

#include <algorithm>
#include <climits>
#include <deque>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

// ==================== 动态分区管理 ====================

struct MemoryBlock {
    int start_address;
    int size;
    bool allocated;
    string process_name;

    int endAddress() const { return start_address + size; }
};

// 操作记录
struct HistoryRecord {
    string action;
    vector<tuple<int, int, bool, string>> state;
};

class DynamicPartitionManager {
public:
    DynamicPartitionManager(int total_size) : total_size_(total_size) {
        blocks_.push_back({0, total_size, false, ""});
    }

    void reset() {
        blocks_.clear();
        blocks_.push_back({0, total_size_, false, ""});
        history_.clear();
    }

    bool allocateFF(const string& name, int size) {
        for (int i = 0; i < (int)blocks_.size(); i++) {
            if (!blocks_[i].allocated && blocks_[i].size >= size) {
                doAllocate(i, name, size);
                record("FF分配: " + name + "(" + to_string(size) + "KB)");
                return true;
            }
        }
        record("FF分配失败: " + name + "(" + to_string(size) + "KB) - 无足够空闲分区");
        return false;
    }

    bool allocateBF(const string& name, int size) {
        int best_idx = -1;
        int best_size = INT_MAX;
        for (int i = 0; i < (int)blocks_.size(); i++) {
            if (!blocks_[i].allocated && blocks_[i].size >= size) {
                if (blocks_[i].size < best_size) {
                    best_size = blocks_[i].size;
                    best_idx = i;
                }
            }
        }
        if (best_idx != -1) {
            doAllocate(best_idx, name, size);
            record("BF分配: " + name + "(" + to_string(size) + "KB)");
            return true;
        }
        record("BF分配失败: " + name + "(" + to_string(size) + "KB) - 无足够空闲分区");
        return false;
    }

    bool allocateWF(const string& name, int size) {
        int worst_idx = -1;
        int worst_size = 0;
        for (int i = 0; i < (int)blocks_.size(); i++) {
            if (!blocks_[i].allocated && blocks_[i].size >= size) {
                if (blocks_[i].size > worst_size) {
                    worst_size = blocks_[i].size;
                    worst_idx = i;
                }
            }
        }
        if (worst_idx != -1) {
            doAllocate(worst_idx, name, size);
            record("WF分配: " + name + "(" + to_string(size) + "KB)");
            return true;
        }
        record("WF分配失败: " + name + "(" + to_string(size) + "KB) - 无足够空闲分区");
        return false;
    }

    bool deallocate(const string& name) {
        bool found = false;
        for (auto& block : blocks_) {
            if (block.allocated && block.process_name == name) {
                block.allocated = false;
                block.process_name = "";
                found = true;
                record("释放: " + name);
                break;
            }
        }
        if (found) {
            mergeFreeBlocks();
            return true;
        }
        record("释放失败: " + name + " - 进程不存在");
        return false;
    }

    void printState() const {
        cout << "\n当前内存状态:\n";
        cout << string(60, '-') << "\n";
        cout << left << setw(12) << "起始地址" << setw(12) << "大小(KB)"
             << setw(12) << "状态" << setw(12) << "进程" << "\n";
        cout << string(60, '-') << "\n";

        for (auto& b : blocks_) {
            cout << left << setw(12) << b.start_address
                 << setw(12) << b.size
                 << setw(12) << (b.allocated ? "已分配" : "空闲")
                 << setw(12) << (b.allocated ? b.process_name : "-") << "\n";
        }

        int free_mem = 0, used_mem = 0, free_frags = 0;
        for (auto& b : blocks_) {
            if (b.allocated) used_mem += b.size;
            else { free_mem += b.size; free_frags++; }
        }
        cout << string(60, '-') << "\n";
        cout << "总内存: " << total_size_ << "KB | 已用: " << used_mem
             << "KB | 空闲: " << free_mem << "KB\n";
        cout << "碎片数: " << free_frags << "\n";
    }

    void printHistory() const {
        cout << "\n操作历史:\n";
        cout << string(60, '=') << "\n";
        for (int i = 0; i < (int)history_.size(); i++) {
            cout << "\n步骤 " << (i + 1) << ": " << history_[i].action << "\n";
            cout << left << setw(8) << "起始" << setw(8) << "大小"
                 << setw(8) << "状态" << setw(8) << "进程" << "\n";
            cout << string(40, '-') << "\n";
            for (auto& [start, sz, alloc, name] : history_[i].state) {
                cout << left << setw(8) << start << setw(8) << sz
                     << setw(8) << (alloc ? "已分配" : "空闲")
                     << setw(8) << (name.empty() ? "-" : name) << "\n";
            }
        }
    }

    const vector<MemoryBlock>& getBlocks() const { return blocks_; }
    int getTotalSize() const { return total_size_; }

private:
    void doAllocate(int index, const string& name, int size) {
        auto& block = blocks_[index];
        if (block.size == size) {
            block.allocated = true;
            block.process_name = name;
        } else {
            MemoryBlock allocated{block.start_address, size, true, name};
            MemoryBlock remaining{block.start_address + size, block.size - size, false, ""};
            blocks_.insert(blocks_.begin() + index, allocated);
            blocks_[index + 1] = remaining;
        }
    }

    void mergeFreeBlocks() {
        for (int i = 0; i < (int)blocks_.size() - 1; ) {
            if (!blocks_[i].allocated && !blocks_[i + 1].allocated) {
                blocks_[i].size += blocks_[i + 1].size;
                blocks_.erase(blocks_.begin() + i + 1);
            } else {
                i++;
            }
        }
    }

    void record(const string& action) {
        HistoryRecord rec;
        rec.action = action;
        for (auto& b : blocks_)
            rec.state.push_back({b.start_address, b.size, b.allocated, b.process_name});
        history_.push_back(rec);
    }

    int total_size_;
    vector<MemoryBlock> blocks_;
    vector<HistoryRecord> history_;
};

// ==================== 页面置换算法 ====================

struct PageInfo {
    int page_number;
    int frame_number = -1;
    bool valid = false;
    int last_access_time = 0;
};

class PageReplacementSimulator {
public:
    PageReplacementSimulator(int frame_count) : frame_count_(frame_count) {
        frames_.resize(frame_count, -1);
    }

    void setSequence(const vector<int>& seq) { access_sequence_ = seq; }
    const vector<int>& getSequence() const { return access_sequence_; }

    void reset() {
        frames_.assign(frame_count_, -1);
        page_table_.clear();
        page_fault_count_ = 0;
        access_count_ = 0;
        replacement_log_.clear();
    }

    struct Stats {
        string algorithm;
        int access_count;
        int page_faults;
        double fault_rate;
    };

    Stats fifo() {
        reset();
        deque<int> queue;

        cout << "\n============================================================\n";
        cout << "FIFO 页面置换算法\n";
        cout << "============================================================\n";
        cout << "\n页面访问序列: ";
        for (int p : access_sequence_) cout << p << " ";
        cout << "\n物理块数量: " << frame_count_ << "\n\n";

        for (int i = 0; i < (int)access_sequence_.size(); i++) {
            int page = access_sequence_[i];
            access_count_++;

            if (page_table_.find(page) == page_table_.end())
                page_table_[page] = {page, -1, false, 0};

            auto& entry = page_table_[page];

            if (entry.valid) {
                replacement_log_.push_back("访问" + to_string(page) + ": 命中");
                cout << "访问 " << page << ": 命中    | 内存: " << framesStr() << "\n";
            } else {
                page_fault_count_++;
                if (hasFreeFrame()) {
                    int frame = findFreeFrame();
                    frames_[frame] = page;
                    queue.push_back(page);
                    entry.frame_number = frame;
                    entry.valid = true;
                    replacement_log_.push_back("访问" + to_string(page) + ": 缺页，装入帧" + to_string(frame));
                    cout << "访问 " << page << ": 缺页    | 装入帧" << frame
                         << " | 内存: " << framesStr() << "\n";
                } else {
                    int victim = queue.front();
                    queue.pop_front();
                    int frame = page_table_[victim].frame_number;
                    page_table_[victim].valid = false;
                    page_table_[victim].frame_number = -1;

                    frames_[frame] = page;
                    queue.push_back(page);
                    entry.frame_number = frame;
                    entry.valid = true;
                    replacement_log_.push_back("访问" + to_string(page) + ": 缺页，置换" + to_string(victim));
                    cout << "访问 " << page << ": 缺页    | 置换" << victim
                         << "  | 内存: " << framesStr() << "\n";
                }
            }
        }
        return getStats("FIFO");
    }

    Stats lru() {
        reset();
        unordered_map<int, int> access_time;

        cout << "\n============================================================\n";
        cout << "LRU 页面置换算法\n";
        cout << "============================================================\n";
        cout << "\n页面访问序列: ";
        for (int p : access_sequence_) cout << p << " ";
        cout << "\n物理块数量: " << frame_count_ << "\n\n";

        for (int i = 0; i < (int)access_sequence_.size(); i++) {
            int page = access_sequence_[i];
            access_count_++;
            access_time[page] = i;

            if (page_table_.find(page) == page_table_.end())
                page_table_[page] = {page, -1, false, 0};

            auto& entry = page_table_[page];

            if (entry.valid) {
                replacement_log_.push_back("访问" + to_string(page) + ": 命中");
                cout << "访问 " << page << ": 命中    | 内存: " << framesStr() << "\n";
            } else {
                page_fault_count_++;
                if (hasFreeFrame()) {
                    int frame = findFreeFrame();
                    frames_[frame] = page;
                    entry.frame_number = frame;
                    entry.valid = true;
                    replacement_log_.push_back("访问" + to_string(page) + ": 缺页，装入帧" + to_string(frame));
                    cout << "访问 " << page << ": 缺页    | 装入帧" << frame
                         << " | 内存: " << framesStr() << "\n";
                } else {
                    // 找 LRU 页面
                    int lru_page = -1, lru_time = INT_MAX;
                    for (int p : frames_) {
                        if (p != -1 && access_time[p] < lru_time) {
                            lru_time = access_time[p];
                            lru_page = p;
                        }
                    }
                    int frame = page_table_[lru_page].frame_number;
                    page_table_[lru_page].valid = false;
                    page_table_[lru_page].frame_number = -1;

                    frames_[frame] = page;
                    entry.frame_number = frame;
                    entry.valid = true;
                    replacement_log_.push_back("访问" + to_string(page) + ": 缺页，置换" + to_string(lru_page));
                    cout << "访问 " << page << ": 缺页    | 置换" << lru_page
                         << "  | 内存: " << framesStr() << "\n";
                }
            }
        }
        return getStats("LRU");
    }

    Stats opt() {
        reset();

        cout << "\n============================================================\n";
        cout << "OPT 最优页面置换算法\n";
        cout << "============================================================\n";
        cout << "\n页面访问序列: ";
        for (int p : access_sequence_) cout << p << " ";
        cout << "\n物理块数量: " << frame_count_ << "\n\n";

        for (int i = 0; i < (int)access_sequence_.size(); i++) {
            int page = access_sequence_[i];
            access_count_++;

            if (page_table_.find(page) == page_table_.end())
                page_table_[page] = {page, -1, false, 0};

            auto& entry = page_table_[page];

            if (entry.valid) {
                replacement_log_.push_back("访问" + to_string(page) + ": 命中");
                cout << "访问 " << page << ": 命中    | 内存: " << framesStr() << "\n";
            } else {
                page_fault_count_++;
                if (hasFreeFrame()) {
                    int frame = findFreeFrame();
                    frames_[frame] = page;
                    entry.frame_number = frame;
                    entry.valid = true;
                    replacement_log_.push_back("访问" + to_string(page) + ": 缺页，装入帧" + to_string(frame));
                    cout << "访问 " << page << ": 缺页    | 装入帧" << frame
                         << " | 内存: " << framesStr() << "\n";
                } else {
                    // 找未来最远使用的页面
                    int farthest_page = -1, farthest_dist = -1;
                    for (int p : frames_) {
                        if (p == -1) continue;
                        // 查找未来位置
                        int next_use = INT_MAX;
                        for (int j = i + 1; j < (int)access_sequence_.size(); j++) {
                            if (access_sequence_[j] == p) {
                                next_use = j;
                                break;
                            }
                        }
                        int dist = (next_use == INT_MAX) ? INT_MAX : next_use - i;
                        if (dist > farthest_dist) {
                            farthest_dist = dist;
                            farthest_page = p;
                        }
                    }
                    int frame = page_table_[farthest_page].frame_number;
                    page_table_[farthest_page].valid = false;
                    page_table_[farthest_page].frame_number = -1;

                    frames_[frame] = page;
                    entry.frame_number = frame;
                    entry.valid = true;
                    replacement_log_.push_back("访问" + to_string(page) + ": 缺页，置换" + to_string(farthest_page));
                    cout << "访问 " << page << ": 缺页    | 置换" << farthest_page
                         << "  | 内存: " << framesStr() << "\n";
                }
            }
        }
        return getStats("OPT");
    }

    void compareAlgorithms() {
        cout << "\n============================================================\n";
        cout << "页面置换算法性能比较\n";
        cout << "============================================================\n";

        auto r1 = fifo();
        auto r2 = lru();
        auto r3 = opt();

        cout << "\n============================================================\n";
        cout << "算法性能对比\n";
        cout << "============================================================\n";
        cout << left << setw(10) << "算法" << setw(12) << "缺页次数"
             << setw(12) << "缺页率" << setw(12) << "命中率" << "\n";
        cout << string(50, '-') << "\n";

        auto printStat = [](const Stats& s) {
            cout << left << setw(10) << s.algorithm
                 << setw(12) << s.page_faults
                 << fixed << setprecision(2) << s.fault_rate << "%" << "      "
                 << (100.0 - s.fault_rate) << "%\n";
        };
        printStat(r1);
        printStat(r2);
        printStat(r3);
    }

private:
    string framesStr() const {
        string s = "[";
        for (int i = 0; i < frame_count_; i++) {
            if (i > 0) s += ", ";
            s += (frames_[i] == -1) ? "-" : to_string(frames_[i]);
        }
        s += "]";
        return s;
    }

    bool hasFreeFrame() const {
        return find(frames_.begin(), frames_.end(), -1) != frames_.end();
    }

    int findFreeFrame() const {
        for (int i = 0; i < frame_count_; i++)
            if (frames_[i] == -1) return i;
        return -1;
    }

    Stats getStats(const string& algo) {
        double fault_rate = access_count_ > 0 ?
            (double)page_fault_count_ / access_count_ * 100 : 0;

        cout << "\n" << string(40, '-') << "\n";
        cout << "算法: " << algo << "\n";
        cout << "总访问次数: " << access_count_ << "\n";
        cout << "缺页次数: " << page_fault_count_ << "\n";
        cout << "缺页率: " << fixed << setprecision(2) << fault_rate << "%\n";
        cout << "命中率: " << (100 - fault_rate) << "%\n";

        return {algo, access_count_, page_fault_count_, fault_rate};
    }

    int frame_count_;
    vector<int> frames_;
    unordered_map<int, PageInfo> page_table_;
    vector<int> access_sequence_;
    int page_fault_count_ = 0;
    int access_count_ = 0;
    vector<string> replacement_log_;
};

// ==================== 比较分区算法 ====================
void comparePartitionAlgorithms() {
    cout << "\n============================================================\n";
    cout << "三种分区分配算法比较\n";
    cout << "============================================================\n";

    // 测试序列: (name, size); size = -1 表示释放
    vector<pair<string, int>> test_seq = {
        {"A", 130}, {"B", 60}, {"C", 100},
        {"D", 200}, {"A", -1},
        {"E", 140}, {"B", -1},
        {"F", 80}, {"G", 50}
    };

    const int total_memory = 640;

    vector<pair<string, function<bool(DynamicPartitionManager&, const string&, int)>>> algos = {
        {"首次适应(FF)", [](DynamicPartitionManager& m, const string& n, int s) { return m.allocateFF(n, s); }},
        {"最佳适应(BF)", [](DynamicPartitionManager& m, const string& n, int s) { return m.allocateBF(n, s); }},
        {"最坏适应(WF)", [](DynamicPartitionManager& m, const string& n, int s) { return m.allocateWF(n, s); }},
    };

    for (auto& [name, alloc_fn] : algos) {
        cout << "\n--- " << name << " ---\n";
        DynamicPartitionManager mgr(total_memory);

        for (auto& [proc, size] : test_seq) {
            if (size >= 0) alloc_fn(mgr, proc, size);
            else mgr.deallocate(proc);
        }
        mgr.printState();

        auto& blocks = mgr.getBlocks();
        vector<int> free_sizes;
        for (auto& b : blocks)
            if (!b.allocated) free_sizes.push_back(b.size);
        cout << "外部碎片数: " << free_sizes.size() << "\n";
        if (!free_sizes.empty())
            cout << "最大空闲块: " << *max_element(free_sizes.begin(), free_sizes.end()) << "KB\n";
    }
}

// ==================== 交互菜单 ====================

void dynamicPartitionMenu() {
    cout << "\n============================================================\n";
    cout << "动态分区管理模拟\n";
    cout << "============================================================\n";

    int size;
    cout << "\n请输入内存总大小(KB): ";
    cin >> size;
    cin.ignore();

    DynamicPartitionManager mgr(size);

    while (true) {
        cout << "\n" << string(40, '-') << "\n";
        cout << "动态分区管理菜单\n";
        cout << "  1. 首次适应(FF)分配\n";
        cout << "  2. 最佳适应(BF)分配\n";
        cout << "  3. 最坏适应(WF)分配\n";
        cout << "  4. 释放内存\n";
        cout << "  5. 显示内存状态\n";
        cout << "  6. 显示操作历史\n";
        cout << "  7. 比较三种分配算法\n";
        cout << "  0. 返回主菜单\n";

        string choice;
        cout << "\n请选择: ";
        getline(cin, choice);

        if (choice == "0") break;
        else if (choice == "1" || choice == "2" || choice == "3") {
            string name;
            int sz;
            cout << "进程名称: ";
            getline(cin, name);
            cout << "请求大小(KB): ";
            cin >> sz;
            cin.ignore();

            bool ok = false;
            if (choice == "1") ok = mgr.allocateFF(name, sz);
            else if (choice == "2") ok = mgr.allocateBF(name, sz);
            else ok = mgr.allocateWF(name, sz);
            cout << (ok ? "分配成功!" : "分配失败!") << "\n";
            mgr.printState();
        } else if (choice == "4") {
            string name;
            cout << "要释放的进程名称: ";
            getline(cin, name);
            cout << (mgr.deallocate(name) ? "释放成功!" : "释放失败!") << "\n";
            mgr.printState();
        } else if (choice == "5") mgr.printState();
        else if (choice == "6") mgr.printHistory();
        else if (choice == "7") comparePartitionAlgorithms();
        else cout << "无效选项!\n";
    }
}

void pageReplacementMenu() {
    cout << "\n============================================================\n";
    cout << "页面置换算法模拟\n";
    cout << "============================================================\n";

    int frame_count;
    cout << "\n请输入物理块数量: ";
    cin >> frame_count;
    cin.ignore();

    PageReplacementSimulator sim(frame_count);

    while (true) {
        cout << "\n" << string(40, '-') << "\n";
        cout << "页面置换算法菜单\n";
        cout << "  1. 输入页面访问序列\n";
        cout << "  2. 使用示例序列\n";
        cout << "  3. FIFO算法\n";
        cout << "  4. LRU算法\n";
        cout << "  5. OPT算法\n";
        cout << "  6. 比较所有算法\n";
        cout << "  0. 返回主菜单\n";

        string choice;
        cout << "\n请选择: ";
        getline(cin, choice);

        if (choice == "0") break;
        else if (choice == "1") {
            cout << "请输入页面访问序列(用空格分隔): ";
            string line;
            getline(cin, line);
            stringstream ss(line);
            vector<int> seq;
            int val;
            while (ss >> val) seq.push_back(val);
            sim.setSequence(seq);
            cout << "已设置序列: [";
            for (int i = 0; i < (int)seq.size(); i++) {
                if (i > 0) cout << ", ";
                cout << seq[i];
            }
            cout << "]\n";
        } else if (choice == "2") {
            vector<int> example = {7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1};
            sim.setSequence(example);
            cout << "已加载示例序列: [";
            for (int i = 0; i < (int)example.size(); i++) {
                if (i > 0) cout << ", ";
                cout << example[i];
            }
            cout << "]\n";
        } else if (choice == "3") sim.fifo();
        else if (choice == "4") sim.lru();
        else if (choice == "5") sim.opt();
        else if (choice == "6") sim.compareAlgorithms();
        else cout << "无效选项!\n";
    }
}

// ==================== 主程序 ====================
int main() {
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif
    cout << "============================================================\n";
    cout << "      操作系统课程设计 - 内存管理模拟 (C++)\n";
    cout << "============================================================\n";

    while (true) {
        cout << "\n请选择模块:\n";
        cout << "  1. 动态分区管理 (FF/BF/WF)\n";
        cout << "  2. 页面置换算法 (FIFO/LRU/OPT)\n";
        cout << "  0. 退出\n";

        string choice;
        cout << "\n请输入选项: ";
        getline(cin, choice);

        if (choice == "0") {
            cout << "\n程序已退出。\n";
            break;
        } else if (choice == "1") dynamicPartitionMenu();
        else if (choice == "2") pageReplacementMenu();
        else cout << "无效选项，请重新输入。\n";
    }
    return 0;
}
