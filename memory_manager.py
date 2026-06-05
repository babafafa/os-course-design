"""
内存管理模拟
实现：
  动态分区管理：首次适应(FF)、最佳适应(BF)、最坏适应(WF)
  页面置换算法：FIFO、LRU、OPT
"""

from dataclasses import dataclass, field
from typing import List, Optional, Tuple
from collections import deque

# matplotlib可选导入
try:
    import matplotlib.pyplot as plt
    import matplotlib.patches as mpatches
    plt.rcParams['font.sans-serif'] = ['SimHei', 'Microsoft YaHei', 'Arial Unicode MS']
    plt.rcParams['axes.unicode_minus'] = False
    MATPLOTLIB_AVAILABLE = True
except ImportError:
    MATPLOTLIB_AVAILABLE = False


# ==================== 动态分区管理 ====================

@dataclass
class MemoryBlock:
    """内存分区块"""
    start_address: int      # 起始地址
    size: int               # 大小
    allocated: bool = False # 是否已分配
    process_name: str = ""  # 占用进程名

    @property
    def end_address(self) -> int:
        return self.start_address + self.size


class DynamicPartitionManager:
    """动态分区管理器"""

    def __init__(self, total_size: int):
        self.total_size = total_size
        self.blocks: List[MemoryBlock] = [
            MemoryBlock(start_address=0, size=total_size, allocated=False)
        ]
        self.allocation_history: List[dict] = []

    def reset(self):
        """重置内存状态"""
        self.blocks = [
            MemoryBlock(start_address=0, size=self.total_size, allocated=False)
        ]
        self.allocation_history = []

    def allocate_ff(self, process_name: str, size: int) -> bool:
        """首次适应算法 (First Fit)"""
        for i, block in enumerate(self.blocks):
            if not block.allocated and block.size >= size:
                self._allocate_block(i, process_name, size)
                self._record_history(f"FF分配: {process_name}({size}KB)")
                return True
        self._record_history(f"FF分配失败: {process_name}({size}KB) - 无足够空闲分区")
        return False

    def allocate_bf(self, process_name: str, size: int) -> bool:
        """最佳适应算法 (Best Fit) - 找最小能满足的空闲分区"""
        best_index = -1
        best_size = float('inf')

        for i, block in enumerate(self.blocks):
            if not block.allocated and block.size >= size:
                if block.size < best_size:
                    best_size = block.size
                    best_index = i

        if best_index != -1:
            self._allocate_block(best_index, process_name, size)
            self._record_history(f"BF分配: {process_name}({size}KB)")
            return True

        self._record_history(f"BF分配失败: {process_name}({size}KB) - 无足够空闲分区")
        return False

    def allocate_wf(self, process_name: str, size: int) -> bool:
        """最坏适应算法 (Worst Fit) - 找最大空闲分区"""
        worst_index = -1
        worst_size = 0

        for i, block in enumerate(self.blocks):
            if not block.allocated and block.size >= size:
                if block.size > worst_size:
                    worst_size = block.size
                    worst_index = i

        if worst_index != -1:
            self._allocate_block(worst_index, process_name, size)
            self._record_history(f"WF分配: {process_name}({size}KB)")
            return True

        self._record_history(f"WF分配失败: {process_name}({size}KB) - 无足够空闲分区")
        return False

    def _allocate_block(self, index: int, process_name: str, size: int):
        """执行内存分配"""
        block = self.blocks[index]

        if block.size == size:
            # 刚好分配整个块
            block.allocated = True
            block.process_name = process_name
        else:
            # 分割块
            allocated_block = MemoryBlock(
                start_address=block.start_address,
                size=size,
                allocated=True,
                process_name=process_name
            )
            remaining_block = MemoryBlock(
                start_address=block.start_address + size,
                size=block.size - size,
                allocated=False
            )
            self.blocks[index:index+1] = [allocated_block, remaining_block]

    def deallocate(self, process_name: str) -> bool:
        """释放内存"""
        found = False
        for i, block in enumerate(self.blocks):
            if block.allocated and block.process_name == process_name:
                block.allocated = False
                block.process_name = ""
                found = True
                self._record_history(f"释放: {process_name}")
                break

        if found:
            self._merge_adjacent_free_blocks()
            return True

        self._record_history(f"释放失败: {process_name} - 进程不存在")
        return False

    def _merge_adjacent_free_blocks(self):
        """合并相邻空闲块"""
        i = 0
        while i < len(self.blocks) - 1:
            if (not self.blocks[i].allocated and
                not self.blocks[i+1].allocated):
                self.blocks[i].size += self.blocks[i+1].size
                del self.blocks[i+1]
            else:
                i += 1

    def _record_history(self, action: str):
        """记录操作历史"""
        self.allocation_history.append({
            'action': action,
            'state': [(b.start_address, b.size, b.allocated, b.process_name)
                      for b in self.blocks.copy()]
        })

    def print_memory_state(self):
        """打印当前内存状态"""
        print("\n当前内存状态:")
        print("-" * 60)
        print(f"{'起始地址':<12}{'大小(KB)':<12}{'状态':<12}{'进程':<12}")
        print("-" * 60)
        for block in self.blocks:
            status = "已分配" if block.allocated else "空闲"
            process = block.process_name if block.allocated else "-"
            print(f"{block.start_address:<12}{block.size:<12}{status:<12}{process:<12}")

        # 统计信息
        free_memory = sum(b.size for b in self.blocks if not b.allocated)
        used_memory = sum(b.size for b in self.blocks if b.allocated)
        print("-" * 60)
        print(f"总内存: {self.total_size}KB | 已用: {used_memory}KB | 空闲: {free_memory}KB")
        print(f"碎片数: {sum(1 for b in self.blocks if not b.allocated)}")

    def print_history(self):
        """打印操作历史"""
        print("\n操作历史:")
        print("=" * 60)
        for i, record in enumerate(self.allocation_history, 1):
            print(f"\n步骤 {i}: {record['action']}")
            print(f"{'起始':<8}{'大小':<8}{'状态':<8}{'进程':<8}")
            print("-" * 40)
            for start, size, allocated, process in record['state']:
                status = "已分配" if allocated else "空闲"
                print(f"{start:<8}{size:<8}{status:<8}{process if process else '-':<8}")

    def visualize_memory(self, title: str = "内存状态"):
        """可视化内存状态"""
        if not MATPLOTLIB_AVAILABLE:
            print("警告: matplotlib未正确安装，无法绘制内存状态图")
            return
        fig, ax = plt.subplots(figsize=(12, 6))

        y_position = 0
        colors = []

        for block in self.blocks:
            color = '#e74c3c' if block.allocated else '#2ecc71'
            rect = mpatches.Rectangle(
                (block.start_address, y_position),
                block.size, 0.8,
                linewidth=1, edgecolor='black',
                facecolor=color
            )
            ax.add_patch(rect)

            # 添加标签
            label = f"{block.process_name}\n{block.size}KB" if block.allocated else f"空闲\n{block.size}KB"
            ax.text(block.start_address + block.size/2, y_position + 0.4,
                   label, ha='center', va='center', fontsize=9, fontweight='bold')

        ax.set_xlim(-10, self.total_size + 10)
        ax.set_ylim(-0.5, 2)
        ax.set_xlabel('地址 (KB)')
        ax.set_title(title)

        # 图例
        red_patch = mpatches.Patch(color='#e74c3c', label='已分配')
        green_patch = mpatches.Patch(color='#2ecc71', label='空闲')
        ax.legend(handles=[red_patch, green_patch], loc='upper right')

        ax.set_yticks([])
        plt.tight_layout()
        plt.savefig('memory_state.png', dpi=150, bbox_inches='tight')
        print("内存状态图已保存为 memory_state.png")
        plt.show()


# ==================== 页面置换算法 ====================

@dataclass
class PageTableEntry:
    """页表项"""
    page_number: int
    frame_number: int = -1  # -1表示不在内存中
    valid: bool = False
    reference_bit: bool = False
    modify_bit: bool = False
    last_access_time: int = 0


class PageReplacementSimulator:
    """页面置换模拟器"""

    def __init__(self, frame_count: int):
        self.frame_count = frame_count
        self.frames: List[Optional[int]] = [None] * frame_count
        self.page_table: dict[int, PageTableEntry] = {}
        self.access_sequence: List[int] = []
        self.page_fault_count = 0
        self.access_count = 0
        self.replacement_log: List[str] = []

    def reset(self):
        """重置状态"""
        self.frames = [None] * self.frame_count
        self.page_table = {}
        self.page_fault_count = 0
        self.access_count = 0
        self.replacement_log = []

    def set_sequence(self, sequence: List[int]):
        """设置页面访问序列"""
        self.access_sequence = sequence

    def fifo(self) -> dict:
        """FIFO页面置换算法"""
        if not self.access_sequence:
            print("\n⚠️  错误：请先输入页面访问序列（选项1）或加载示例序列（选项2）！")
            return {}
        self.reset()
        queue = deque()  # 存储页面进入内存的顺序

        print("\n" + "="*60)
        print("FIFO页面置换算法")
        print("="*60)
        print(f"\n页面访问序列: {self.access_sequence}")
        print(f"物理块数量: {self.frame_count}\n")

        for i, page in enumerate(self.access_sequence):
            self.access_count += 1

            if page not in self.page_table:
                self.page_table[page] = PageTableEntry(page_number=page)

            entry = self.page_table[page]

            if entry.valid:
                # 页面已在内存中，命中
                self.replacement_log.append(f"访问{page}: 命中")
                print(f"访问 {page}: 命中    | 内存: {self._get_frames_str()}")
            else:
                # 缺页
                self.page_fault_count += 1

                if None in self.frames:
                    # 有空闲帧
                    frame_idx = self.frames.index(None)
                    self.frames[frame_idx] = page
                    queue.append(page)
                    entry.frame_number = frame_idx
                    entry.valid = True
                    self.replacement_log.append(f"访问{page}: 缺页，装入帧{frame_idx}")
                    print(f"访问 {page}: 缺页    | 装入帧{frame_idx} | 内存: {self._get_frames_str()}")
                else:
                    # 需要置换
                    victim = queue.popleft()
                    victim_entry = self.page_table[victim]
                    victim_entry.valid = False

                    # 找到被置换页面所在的帧号
                    for idx, p in enumerate(self.frames):
                        if p == victim:
                            frame_idx = idx
                            break

                    self.frames[frame_idx] = page
                    queue.append(page)
                    entry.frame_number = frame_idx
                    entry.valid = True

                    self.replacement_log.append(f"访问{page}: 缺页，置换{victim}")
                    print(f"访问 {page}: 缺页    | 置换{victim}  | 内存: {self._get_frames_str()}")

        return self._print_statistics("FIFO")

    def lru(self) -> dict:
        """LRU页面置换算法（最近最少使用）"""
        if not self.access_sequence:
            print("\n⚠️  错误：请先输入页面访问序列（选项1）或加载示例序列（选项2）！")
            return {}
        self.reset()
        access_time = {}  # 记录每个页面最近访问时间

        print("\n" + "="*60)
        print("LRU页面置换算法")
        print("="*60)
        print(f"\n页面访问序列: {self.access_sequence}")
        print(f"物理块数量: {self.frame_count}\n")

        for i, page in enumerate(self.access_sequence):
            self.access_count += 1
            access_time[page] = i

            if page not in self.page_table:
                self.page_table[page] = PageTableEntry(page_number=page)

            entry = self.page_table[page]

            if entry.valid:
                # 命中，更新访问时间
                self.replacement_log.append(f"访问{page}: 命中")
                print(f"访问 {page}: 命中    | 内存: {self._get_frames_str()}")
            else:
                # 缺页
                self.page_fault_count += 1

                if None in self.frames:
                    # 有空闲帧
                    frame_idx = self.frames.index(None)
                    self.frames[frame_idx] = page
                    entry.frame_number = frame_idx
                    entry.valid = True
                    self.replacement_log.append(f"访问{page}: 缺页，装入帧{frame_idx}")
                    print(f"访问 {page}: 缺页    | 装入帧{frame_idx} | 内存: {self._get_frames_str()}")
                else:
                    # 找最近最少使用的页面
                    lru_page = None
                    lru_time = float('inf')

                    for p in self.frames:
                        if p is not None and access_time.get(p, -1) < lru_time:
                            lru_time = access_time.get(p, -1)
                            lru_page = p

                    # 置换
                    victim_entry = self.page_table[lru_page]
                    frame_idx = victim_entry.frame_number
                    victim_entry.valid = False
                    victim_entry.frame_number = -1

                    self.frames[frame_idx] = page
                    entry.frame_number = frame_idx
                    entry.valid = True

                    self.replacement_log.append(f"访问{page}: 缺页，置换{lru_page}")
                    print(f"访问 {page}: 缺页    | 置换{lru_page}  | 内存: {self._get_frames_str()}")

        return self._print_statistics("LRU")

    def opt(self) -> dict:
        """OPT最优页面置换算法（未来最长时间不使用）"""
        if not self.access_sequence:
            print("\n⚠️  错误：请先输入页面访问序列（选项1）或加载示例序列（选项2）！")
            return {}
        self.reset()

        print("\n" + "="*60)
        print("OPT最优页面置换算法")
        print("="*60)
        print(f"\n页面访问序列: {self.access_sequence}")
        print(f"物理块数量: {self.frame_count}\n")

        for i, page in enumerate(self.access_sequence):
            self.access_count += 1

            if page not in self.page_table:
                self.page_table[page] = PageTableEntry(page_number=page)

            entry = self.page_table[page]

            if entry.valid:
                self.replacement_log.append(f"访问{page}: 命中")
                print(f"访问 {page}: 命中    | 内存: {self._get_frames_str()}")
            else:
                self.page_fault_count += 1

                if None in self.frames:
                    frame_idx = self.frames.index(None)
                    self.frames[frame_idx] = page
                    entry.frame_number = frame_idx
                    entry.valid = True
                    self.replacement_log.append(f"访问{page}: 缺页，装入帧{frame_idx}")
                    print(f"访问 {page}: 缺页    | 装入帧{frame_idx} | 内存: {self._get_frames_str()}")
                else:
                    # 找未来最长时间不使用的页面
                    farthest_page = None
                    farthest_distance = -1

                    for p in self.frames:
                        if p is not None:
                            # 查找该页面在未来的访问位置
                            try:
                                next_use = self.access_sequence.index(p, i + 1)
                                distance = next_use - i
                            except ValueError:
                                # 该页面以后不再使用
                                distance = float('inf')

                            if distance > farthest_distance:
                                farthest_distance = distance
                                farthest_page = p

                    # 置换
                    victim_entry = self.page_table[farthest_page]
                    frame_idx = victim_entry.frame_number
                    victim_entry.valid = False
                    victim_entry.frame_number = -1

                    self.frames[frame_idx] = page
                    entry.frame_number = frame_idx
                    entry.valid = True

                    self.replacement_log.append(f"访问{page}: 缺页，置换{farthest_page}")
                    print(f"访问 {page}: 缺页    | 置换{farthest_page}  | 内存: {self._get_frames_str()}")

        return self._print_statistics("OPT")

    def _get_frames_str(self) -> str:
        """获取当前帧内容字符串"""
        return str([p if p is not None else '-' for p in self.frames])

    def _print_statistics(self, algorithm: str) -> dict:
        """打印统计信息"""
        fault_rate = self.page_fault_count / self.access_count * 100

        print("\n" + "-"*40)
        print(f"算法: {algorithm}")
        print(f"总访问次数: {self.access_count}")
        print(f"缺页次数: {self.page_fault_count}")
        print(f"缺页率: {fault_rate:.2f}%")
        print(f"命中率: {100 - fault_rate:.2f}%")

        return {
            'algorithm': algorithm,
            'access_count': self.access_count,
            'page_faults': self.page_fault_count,
            'fault_rate': fault_rate
        }

    def compare_algorithms(self):
        """比较不同页面置换算法"""
        if not self.access_sequence:
            print("\n⚠️  错误：请先输入页面访问序列（选项1）或加载示例序列（选项2）！")
            return

        print("\n" + "="*60)
        print("页面置换算法性能比较")
        print("="*60)

        results = {
            'FIFO': self.fifo(),
            'LRU': self.lru(),
            'OPT': self.opt()
        }

        print("\n" + "="*60)
        print("算法性能对比")
        print("="*60)
        print(f"{'算法':<10}{'缺页次数':<12}{'缺页率':<12}{'命中率':<12}")
        print("-"*50)
        for algo, stats in results.items():
            hit_rate = 100 - stats['fault_rate']
            print(f"{algo:<10}{stats['page_faults']:<12}{stats['fault_rate']:.2f}%{'':<6}{hit_rate:.2f}%")

        self.plot_comparison(results)
        return results

    def plot_comparison(self, results: dict):
        """绘制算法比较图"""
        if not MATPLOTLIB_AVAILABLE:
            print("警告: matplotlib未正确安装，无法绘制比较图")
            return

        algorithms = list(results.keys())
        fault_rates = [results[a]['fault_rate'] for a in algorithms]
        hit_rates = [100 - r for r in fault_rates]

        fig, axes = plt.subplots(1, 2, figsize=(12, 5))

        # 缺页率比较
        bars1 = axes[0].bar(algorithms, fault_rates, color=['#e74c3c', '#3498db', '#2ecc71'])
        axes[0].set_title('缺页率比较')
        axes[0].set_ylabel('缺页率 (%)')
        axes[0].set_xlabel('算法')
        for bar, rate in zip(bars1, fault_rates):
            axes[0].text(bar.get_x() + bar.get_width()/2, bar.get_height() + 0.5,
                        f'{rate:.1f}%', ha='center', va='bottom')

        # 命中率比较
        bars2 = axes[1].bar(algorithms, hit_rates, color=['#e74c3c', '#3498db', '#2ecc71'])
        axes[1].set_title('命中率比较')
        axes[1].set_ylabel('命中率 (%)')
        axes[1].set_xlabel('算法')
        for bar, rate in zip(bars2, hit_rates):
            axes[1].text(bar.get_x() + bar.get_width()/2, bar.get_height() + 0.5,
                        f'{rate:.1f}%', ha='center', va='bottom')

        plt.tight_layout()
        plt.savefig('page_replacement_comparison.png', dpi=150, bbox_inches='tight')
        print("\n页面置换算法比较图已保存为 page_replacement_comparison.png")
        plt.show()


# ==================== 主程序 ====================

def dynamic_partition_demo():
    """动态分区管理演示"""
    print("\n" + "="*60)
    print("动态分区管理模拟")
    print("="*60)

    while True:
        try:
            size = int(input("\n请输入内存总大小(KB): "))
            break
        except ValueError:
            print("请输入有效数字!")

    manager = DynamicPartitionManager(size)

    while True:
        print("\n" + "-"*40)
        print("动态分区管理菜单")
        print("  1. 首次适应(FF)分配")
        print("  2. 最佳适应(BF)分配")
        print("  3. 最坏适应(WF)分配")
        print("  4. 释放内存")
        print("  5. 显示内存状态")
        print("  6. 显示操作历史")
        print("  7. 可视化内存")
        print("  8. 比较三种分配算法")
        print("  0. 返回主菜单")

        choice = input("\n请选择: ").strip()

        if choice == '0':
            break
        elif choice == '1':
            name = input("进程名称: ")
            size = int(input("请求大小(KB): "))
            if manager.allocate_ff(name, size):
                print("分配成功!")
            else:
                print("分配失败!")
            manager.print_memory_state()
        elif choice == '2':
            name = input("进程名称: ")
            size = int(input("请求大小(KB): "))
            if manager.allocate_bf(name, size):
                print("分配成功!")
            else:
                print("分配失败!")
            manager.print_memory_state()
        elif choice == '3':
            name = input("进程名称: ")
            size = int(input("请求大小(KB): "))
            if manager.allocate_wf(name, size):
                print("分配成功!")
            else:
                print("分配失败!")
            manager.print_memory_state()
        elif choice == '4':
            name = input("要释放的进程名称: ")
            if manager.deallocate(name):
                print("释放成功!")
            else:
                print("释放失败!")
            manager.print_memory_state()
        elif choice == '5':
            manager.print_memory_state()
        elif choice == '6':
            manager.print_history()
        elif choice == '7':
            manager.visualize_memory()
        elif choice == '8':
            compare_partition_algorithms()
        else:
            print("无效选项!")


def compare_partition_algorithms():
    """比较三种分区分配算法"""
    print("\n" + "="*60)
    print("三种分区分配算法比较")
    print("="*60)

    # 使用相同的测试序列
    test_sequence = [
        ('A', 130), ('B', 60), ('C', 100),
        ('D', 200), ('A', None),  # 释放A
        ('E', 140), ('B', None),  # 释放B
        ('F', 80), ('G', 50)
    ]

    total_memory = 640

    for algo_name, alloc_func in [('首次适应(FF)', 'ff'), ('最佳适应(BF)', 'bf'), ('最坏适应(WF)', 'wf')]:
        print(f"\n--- {algo_name} ---")
        manager = DynamicPartitionManager(total_memory)

        for item in test_sequence:
            if item[1] is not None:
                # 分配
                if alloc_func == 'ff':
                    manager.allocate_ff(item[0], item[1])
                elif alloc_func == 'bf':
                    manager.allocate_bf(item[0], item[1])
                else:
                    manager.allocate_wf(item[0], item[1])
            else:
                # 释放
                manager.deallocate(item[0])

        manager.print_memory_state()

        # 计算外部碎片
        free_fragments = [b for b in manager.blocks if not b.allocated]
        print(f"外部碎片数: {len(free_fragments)}")
        print(f"最大空闲块: {max((b.size for b in free_fragments), default=0)}KB")


def page_replacement_demo():
    """页面置换算法演示"""
    print("\n" + "="*60)
    print("页面置换算法模拟")
    print("="*60)

    while True:
        try:
            frame_count = int(input("\n请输入物理块数量: "))
            if frame_count > 0:
                break
            print("物理块数量必须大于0!")
        except ValueError:
            print("请输入有效数字!")

    simulator = PageReplacementSimulator(frame_count)

    while True:
        print("\n" + "-"*40)
        print("页面置换算法菜单")
        print("  1. 输入页面访问序列")
        print("  2. 使用示例序列")
        print("  3. FIFO算法")
        print("  4. LRU算法")
        print("  5. OPT算法")
        print("  6. 比较所有算法")
        print("  0. 返回主菜单")

        choice = input("\n请选择: ").strip()

        if choice == '0':
            break
        elif choice == '1':
            sequence_input = input("请输入页面访问序列(用空格分隔): ")
            sequence = [int(x) for x in sequence_input.split()]
            simulator.set_sequence(sequence)
            print(f"已设置序列: {sequence}")
        elif choice == '2':
            example = [7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1]
            simulator.set_sequence(example)
            print(f"已加载示例序列: {example}")
        elif choice == '3':
            simulator.fifo()
        elif choice == '4':
            simulator.lru()
        elif choice == '5':
            simulator.opt()
        elif choice == '6':
            simulator.compare_algorithms()
        else:
            print("无效选项!")


def main():
    """主函数"""
    print("="*60)
    print("内存管理模拟")
    print("="*60)

    while True:
        print("\n请选择模块:")
        print("  1. 动态分区管理 (FF/BF/WF)")
        print("  2. 页面置换算法 (FIFO/LRU/OPT)")
        print("  0. 退出")

        choice = input("\n请输入选项: ").strip()

        if choice == '0':
            print("\n程序已退出。")
            break
        elif choice == '1':
            dynamic_partition_demo()
        elif choice == '2':
            page_replacement_demo()
        else:
            print("无效选项，请重新输入。")


if __name__ == "__main__":
    main()
