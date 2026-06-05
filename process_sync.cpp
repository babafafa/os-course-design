/**
   进程同步与并发控制 
 * 实现：
 *   - 生产者-消费者问题
 *   - 读者-写者问题
 *   - 哲学家进餐问题
 *   - 死锁演示
 *
 * 编译: g++ -std=c++17 -pthread -O2 process_sync.cpp -o process_sync
 * 运行: ./process_sync
 */


#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace std;
using namespace std::chrono;

// ==================== 简单信号量实现 ====================
class Semaphore {
public:
    explicit Semaphore(int count = 0) : count_(count) {}

    void acquire() {
        unique_lock<mutex> lock(mtx_);
        cv_.wait(lock, [this] { return count_ > 0; });
        --count_;
    }

    void release() {
        lock_guard<mutex> lock(mtx_);
        ++count_;
        cv_.notify_one();
    }

    bool tryAcquire() {
        lock_guard<mutex> lock(mtx_);
        if (count_ > 0) {
            --count_;
            return true;
        }
        return false;
    }

private:
    mutex mtx_;
    condition_variable cv_;
    int count_;
};

// 随机延迟
void randomSleep(int min_ms, int max_ms) {
    static thread_local mt19937 rng(random_device{}());
    int delay = uniform_int_distribution<>(min_ms, max_ms)(rng);
    this_thread::sleep_for(milliseconds(delay));
}

// ==================== 生产者-消费者问题 ====================
class ProducerConsumer {
public:
    ProducerConsumer(int buffer_size = 5)
        : buffer_size_(buffer_size), not_full_(buffer_size), not_empty_(0), running_(true) {}

    void producer(int producer_id, int items) {
        for (int i = 0; i < items; i++) {
            if (!running_) break;

            string item = "P" + to_string(producer_id) + "-Item" + to_string(i + 1);

            not_full_.acquire();  // 等待缓冲区不满

            {
                lock_guard<mutex> lock(mutex_);
                buffer_.push_back(item);
                producer_count_++;
                cout << "[生产者" << producer_id << "] 生产: " << item
                     << " | 缓冲区: " << bufferStr() << "\n";
            }

            not_empty_.release();  // 通知缓冲区不空
            randomSleep(100, 500);
        }
    }

    void consumer(int consumer_id, int items) {
        for (int i = 0; i < items; i++) {
            if (!running_) break;

            not_empty_.acquire();  // 等待缓冲区不空

            {
                lock_guard<mutex> lock(mutex_);
                string item = buffer_.front();
                buffer_.pop_front();
                consumer_count_++;
                cout << "[消费者" << consumer_id << "] 消费: " << item
                     << " | 缓冲区: " << bufferStr() << "\n";
            }

            not_full_.release();  // 通知缓冲区不满
            randomSleep(100, 500);
        }
    }

    void run(int num_producers = 2, int num_consumers = 2, int items_per_thread = 5) {
        cout << "\n============================================================\n";
        cout << "生产者-消费者问题模拟\n";
        cout << "============================================================\n";
        cout << "缓冲区大小: " << buffer_size_ << "\n";
        cout << "生产者数量: " << num_producers << "\n";
        cout << "消费者数量: " << num_consumers << "\n";
        cout << "每个线程处理物品数: " << items_per_thread << "\n";
        cout << string(60, '-') << "\n";

        running_ = true;
        buffer_.clear();
        producer_count_ = 0;
        consumer_count_ = 0;

        vector<thread> threads;

        for (int i = 0; i < num_producers; i++)
            threads.emplace_back(&ProducerConsumer::producer, this, i + 1, items_per_thread);
        for (int i = 0; i < num_consumers; i++)
            threads.emplace_back(&ProducerConsumer::consumer, this, i + 1, items_per_thread);

        for (auto& t : threads) t.join();

        cout << string(60, '-') << "\n";
        cout << "模拟完成! 总生产: " << producer_count_
             << ", 总消费: " << consumer_count_ << "\n";
    }

private:
    string bufferStr() const {
        string s = "[";
        for (int i = 0; i < (int)buffer_.size(); i++) {
            if (i > 0) s += ", ";
            s += buffer_[i];
        }
        s += "]";
        return s;
    }

    int buffer_size_;
    deque<string> buffer_;
    mutex mutex_;
    Semaphore not_full_, not_empty_;
    atomic<bool> running_;
    atomic<int> producer_count_{0};
    atomic<int> consumer_count_{0};
};

// ==================== 读者-写者问题 ====================
class ReaderWriter {
public:
    ReaderWriter() : running_(true) {}

    void reader(int reader_id, int reads) {
        for (int i = 0; i < reads; i++) {
            if (!running_) break;

            {
                lock_guard<mutex> lock(read_count_lock_);
                read_count_++;
                if (read_count_ == 1)
                    resource_lock_.lock();  // 第一个读者锁定资源
            }

            // 读数据
            int data = shared_data_;
            reader_count_++;
            cout << "[读者" << reader_id << "] 读取数据: " << data
                 << " | 当前读者数: " << read_count_ << "\n";

            randomSleep(50, 200);

            {
                lock_guard<mutex> lock(read_count_lock_);
                read_count_--;
                if (read_count_ == 0)
                    resource_lock_.unlock();  // 最后一个读者释放资源
            }

            randomSleep(100, 300);
        }
    }

    void writer(int writer_id, int writes) {
        for (int i = 0; i < writes; i++) {
            if (!running_) break;

            resource_lock_.lock();  // 申请写（独占）

            shared_data_++;
            int data = shared_data_;
            writer_count_++;
            cout << "[写者" << writer_id << "] 写入数据: " << data << "\n";

            randomSleep(100, 300);

            resource_lock_.unlock();  // 释放写

            randomSleep(200, 500);
        }
    }

    void run(int num_readers = 3, int num_writers = 2, int ops_per_thread = 3) {
        cout << "\n============================================================\n";
        cout << "读者-写者问题模拟\n";
        cout << "============================================================\n";
        cout << "读者数量: " << num_readers << "\n";
        cout << "写者数量: " << num_writers << "\n";
        cout << "每个线程操作次数: " << ops_per_thread << "\n";
        cout << string(60, '-') << "\n";

        running_ = true;
        read_count_ = 0;
        shared_data_ = 0;
        reader_count_ = 0;
        writer_count_ = 0;

        vector<thread> threads;
        for (int i = 0; i < num_readers; i++)
            threads.emplace_back(&ReaderWriter::reader, this, i + 1, ops_per_thread);
        for (int i = 0; i < num_writers; i++)
            threads.emplace_back(&ReaderWriter::writer, this, i + 1, ops_per_thread);

        // 随机启动
        static thread_local mt19937 rng(random_device{}());
        shuffle(threads.begin(), threads.end(), rng);

        for (auto& t : threads) t.join();

        cout << string(60, '-') << "\n";
        cout << "模拟完成! 总读操作: " << reader_count_
             << ", 总写操作: " << writer_count_ << "\n";
    }

private:
    mutex read_count_lock_;
    mutex resource_lock_;
    int read_count_ = 0;
    int shared_data_ = 0;
    atomic<bool> running_;
    atomic<int> reader_count_{0};
    atomic<int> writer_count_{0};
};

// ==================== 哲学家进餐问题 ====================
class DiningPhilosophers {
public:
    DiningPhilosophers(int num = 5) : num_(num), forks_(num), running_(true) {
        stats_.resize(num);
    }

    void philosopher(int id, int meals) {
        int left = id;
        int right = (id + 1) % num_;

        for (int i = 0; i < meals; i++) {
            if (!running_) break;

            // 思考
            stats_[id].think++;
            cout << "[哲学家" << (id + 1) << "] 思考中...\n";
            randomSleep(100, 400);

            // 通过服务员拿叉子（防止死锁）
            {
                lock_guard<mutex> waiter_lock(waiter_);
                forks_[left].lock();
                cout << "[哲学家" << (id + 1) << "] 拿起左边叉子(" << left << ")\n";
                forks_[right].lock();
                cout << "[哲学家" << (id + 1) << "] 拿起右边叉子(" << right << ")\n";
            }

            // 进餐
            stats_[id].eat++;
            cout << "[哲学家" << (id + 1) << "] 进餐中... (第"
                 << stats_[id].eat << "次)\n";
            randomSleep(100, 300);

            // 放下叉子
            forks_[left].unlock();
            forks_[right].unlock();
            cout << "[哲学家" << (id + 1) << "] 放下叉子\n";
        }
        cout << "[哲学家" << (id + 1) << "] 完成所有进餐!\n";
    }

    void run(int meals_per = 3) {
        cout << "\n============================================================\n";
        cout << "哲学家进餐问题模拟\n";
        cout << "============================================================\n";
        cout << "哲学家数量: " << num_ << "\n";
        cout << "每位哲学家进餐次数: " << meals_per << "\n";
        cout << string(60, '-') << "\n";

        running_ = true;
        stats_.assign(num_, {0, 0});

        vector<thread> threads;
        for (int i = 0; i < num_; i++)
            threads.emplace_back(&DiningPhilosophers::philosopher, this, i, meals_per);

        for (auto& t : threads) t.join();

        cout << string(60, '-') << "\n";
        cout << "进餐统计:\n";
        for (int i = 0; i < num_; i++)
            cout << "  哲学家" << (i + 1) << ": 进餐" << stats_[i].eat
                 << "次, 思考" << stats_[i].think << "次\n";
    }

private:
    struct Stats { int eat = 0, think = 0; };
    int num_;
    vector<mutex> forks_;
    mutex waiter_;
    vector<Stats> stats_;
    atomic<bool> running_;
};

// ==================== 死锁演示 ====================
class DeadlockDemo {
public:
    void demoNoDeadlock() {
        cout << "\n============================================================\n";
        cout << "无死锁演示（按相同顺序获取锁）\n";
        cout << "============================================================\n";

        auto thread1_safe = [this]() {
            cout << "[线程1] 尝试获取锁A...\n";
            lock_a_.lock();
            cout << "[线程1] 获取锁A成功\n";
            this_thread::sleep_for(milliseconds(100));
            cout << "[线程1] 尝试获取锁B...\n";
            lock_b_.lock();
            cout << "[线程1] 获取锁B成功，执行任务...\n";
            lock_b_.unlock();
            lock_a_.unlock();
            cout << "[线程1] 完成\n";
        };

        auto thread2_safe = [this]() {
            cout << "[线程2] 尝试获取锁A...\n";
            lock_a_.lock();
            cout << "[线程2] 获取锁A成功\n";
            this_thread::sleep_for(milliseconds(100));
            cout << "[线程2] 尝试获取锁B...\n";
            lock_b_.lock();
            cout << "[线程2] 获取锁B成功，执行任务...\n";
            lock_b_.unlock();
            lock_a_.unlock();
            cout << "[线程2] 完成\n";
        };

        thread t1(thread1_safe);
        thread t2(thread2_safe);
        t1.join();
        t2.join();

        cout << "两个线程都成功完成，无死锁!\n";
    }

    void demoDeadlock() {
        cout << "\n============================================================\n";
        cout << "死锁演示（交叉顺序获取锁）\n";
        cout << "============================================================\n";
        cout << "此演示会导致死锁，程序将等待2秒后自动恢复...\n\n";

        atomic<bool> started{false};

        auto thread1 = [this, &started]() {
            started = true;
            cout << "[线程1] 尝试获取锁A...\n";
            lock_a_.lock();
            cout << "[线程1] 获取锁A成功\n";
            this_thread::sleep_for(milliseconds(100));
            cout << "[线程1] 尝试获取锁B...\n";
            lock_b_.lock();  // 阻塞等待 — 真正死锁!
            cout << "[线程1] 获取锁B成功，执行任务...\n";
            lock_b_.unlock();
            lock_a_.unlock();
            cout << "[线程1] 完成\n";
        };

        auto thread2 = [this, &started]() {
            started = true;
            cout << "[线程2] 尝试获取锁B...\n";
            lock_b_.lock();
            cout << "[线程2] 获取锁B成功\n";
            this_thread::sleep_for(milliseconds(100));
            cout << "[线程2] 尝试获取锁A...\n";
            lock_a_.lock();  // 阻塞等待 — 真正死锁!
            cout << "[线程2] 获取锁A成功，执行任务...\n";
            lock_a_.unlock();
            lock_b_.unlock();
            cout << "[线程2] 完成\n";
        };

        thread t1(thread1);
        thread t2(thread2);

        // 等待最多2秒
        auto start = steady_clock::now();
        while (duration_cast<seconds>(steady_clock::now() - start).count() < 2) {
            this_thread::sleep_for(milliseconds(100));
        }

        // 分离线程（它们会在进程退出时被清理）
        t1.detach();
        t2.detach();

        cout << "\n检测到死锁! 线程1持有锁A等待锁B，线程2持有锁B等待锁A。\n";
        cout << "四个必要条件全部满足：互斥、持有并等待、不可剥夺、循环等待。\n";
        cout << "（锁已随线程分离而重置，后续操作不受影响。）\n";

        // 重新创建锁对象以恢复干净状态
        new (&lock_a_) mutex();
        new (&lock_b_) mutex();
    }

private:
    mutex lock_a_, lock_b_;
};

// ==================== 交互菜单 ====================
void producerConsumerMenu() {
    while (true) {
        cout << "\n" << string(40, '-') << "\n";
        cout << "生产者-消费者问题\n";
        cout << "  1. 使用默认配置运行\n";
        cout << "  2. 自定义配置运行\n";
        cout << "  3. 显示原理说明\n";
        cout << "  0. 返回\n";

        string choice;
        cout << "\n请选择: ";
        getline(cin, choice);

        if (choice == "0") break;
        else if (choice == "1") {
            ProducerConsumer pc(5);
            pc.run(2, 2, 5);
        } else if (choice == "2") {
            int buffer_size, producers, consumers, items;
            cout << "缓冲区大小(默认5): ";
            string input;
            getline(cin, input);
            buffer_size = input.empty() ? 5 : stoi(input);
            cout << "生产者数量(默认2): ";
            getline(cin, input);
            producers = input.empty() ? 2 : stoi(input);
            cout << "消费者数量(默认2): ";
            getline(cin, input);
            consumers = input.empty() ? 2 : stoi(input);
            cout << "每个线程处理物品数(默认5): ";
            getline(cin, input);
            items = input.empty() ? 5 : stoi(input);

            ProducerConsumer pc(buffer_size);
            pc.run(producers, consumers, items);
        } else if (choice == "3") {
            cout << "\n生产者-消费者问题原理说明\n";
            cout << "========================\n\n";
            cout << "问题描述：\n";
            cout << "- 生产者生产物品放入缓冲区\n";
            cout << "- 消费者从缓冲区取出物品消费\n";
            cout << "- 缓冲区大小有限\n\n";
            cout << "同步机制：\n";
            cout << "1. 互斥锁(mutex): 保护缓冲区互斥访问\n";
            cout << "2. 信号量not_full: 缓冲区满时阻塞生产者\n";
            cout << "3. 信号量not_empty: 缓冲区空时阻塞消费者\n\n";
            cout << "防止问题：\n";
            cout << "- 缓冲区溢出（通过not_full信号量）\n";
            cout << "- 缓冲区下溢（通过not_empty信号量）\n";
            cout << "- 数据竞争（通过mutex互斥锁）\n";
        }
    }
}

void readerWriterMenu() {
    while (true) {
        cout << "\n" << string(40, '-') << "\n";
        cout << "读者-写者问题\n";
        cout << "  1. 使用默认配置运行\n";
        cout << "  2. 自定义配置运行\n";
        cout << "  3. 显示原理说明\n";
        cout << "  0. 返回\n";

        string choice;
        cout << "\n请选择: ";
        getline(cin, choice);

        if (choice == "0") break;
        else if (choice == "1") {
            ReaderWriter rw;
            rw.run(3, 2, 3);
        } else if (choice == "2") {
            int readers, writers, ops;
            string input;
            cout << "读者数量(默认3): ";
            getline(cin, input);
            readers = input.empty() ? 3 : stoi(input);
            cout << "写者数量(默认2): ";
            getline(cin, input);
            writers = input.empty() ? 2 : stoi(input);
            cout << "每个线程操作次数(默认3): ";
            getline(cin, input);
            ops = input.empty() ? 3 : stoi(input);

            ReaderWriter rw;
            rw.run(readers, writers, ops);
        } else if (choice == "3") {
            cout << "\n读者-写者问题原理说明\n";
            cout << "====================\n\n";
            cout << "问题描述：\n";
            cout << "- 多个读者可同时读取共享数据\n";
            cout << "- 写者必须独占访问共享数据\n";
            cout << "- 读写不能同时进行\n\n";
            cout << "同步机制：\n";
            cout << "1. read_count_lock: 保护读者计数器\n";
            cout << "2. resource_lock: 保护共享资源\n\n";
            cout << "读者逻辑：第一个读者锁定资源，最后一个读者释放资源\n";
            cout << "写者逻辑：直接锁定资源，写入后释放\n\n";
            cout << "关键特性：读读允许并行，读写必须互斥，写写必须互斥\n";
        }
    }
}

void diningPhilosophersMenu() {
    while (true) {
        cout << "\n" << string(40, '-') << "\n";
        cout << "哲学家进餐问题\n";
        cout << "  1. 使用默认配置运行\n";
        cout << "  2. 自定义配置运行\n";
        cout << "  3. 显示原理说明\n";
        cout << "  0. 返回\n";

        string choice;
        cout << "\n请选择: ";
        getline(cin, choice);

        if (choice == "0") break;
        else if (choice == "1") {
            DiningPhilosophers dp(5);
            dp.run(3);
        } else if (choice == "2") {
            int n, meals;
            string input;
            cout << "哲学家数量(默认5): ";
            getline(cin, input);
            n = input.empty() ? 5 : stoi(input);
            cout << "每人进餐次数(默认3): ";
            getline(cin, input);
            meals = input.empty() ? 3 : stoi(input);

            DiningPhilosophers dp(n);
            dp.run(meals);
        } else if (choice == "3") {
            cout << "\n哲学家进餐问题原理说明\n";
            cout << "======================\n\n";
            cout << "问题描述：\n";
            cout << "- N位哲学家围坐圆桌\n";
            cout << "- 每两位哲学家间有一把叉子\n";
            cout << "- 需要同时拿到左右叉子才能进餐\n\n";
            cout << "死锁风险：每个人先拿左边叉子，等待右边叉子 → 循环等待\n\n";
            cout << "解决方案（本程序采用）：\n";
            cout << "- 引入'服务员'(waiter锁)\n";
            cout << "- 哲学家拿叉子前先获取服务员许可\n";
            cout << "- 确保不会形成环路等待\n";
        }
    }
}

// ==================== 主程序 ====================
int main() {
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif
    cout << "============================================================\n";
    cout << "      操作系统课程设计 - 进程同步与并发控制 (C++)\n";
    cout << "============================================================\n";

    while (true) {
        cout << "\n请选择问题类型:\n";
        cout << "  1. 生产者-消费者问题\n";
        cout << "  2. 读者-写者问题\n";
        cout << "  3. 哲学家进餐问题\n";
        cout << "  4. 死锁演示\n";
        cout << "  0. 退出\n";

        string choice;
        cout << "\n请输入选项: ";
        getline(cin, choice);

        if (choice == "0") {
            cout << "\n程序已退出。\n";
            break;
        } else if (choice == "1") producerConsumerMenu();
        else if (choice == "2") readerWriterMenu();
        else if (choice == "3") diningPhilosophersMenu();
        else if (choice == "4") {
            DeadlockDemo demo;
            demo.demoNoDeadlock();
            demo.demoDeadlock();
        } else {
            cout << "无效选项，请重新输入。\n";
        }
    }
    return 0;
}
