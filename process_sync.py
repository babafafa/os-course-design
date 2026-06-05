"""
进程同步与并发控制
实现：
  - 生产者-消费者问题
  - 读者-写者问题
  - 哲学家进餐问题
"""

import threading
import time
import random
from dataclasses import dataclass, field
from typing import List
from collections import deque

# matplotlib可选导入
try:
    import matplotlib.pyplot as plt
    plt.rcParams['font.sans-serif'] = ['SimHei', 'Microsoft YaHei', 'Arial Unicode MS']
    plt.rcParams['axes.unicode_minus'] = False
    MATPLOTLIB_AVAILABLE = True
except ImportError:
    MATPLOTLIB_AVAILABLE = False


# ==================== 生产者-消费者问题 ====================

class ProducerConsumer:
    """生产者-消费者问题模拟"""

    def __init__(self, buffer_size: int = 5):
        self.buffer_size = buffer_size
        self.buffer = deque(maxlen=buffer_size)
        self.mutex = threading.Lock()  # 互斥访问缓冲区
        self.not_full = threading.Semaphore(buffer_size)  # 缓冲区不满
        self.not_empty = threading.Semaphore(0)  # 缓冲区不空

        self.producer_count = 0
        self.consumer_count = 0
        self.log: List[str] = []
        self.running = True

    def producer(self, producer_id: int, items: int):
        """生产者线程"""
        for i in range(items):
            if not self.running:
                break

            item = f"P{producer_id}-Item{i+1}"

            # 等待缓冲区不满
            self.not_full.acquire()

            # 互斥访问缓冲区
            with self.mutex:
                self.buffer.append(item)
                self.producer_count += 1
                log_msg = f"[生产者{producer_id}] 生产: {item} | 缓冲区: {list(self.buffer)}"
                self.log.append(log_msg)
                print(log_msg)

            # 通知缓冲区不空
            self.not_empty.release()

            time.sleep(random.uniform(0.1, 0.5))

    def consumer(self, consumer_id: int, items: int):
        """消费者线程"""
        for i in range(items):
            if not self.running:
                break

            # 等待缓冲区不空
            self.not_empty.acquire()

            # 互斥访问缓冲区
            with self.mutex:
                item = self.buffer.popleft()
                self.consumer_count += 1
                log_msg = f"[消费者{consumer_id}] 消费: {item} | 缓冲区: {list(self.buffer)}"
                self.log.append(log_msg)
                print(log_msg)

            # 通知缓冲区不满
            self.not_full.release()

            time.sleep(random.uniform(0.1, 0.5))

    def run(self, num_producers: int = 2, num_consumers: int = 2, items_per_thread: int = 5):
        """运行生产者-消费者模拟"""
        print("\n" + "="*60)
        print("生产者-消费者问题模拟")
        print("="*60)
        print(f"缓冲区大小: {self.buffer_size}")
        print(f"生产者数量: {num_producers}")
        print(f"消费者数量: {num_consumers}")
        print(f"每个线程处理物品数: {items_per_thread}")
        print("-"*60)

        self.running = True
        self.buffer.clear()
        self.log = []
        self.producer_count = 0
        self.consumer_count = 0

        threads = []

        # 创建生产者线程
        for i in range(num_producers):
            t = threading.Thread(target=self.producer, args=(i+1, items_per_thread))
            threads.append(t)

        # 创建消费者线程
        for i in range(num_consumers):
            t = threading.Thread(target=self.consumer, args=(i+1, items_per_thread))
            threads.append(t)

        # 启动所有线程
        for t in threads:
            t.start()

        # 等待所有线程完成
        for t in threads:
            t.join()

        print("-"*60)
        print(f"模拟完成! 总生产: {self.producer_count}, 总消费: {self.consumer_count}")


# ==================== 读者-写者问题 ====================

class ReaderWriter:
    """读者-写者问题模拟"""

    def __init__(self):
        self.read_count = 0  # 当前读者数量
        self.read_count_lock = threading.Lock()  # 保护read_count
        self.resource_lock = threading.Lock()  # 保护共享资源
        self.shared_data = 0  # 共享数据

        self.reader_count = 0
        self.writer_count = 0
        self.log: List[str] = []
        self.running = True

    def reader(self, reader_id: int, reads: int):
        """读者线程"""
        for i in range(reads):
            if not self.running:
                break

            # 申请读
            with self.read_count_lock:
                self.read_count += 1
                if self.read_count == 1:
                    # 第一个读者锁定资源
                    self.resource_lock.acquire()

            # 读数据
            data = self.shared_data
            self.reader_count += 1
            log_msg = f"[读者{reader_id}] 读取数据: {data} | 当前读者数: {self.read_count}"
            self.log.append(log_msg)
            print(log_msg)

            time.sleep(random.uniform(0.05, 0.2))

            # 释放读
            with self.read_count_lock:
                self.read_count -= 1
                if self.read_count == 0:
                    # 最后一个读者释放资源
                    self.resource_lock.release()

            time.sleep(random.uniform(0.1, 0.3))

    def writer(self, writer_id: int, writes: int):
        """写者线程"""
        for i in range(writes):
            if not self.running:
                break

            # 申请写
            self.resource_lock.acquire()

            # 写数据
            self.shared_data += 1
            data = self.shared_data
            self.writer_count += 1
            log_msg = f"[写者{writer_id}] 写入数据: {data}"
            self.log.append(log_msg)
            print(log_msg)

            time.sleep(random.uniform(0.1, 0.3))

            # 释放写
            self.resource_lock.release()

            time.sleep(random.uniform(0.2, 0.5))

    def run(self, num_readers: int = 3, num_writers: int = 2, ops_per_thread: int = 3):
        """运行读者-写者模拟"""
        print("\n" + "="*60)
        print("读者-写者问题模拟")
        print("="*60)
        print(f"读者数量: {num_readers}")
        print(f"写者数量: {num_writers}")
        print(f"每个线程操作次数: {ops_per_thread}")
        print("-"*60)

        self.running = True
        self.read_count = 0
        self.shared_data = 0
        self.log = []
        self.reader_count = 0
        self.writer_count = 0

        threads = []

        # 创建读者线程
        for i in range(num_readers):
            t = threading.Thread(target=self.reader, args=(i+1, ops_per_thread))
            threads.append(t)

        # 创建写者线程
        for i in range(num_writers):
            t = threading.Thread(target=self.writer, args=(i+1, ops_per_thread))
            threads.append(t)

        # 随机启动顺序
        random.shuffle(threads)
        for t in threads:
            t.start()

        for t in threads:
            t.join()

        print("-"*60)
        print(f"模拟完成! 总读操作: {self.reader_count}, 总写操作: {self.writer_count}")


# ==================== 哲学家进餐问题 ====================

class DiningPhilosophers:
    """哲学家进餐问题模拟"""

    def __init__(self, num_philosophers: int = 5):
        self.num_philosophers = num_philosophers
        self.forks = [threading.Lock() for _ in range(num_philosophers)]
        self.waiter = threading.Lock()  # 服务员，防止死锁

        self.stats = [{'eat': 0, 'think': 0} for _ in range(num_philosophers)]
        self.log: List[str] = []
        self.running = True

    def philosopher(self, philosopher_id: int, meals: int):
        """哲学家线程

        防死锁方案：引入"服务员"互斥锁 waiter
        - 哲学家每次进餐前必须获得服务员许可
        - 服务员互斥锁确保哲学家们拿叉子的操作串行化
        - 彻底避免了循环等待条件，有效防止死锁
        """
        left_fork = philosopher_id
        right_fork = (philosopher_id + 1) % self.num_philosophers

        for i in range(meals):
            if not self.running:
                break

            # 思考
            self.stats[philosopher_id]['think'] += 1
            log_msg = f"[哲学家{philosopher_id + 1}] 思考中..."
            self.log.append(log_msg)
            print(log_msg)
            time.sleep(random.uniform(0.1, 0.4))

            # 拿叉子（通过服务员互斥锁避免死锁）
            # 服务员锁确保同一时刻只有一位哲学家在拿叉子
            with self.waiter:
                self.forks[left_fork].acquire()
                log_msg = f"[哲学家{philosopher_id + 1}] 拿起左边叉子({left_fork})"
                self.log.append(log_msg)
                print(log_msg)

                self.forks[right_fork].acquire()
                log_msg = f"[哲学家{philosopher_id + 1}] 拿起右边叉子({right_fork})"
                self.log.append(log_msg)
                print(log_msg)

            # 进餐
            self.stats[philosopher_id]['eat'] += 1
            log_msg = f"[哲学家{philosopher_id + 1}] 进餐中... (第{self.stats[philosopher_id]['eat']}次)"
            self.log.append(log_msg)
            print(log_msg)
            time.sleep(random.uniform(0.1, 0.3))

            # 放下叉子
            self.forks[left_fork].release()
            self.forks[right_fork].release()
            log_msg = f"[哲学家{philosopher_id + 1}] 放下叉子"
            self.log.append(log_msg)
            print(log_msg)

        log_msg = f"[哲学家{philosopher_id + 1}] 完成所有进餐!"
        self.log.append(log_msg)
        print(log_msg)

    def run(self, meals_per_philosopher: int = 3):
        """运行哲学家进餐模拟"""
        print("\n" + "="*60)
        print("哲学家进餐问题模拟")
        print("="*60)
        print(f"哲学家数量: {self.num_philosophers}")
        print(f"每位哲学家进餐次数: {meals_per_philosopher}")
        print("-"*60)

        self.running = True
        self.log = []
        self.stats = [{'eat': 0, 'think': 0} for _ in range(self.num_philosophers)]

        threads = []

        for i in range(self.num_philosophers):
            t = threading.Thread(target=self.philosopher, args=(i, meals_per_philosopher))
            threads.append(t)

        for t in threads:
            t.start()

        for t in threads:
            t.join()

        print("-"*60)
        print("进餐统计:")
        for i, stat in enumerate(self.stats):
            print(f"  哲学家{i+1}: 进餐{stat['eat']}次, 思考{stat['think']}次")

    def visualize(self):
        """可视化哲学家状态"""
        if not MATPLOTLIB_AVAILABLE:
            print("警告: matplotlib未正确安装，无法绘制示意图")
            return
        fig, ax = plt.subplots(figsize=(10, 8))

        # 绘制圆桌
        circle = plt.Circle((0, 0), 0.8, fill=False, color='brown', linewidth=3)
        ax.add_patch(circle)

        # 绘制哲学家和叉子
        n = self.num_philosophers
        for i in range(n):
            angle = 2 * 3.14159 * i / n - 3.14159 / 2
            x = 0.6 * __import__('math').cos(angle)
            y = 0.6 * __import__('math').sin(angle)

            # 哲学家
            philosopher_circle = plt.Circle((x, y), 0.15, color='#3498db', alpha=0.7)
            ax.add_patch(philosopher_circle)
            ax.text(x, y, f'P{i+1}', ha='center', va='center', fontsize=12, fontweight='bold')

            # 叉子（在哲学家之间）
            fork_angle = 2 * 3.14159 * (i + 0.5) / n - 3.14159 / 2
            fx = 0.75 * __import__('math').cos(fork_angle)
            fy = 0.75 * __import__('math').sin(fork_angle)
            fork_line = plt.Line2D([fx-0.05, fx+0.05], [fy-0.05, fy+0.05], color='gray', linewidth=3)
            ax.add_line(fork_line)
            ax.text(fx, fy-0.1, f'F{i}', ha='center', va='center', fontsize=8)

        ax.set_xlim(-1.2, 1.2)
        ax.set_ylim(-1.2, 1.2)
        ax.set_aspect('equal')
        ax.axis('off')
        ax.set_title('哲学家进餐问题示意图')

        plt.tight_layout()
        plt.savefig('dining_philosophers.png', dpi=150, bbox_inches='tight')
        print("\n哲学家进餐示意图已保存为 dining_philosophers.png")
        plt.show()


# ==================== 死锁演示 ====================

class DeadlockDemo:
    """死锁演示"""

    def __init__(self):
        self.lock_a = threading.Lock()
        self.lock_b = threading.Lock()
        self.log: List[str] = []

    def demo_deadlock(self):
        """演示真正的死锁（交叉顺序加锁）

        使用守护线程 + 超时检测来展示死锁，避免阻塞主程序。
        演示结束后重新创建锁对象以恢复干净状态。
        """
        print("\n" + "=" * 60)
        print("死锁演示（交叉顺序获取锁）")
        print("=" * 60)
        print("此演示会导致死锁，程序将等待3秒后自动恢复...\n")

        def thread1_deadlock():
            print("[线程1] 尝试获取锁A...")
            self.lock_a.acquire()
            print("[线程1] 获取锁A成功")
            time.sleep(0.1)
            print("[线程1] 尝试获取锁B...")
            self.lock_b.acquire()
            print("[线程1] 获取锁B成功，执行任务...")
            self.lock_b.release()
            self.lock_a.release()
            print("[线程1] 完成")

        def thread2_deadlock():
            print("[线程2] 尝试获取锁B...")
            self.lock_b.acquire()
            print("[线程2] 获取锁B成功")
            time.sleep(0.1)
            print("[线程2] 尝试获取锁A...")
            self.lock_a.acquire()
            print("[线程2] 获取锁A成功，执行任务...")
            self.lock_a.release()
            self.lock_b.release()
            print("[线程2] 完成")

        t1 = threading.Thread(target=thread1_deadlock, daemon=True)
        t2 = threading.Thread(target=thread2_deadlock, daemon=True)

        t1.start()
        t2.start()

        # 等待最多3秒
        t1.join(timeout=3)
        t2.join(timeout=3)

        if t1.is_alive() or t2.is_alive():
            print("\n[死锁检测] 线程仍在等待，死锁已发生！")
            print("原因: 线程1持有锁A等待锁B，线程2持有锁B等待锁A，形成循环等待。")
            print("四个必要条件全部满足：互斥、持有并等待、不可剥夺、循环等待。")
            # 重新创建锁对象，恢复干净状态（守护线程会被自动清理）
            self.lock_a = threading.Lock()
            self.lock_b = threading.Lock()
        else:
            print("\n未检测到死锁（两个线程恰好交错完成）。")

    def demo_no_deadlock(self):
        """无死锁版本（相同顺序获取锁）"""
        print("\n" + "="*60)
        print("无死锁演示（按相同顺序获取锁）")
        print("="*60)

        self.log = []

        def thread1_safe():
            print("[线程1] 尝试获取锁A...")
            with self.lock_a:
                print("[线程1] 获取锁A成功")
                time.sleep(0.1)
                print("[线程1] 尝试获取锁B...")
                with self.lock_b:
                    print("[线程1] 获取锁B成功，执行任务...")
            print("[线程1] 完成")

        def thread2_safe():
            print("[线程2] 尝试获取锁A...")
            with self.lock_a:
                print("[线程2] 获取锁A成功")
                time.sleep(0.1)
                print("[线程2] 尝试获取锁B...")
                with self.lock_b:
                    print("[线程2] 获取锁B成功，执行任务...")
            print("[线程2] 完成")

        t1 = threading.Thread(target=thread1_safe)
        t2 = threading.Thread(target=thread2_safe)

        t1.start()
        t2.start()

        t1.join()
        t2.join()

        print("两个线程都成功完成，无死锁!")


# ==================== 主程序 ====================

def producer_consumer_menu():
    """生产者-消费者菜单"""
    pc = ProducerConsumer(buffer_size=5)

    while True:
        print("\n" + "-"*40)
        print("生产者-消费者问题")
        print("  1. 使用默认配置运行")
        print("  2. 自定义配置运行")
        print("  3. 显示原理说明")
        print("  0. 返回")

        choice = input("\n请选择: ").strip()

        if choice == '0':
            break
        elif choice == '1':
            pc.run()
        elif choice == '2':
            buffer_size = int(input("缓冲区大小(默认5): ") or 5)
            producers = int(input("生产者数量(默认2): ") or 2)
            consumers = int(input("消费者数量(默认2): ") or 2)
            items = int(input("每个线程处理物品数(默认5): ") or 5)

            pc_new = ProducerConsumer(buffer_size=buffer_size)
            pc_new.run(producers, consumers, items)
        elif choice == '3':
            print("""
生产者-消费者问题原理说明
========================

问题描述：
- 生产者生产物品放入缓冲区
- 消费者从缓冲区取出物品消费
- 缓冲区大小有限

同步机制：
1. 互斥锁(mutex): 保护缓冲区互斥访问
2. 信号量not_full: 缓冲区满时阻塞生产者
3. 信号量not_empty: 缓冲区空时阻塞消费者

关键点：
- 生产者: P(not_full) -> P(mutex) -> 生产 -> V(mutex) -> V(not_empty)
- 消费者: P(not_empty) -> P(mutex) -> 消费 -> V(mutex) -> V(not_full)

防止问题：
- 缓冲区溢出（通过not_full信号量）
- 缓冲区下溢（通过not_empty信号量）
- 数据竞争（通过mutex互斥锁）
""")


def reader_writer_menu():
    """读者-写者菜单"""
    rw = ReaderWriter()

    while True:
        print("\n" + "-"*40)
        print("读者-写者问题")
        print("  1. 使用默认配置运行")
        print("  2. 自定义配置运行")
        print("  3. 显示原理说明")
        print("  0. 返回")

        choice = input("\n请选择: ").strip()

        if choice == '0':
            break
        elif choice == '1':
            rw.run()
        elif choice == '2':
            readers = int(input("读者数量(默认3): ") or 3)
            writers = int(input("写者数量(默认2): ") or 2)
            ops = int(input("每个线程操作次数(默认3): ") or 3)
            rw.run(readers, writers, ops)
        elif choice == '3':
            print("""
读者-写者问题原理说明
====================

问题描述：
- 多个读者可同时读取共享数据
- 写者必须独占访问共享数据
- 读写不能同时进行

同步机制：
1. read_count_lock: 保护读者计数器
2. resource_lock: 保护共享资源

读者逻辑：
- 第一个读者锁定资源
- 最后一个读者释放资源
- 中间读者直接访问

写者逻辑：
- 直接锁定资源
- 写入数据
- 释放资源

关键特性：
- 读读允许并行
- 读写必须互斥
- 写写必须互斥
- 可能导致写者饥饿
""")


def dining_philosophers_menu():
    """哲学家进餐菜单"""
    dp = DiningPhilosophers(num_philosophers=5)

    while True:
        print("\n" + "-"*40)
        print("哲学家进餐问题")
        print("  1. 使用默认配置运行")
        print("  2. 自定义配置运行")
        print("  3. 显示示意图")
        print("  4. 显示原理说明")
        print("  0. 返回")

        choice = input("\n请选择: ").strip()

        if choice == '0':
            break
        elif choice == '1':
            dp.run()
        elif choice == '2':
            n = int(input("哲学家数量(默认5): ") or 5)
            meals = int(input("每人进餐次数(默认3): ") or 3)
            dp_new = DiningPhilosophers(num_philosophers=n)
            dp_new.run(meals)
        elif choice == '3':
            dp.visualize()
        elif choice == '4':
            print("""
哲学家进餐问题原理说明
======================

问题描述：
- 5位哲学家围坐圆桌
- 每两位哲学家间有一把叉子
- 需要同时拿到左右叉子才能进餐

死锁风险：
- 每个人先拿左边叉子，等待右边叉子
- 形成循环等待 -> 死锁

解决方案（本程序采用）：
- 引入"服务员"(waiter锁)
- 哲学家拿叉子前先获取服务员许可
- 最多允许4人同时拿叉子（5人时有1人等待）

其他解决方案：
1. 限制并发进餐人数
2. 奇数号先拿左，偶数号先拿右
3. 只有同时拿到两把叉子才坐下
4. 按顺序编号，先拿小编号叉子
""")


def main():
    """主函数"""
    print("="*60)
    print("      操作系统课程设计 - 进程同步与并发控制")
    print("="*60)

    while True:
        print("\n请选择问题类型:")
        print("  1. 生产者-消费者问题")
        print("  2. 读者-写者问题")
        print("  3. 哲学家进餐问题")
        print("  4. 死锁演示")
        print("  0. 退出")

        choice = input("\n请输入选项: ").strip()

        if choice == '0':
            print("\n程序已退出。")
            break
        elif choice == '1':
            producer_consumer_menu()
        elif choice == '2':
            reader_writer_menu()
        elif choice == '3':
            dining_philosophers_menu()
        elif choice == '4':
            demo = DeadlockDemo()
            print("\n请选择:")
            print("  1. 演示死锁（交叉顺序加锁）")
            print("  2. 演示无死锁方案（统一锁顺序）")
            sub_choice = input("请选择 (1/2): ").strip()
            if sub_choice == '1':
                demo.demo_deadlock()
            else:
                demo.demo_no_deadlock()


if __name__ == "__main__":
    main()
