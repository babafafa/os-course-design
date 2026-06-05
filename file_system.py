"""
文件系统模拟
实现：
  - 文件创建、读写、删除
  - 目录管理
  - 空闲空间管理（位图法）
  - 磁盘块分配（连续/链接/索引）
"""

from dataclasses import dataclass, field
from typing import List, Optional, Dict
from datetime import datetime
from enum import Enum

# matplotlib可选导入
try:
    import matplotlib.pyplot as plt
    import matplotlib.patches as mpatches
    plt.rcParams['font.sans-serif'] = ['SimHei', 'Microsoft YaHei', 'Arial Unicode MS']
    plt.rcParams['axes.unicode_minus'] = False
    MATPLOTLIB_AVAILABLE = True
except ImportError:
    MATPLOTLIB_AVAILABLE = False


class FileType(Enum):
    FILE = "文件"
    DIRECTORY = "目录"


class AllocationMethod(Enum):
    CONTIGUOUS = "连续分配"
    LINKED = "链接分配"
    INDEXED = "索引分配"


# ==================== 磁盘与空闲空间管理 ====================

@dataclass
class DiskBlock:
    """磁盘块"""
    block_id: int
    data: str = ""
    next_block: int = -1  # 链接分配使用
    is_free: bool = True


class DiskManager:
    """磁盘管理器"""

    def __init__(self, total_blocks: int = 64, block_size: int = 4):
        self.total_blocks = total_blocks
        self.block_size = block_size  # 每块大小（字符数）
        self.blocks: List[DiskBlock] = [
            DiskBlock(block_id=i) for i in range(total_blocks)
        ]
        # 位图：True表示空闲，False表示已占用
        self.bitmap: List[bool] = [True] * total_blocks
        self.allocation_method = AllocationMethod.CONTIGUOUS

    def set_allocation_method(self, method: AllocationMethod):
        """设置分配方式"""
        self.allocation_method = method

    def allocate_contiguous(self, num_blocks: int) -> Optional[List[int]]:
        """连续分配：找到足够大的连续空闲块"""
        if num_blocks == 0:
            return []

        consecutive_count = 0
        start_index = -1

        for i in range(self.total_blocks):
            if self.bitmap[i]:
                consecutive_count += 1
                if consecutive_count == num_blocks:
                    start_index = i - num_blocks + 1
                    break
            else:
                consecutive_count = 0

        if start_index == -1:
            return None

        # 分配块
        allocated = []
        for i in range(start_index, start_index + num_blocks):
            self.bitmap[i] = False
            self.blocks[i].is_free = False
            allocated.append(i)

        return allocated

    def allocate_linked(self, num_blocks: int) -> Optional[List[int]]:
        """链接分配：分配离散的块并建立链接"""
        if num_blocks == 0:
            return []

        free_blocks = [i for i in range(self.total_blocks) if self.bitmap[i]]

        if len(free_blocks) < num_blocks:
            return None

        # 选择前num_blocks个空闲块
        allocated = free_blocks[:num_blocks]

        # 建立链接
        for i in range(len(allocated) - 1):
            self.blocks[allocated[i]].next_block = allocated[i + 1]
        self.blocks[allocated[-1]].next_block = -1

        # 标记为已分配
        for block_id in allocated:
            self.bitmap[block_id] = False
            self.blocks[block_id].is_free = False

        return allocated

    def allocate_indexed(self, num_blocks: int) -> Optional[List[int]]:
        """索引分配：分配离散的块，返回索引表"""
        if num_blocks == 0:
            return []

        free_blocks = [i for i in range(self.total_blocks) if self.bitmap[i]]

        if len(free_blocks) < num_blocks:
            return None

        allocated = free_blocks[:num_blocks]

        for block_id in allocated:
            self.bitmap[block_id] = False
            self.blocks[block_id].is_free = False

        return allocated

    def allocate(self, num_blocks: int) -> Optional[List[int]]:
        """根据当前分配方式分配块"""
        if self.allocation_method == AllocationMethod.CONTIGUOUS:
            return self.allocate_contiguous(num_blocks)
        elif self.allocation_method == AllocationMethod.LINKED:
            return self.allocate_linked(num_blocks)
        else:
            return self.allocate_indexed(num_blocks)

    def free(self, blocks: List[int]):
        """释放块"""
        for block_id in blocks:
            self.bitmap[block_id] = True
            self.blocks[block_id].is_free = True
            self.blocks[block_id].data = ""
            self.blocks[block_id].next_block = -1

    def write_data(self, blocks: List[int], data: str):
        """写入数据到块"""
        for i, block_id in enumerate(blocks):
            start = i * self.block_size
            end = start + self.block_size
            self.blocks[block_id].data = data[start:end] if start < len(data) else ""

    def read_data(self, blocks: List[int]) -> str:
        """从块读取数据"""
        data = ""
        for block_id in blocks:
            data += self.blocks[block_id].data
        return data

    def get_free_blocks_count(self) -> int:
        """获取空闲块数量"""
        return sum(self.bitmap)

    def get_used_blocks_count(self) -> int:
        """获取已用块数量"""
        return self.total_blocks - self.get_free_blocks_count()

    def print_disk_status(self):
        """打印磁盘状态"""
        print("\n磁盘状态:")
        print("-" * 50)
        print(f"总块数: {self.total_blocks} | 块大小: {self.block_size}字符")
        print(f"已用: {self.get_used_blocks_count()} | 空闲: {self.get_free_blocks_count()}")
        print("-" * 50)
        print("位图 (█=已用, □=空闲):")
        for i in range(0, self.total_blocks, 16):
            line = ""
            for j in range(16):
                if i + j < self.total_blocks:
                    line += "█" if not self.bitmap[i + j] else "□"
            print(f"  {i:2d}-{min(i+15, self.total_blocks-1):2d}: {line}")

    def visualize_disk(self):
        """可视化磁盘"""
        fig, ax = plt.subplots(figsize=(12, 8))

        # 计算网格尺寸
        cols = 8
        rows = (self.total_blocks + cols - 1) // cols

        for i in range(self.total_blocks):
            row = i // cols
            col = i % cols

            color = '#2ecc71' if self.bitmap[i] else '#e74c3c'
            rect = mpatches.Rectangle(
                (col, rows - row - 1), 0.9, 0.9,
                linewidth=1, edgecolor='black',
                facecolor=color
            )
            ax.add_patch(rect)
            ax.text(col + 0.45, rows - row - 0.55, str(i),
                   ha='center', va='center', fontsize=9)

        ax.set_xlim(-0.1, cols + 0.5)
        ax.set_ylim(-0.5, rows + 0.5)
        ax.set_aspect('equal')
        ax.axis('off')
        ax.set_title(f'磁盘空间状态 (绿色=空闲, 红色=已用)')

        # 图例
        green_patch = mpatches.Patch(color='#2ecc71', label='空闲')
        red_patch = mpatches.Patch(color='#e74c3c', label='已用')
        ax.legend(handles=[green_patch, red_patch], loc='upper right')

        plt.tight_layout()
        plt.savefig('disk_status.png', dpi=150, bbox_inches='tight')
        print("\n磁盘状态图已保存为 disk_status.png")
        plt.show()


# ==================== 文件与目录 ====================

@dataclass
class FileNode:
    """文件节点"""
    name: str
    file_type: FileType
    parent: Optional['FileNode'] = None
    children: List['FileNode'] = field(default_factory=list)

    # 文件属性
    size: int = 0
    blocks: List[int] = field(default_factory=list)  # 占用的磁盘块
    content: str = ""
    created_time: str = field(default_factory=lambda: datetime.now().strftime("%Y-%m-%d %H:%M:%S"))
    modified_time: str = field(default_factory=lambda: datetime.now().strftime("%Y-%m-%d %H:%M:%S"))

    def is_directory(self) -> bool:
        return self.file_type == FileType.DIRECTORY

    def is_file(self) -> bool:
        return self.file_type == FileType.FILE

    def get_path(self) -> str:
        """获取完整路径"""
        if self.parent is None:
            return "/" + self.name if self.name else "/"
        return self.parent.get_path() + "/" + self.name


class FileSystem:
    """文件系统"""

    def __init__(self, total_blocks: int = 64, block_size: int = 4):
        self.disk = DiskManager(total_blocks, block_size)
        self.root = FileNode(name="", file_type=FileType.DIRECTORY)
        self.current_dir = self.root
        self.operation_log: List[str] = []

    def set_allocation_method(self, method: AllocationMethod):
        """设置分配方式"""
        self.disk.set_allocation_method(method)
        self._log(f"设置分配方式: {method.value}")

    def _log(self, message: str):
        """记录操作日志"""
        self.operation_log.append(f"[{datetime.now().strftime('%H:%M:%S')}] {message}")

    # ==================== 目录操作 ====================

    def mkdir(self, name: str) -> bool:
        """创建目录"""
        if self._find_child(name) is not None:
            print(f"错误: 目录 '{name}' 已存在")
            return False

        new_dir = FileNode(
            name=name,
            file_type=FileType.DIRECTORY,
            parent=self.current_dir
        )
        self.current_dir.children.append(new_dir)
        self._log(f"创建目录: {new_dir.get_path()}")
        print(f"目录 '{name}' 创建成功")
        return True

    def rmdir(self, name: str) -> bool:
        """删除空目录"""
        child = self._find_child(name)

        if child is None:
            print(f"错误: 目录 '{name}' 不存在")
            return False

        if not child.is_directory():
            print(f"错误: '{name}' 不是目录")
            return False

        if child.children:
            print(f"错误: 目录 '{name}' 不为空")
            return False

        self.current_dir.children.remove(child)
        self._log(f"删除目录: {child.get_path()}")
        print(f"目录 '{name}' 删除成功")
        return True

    def cd(self, path: str) -> bool:
        """切换目录"""
        if path == "/":
            self.current_dir = self.root
            return True

        if path == "..":
            if self.current_dir.parent:
                self.current_dir = self.current_dir.parent
            return True

        if path == ".":
            return True

        # 支持绝对路径
        if path.startswith("/"):
            target = self._resolve_path(path)
            if target and target.is_directory():
                self.current_dir = target
                return True
            print(f"错误: 目录 '{path}' 不存在")
            return False

        # 相对路径
        child = self._find_child(path)
        if child and child.is_directory():
            self.current_dir = child
            return True

        print(f"错误: 目录 '{path}' 不存在")
        return False

    def _resolve_path(self, path: str) -> Optional[FileNode]:
        """解析路径"""
        parts = [p for p in path.split("/") if p]
        current = self.root

        for part in parts:
            found = None
            for child in current.children:
                if child.name == part:
                    found = child
                    break
            if found is None:
                return None
            current = found

        return current

    def _find_child(self, name: str) -> Optional[FileNode]:
        """在当前目录下查找子节点"""
        for child in self.current_dir.children:
            if child.name == name:
                return child
        return None

    def ls(self, show_details: bool = False):
        """列出当前目录内容"""
        if not self.current_dir.children:
            print("(空目录)")
            return

        if show_details:
            print(f"{'名称':<15}{'类型':<8}{'大小':<10}{'修改时间':<20}")
            print("-" * 60)
            for child in self.current_dir.children:
                type_str = "目录" if child.is_directory() else "文件"
                size_str = f"{child.size}B" if child.is_file() else "-"
                print(f"{child.name:<15}{type_str:<8}{size_str:<10}{child.modified_time:<20}")
        else:
            for child in self.current_dir.children:
                prefix = "[D] " if child.is_directory() else "[F] "
                print(prefix + child.name)

    def pwd(self) -> str:
        """显示当前路径"""
        path = self.current_dir.get_path()
        print(path)
        return path

    # ==================== 文件操作 ====================

    def create(self, name: str, content: str = "") -> bool:
        """创建文件"""
        if self._find_child(name) is not None:
            print(f"错误: 文件 '{name}' 已存在")
            return False

        # 计算需要的块数（空文件不占块）
        num_blocks = (len(content) + self.disk.block_size - 1) // self.disk.block_size if content else 0

        # 分配磁盘块
        allocated_blocks = self.disk.allocate(num_blocks)

        if allocated_blocks is None:
            print(f"错误: 磁盘空间不足")
            return False

        # 创建文件节点
        new_file = FileNode(
            name=name,
            file_type=FileType.FILE,
            parent=self.current_dir,
            size=len(content),
            blocks=allocated_blocks,
            content=content
        )

        # 写入数据
        if content:
            self.disk.write_data(allocated_blocks, content)

        self.current_dir.children.append(new_file)
        self._log(f"创建文件: {new_file.get_path()} (块: {allocated_blocks})")
        print(f"文件 '{name}' 创建成功，分配块: {allocated_blocks}")
        return True

    def delete(self, name: str) -> bool:
        """删除文件"""
        child = self._find_child(name)

        if child is None:
            print(f"错误: 文件 '{name}' 不存在")
            return False

        if child.is_directory():
            print(f"错误: '{name}' 是目录，请使用 rmdir")
            return False

        # 释放磁盘块
        self.disk.free(child.blocks)

        self.current_dir.children.remove(child)
        self._log(f"删除文件: {child.get_path()}")
        print(f"文件 '{name}' 删除成功")
        return True

    def read(self, name: str) -> Optional[str]:
        """读取文件"""
        child = self._find_child(name)

        if child is None:
            print(f"错误: 文件 '{name}' 不存在")
            return None

        if child.is_directory():
            print(f"错误: '{name}' 是目录")
            return None

        # 从磁盘读取数据
        content = self.disk.read_data(child.blocks)
        self._log(f"读取文件: {child.get_path()}")
        print(f"文件 '{name}' 内容:")
        print("-" * 40)
        print(content)
        print("-" * 40)
        return content

    def write(self, name: str, content: str, append: bool = False) -> bool:
        """写入文件"""
        child = self._find_child(name)

        if child is None:
            print(f"错误: 文件 '{name}' 不存在")
            return False

        if child.is_directory():
            print(f"错误: '{name}' 是目录")
            return False

        if append:
            content = child.content + content

        # 计算新需要的块数（空内容不占块）
        new_num_blocks = (len(content) + self.disk.block_size - 1) // self.disk.block_size if content else 0

        # 检查是否需要重新分配
        if new_num_blocks > len(child.blocks):
            # 需要更多空间，重新分配
            self.disk.free(child.blocks)
            new_blocks = self.disk.allocate(new_num_blocks)

            if new_blocks is None:
                print("错误: 磁盘空间不足")
                return False

            child.blocks = new_blocks
        elif new_num_blocks < len(child.blocks):
            # 释放多余空间
            self.disk.free(child.blocks[new_num_blocks:])
            child.blocks = child.blocks[:new_num_blocks]

        # 写入数据
        if content:
            self.disk.write_data(child.blocks, content)

        child.content = content
        child.size = len(content)
        child.modified_time = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

        self._log(f"写入文件: {child.get_path()}")
        print(f"文件 '{name}' 写入成功")
        return True

    def rename(self, old_name: str, new_name: str) -> bool:
        """重命名文件/目录"""
        child = self._find_child(old_name)

        if child is None:
            print(f"错误: '{old_name}' 不存在")
            return False

        if self._find_child(new_name) is not None:
            print(f"错误: '{new_name}' 已存在")
            return False

        old_path = child.get_path()
        child.name = new_name
        self._log(f"重命名: {old_path} -> {child.get_path()}")
        print(f"'{old_name}' 已重命名为 '{new_name}'")
        return True

    # ==================== 信息显示 ====================

    def show_disk_status(self):
        """显示磁盘状态"""
        self.disk.print_disk_status()

    def visualize_disk(self):
        """可视化磁盘"""
        self.disk.visualize_disk()

    def show_operation_log(self):
        """显示操作日志"""
        print("\n操作日志:")
        print("=" * 60)
        for log in self.operation_log:
            print(log)

    def show_file_info(self, name: str):
        """显示文件详细信息"""
        child = self._find_child(name)

        if child is None:
            print(f"错误: '{name}' 不存在")
            return

        print(f"\n{'='*40}")
        print(f"名称: {child.name}")
        print(f"类型: {child.file_type.value}")
        print(f"路径: {child.get_path()}")
        print(f"创建时间: {child.created_time}")
        print(f"修改时间: {child.modified_time}")

        if child.is_file():
            print(f"大小: {child.size} 字节")
            print(f"占用块: {child.blocks}")
            print(f"分配方式: {self.disk.allocation_method.value}")

        print("=" * 40)

    def show_tree(self, node: Optional[FileNode] = None, indent: int = 0):
        """显示目录树"""
        if node is None:
            node = self.root

        prefix = "  " * indent
        if node == self.root:
            print("/ (根目录)")
        else:
            type_str = "/" if node.is_directory() else ""
            print(f"{prefix}├── {node.name}{type_str}")

        for child in node.children:
            self.show_tree(child, indent + 1)


# ==================== 主程序 ====================

def print_help():
    """打印帮助信息"""
    print("""
可用命令:
  目录操作:
    mkdir <name>     - 创建目录
    rmdir <name>     - 删除空目录
    cd <path>        - 切换目录 (支持 .. 和 /)
    ls [-l]          - 列出目录内容 (-l 显示详情)
    pwd              - 显示当前路径
    tree             - 显示目录树

  文件操作:
    create <name> [content] - 创建文件
    delete <name>    - 删除文件
    read <name>      - 读取文件
    write <name> <content>  - 写入文件(覆盖)
    append <name> <content> - 追加内容
    rename <old> <new>      - 重命名
    info <name>      - 显示文件信息

  系统操作:
    method <方式>    - 设置分配方式 (contiguous/linked/indexed)
    disk             - 显示磁盘状态
    vdisk            - 可视化磁盘
    log              - 显示操作日志
    help             - 显示帮助
    exit             - 退出
""")


def interactive_mode():
    """交互式命令行模式"""
    fs = FileSystem(total_blocks=64, block_size=4)
    print("="*60)
    print("      操作系统课程设计 - 文件系统模拟")
    print("="*60)
    print("输入 'help' 查看可用命令\n")

    while True:
        try:
            # 显示当前路径
            prompt = f"{fs.current_dir.get_path()}> "
            command = input(prompt).strip()

            if not command:
                continue

            parts = command.split()
            cmd = parts[0].lower()
            args = parts[1:]

            if cmd == 'exit' or cmd == 'quit':
                print("退出文件系统模拟。")
                break

            elif cmd == 'help':
                print_help()

            elif cmd == 'mkdir':
                if args:
                    fs.mkdir(args[0])
                else:
                    print("用法: mkdir <name>")

            elif cmd == 'rmdir':
                if args:
                    fs.rmdir(args[0])
                else:
                    print("用法: rmdir <name>")

            elif cmd == 'cd':
                if args:
                    fs.cd(args[0])
                else:
                    print("用法: cd <path>")

            elif cmd == 'ls':
                fs.ls(show_details='-l' in args)

            elif cmd == 'pwd':
                fs.pwd()

            elif cmd == 'tree':
                fs.show_tree()

            elif cmd == 'create':
                if args:
                    content = ' '.join(args[1:]) if len(args) > 1 else ""
                    fs.create(args[0], content)
                else:
                    print("用法: create <name> [content]")

            elif cmd == 'delete':
                if args:
                    fs.delete(args[0])
                else:
                    print("用法: delete <name>")

            elif cmd == 'read':
                if args:
                    fs.read(args[0])
                else:
                    print("用法: read <name>")

            elif cmd == 'write':
                if len(args) >= 2:
                    content = ' '.join(args[1:])
                    fs.write(args[0], content)
                else:
                    print("用法: write <name> <content>")

            elif cmd == 'append':
                if len(args) >= 2:
                    content = ' '.join(args[1:])
                    fs.write(args[0], content, append=True)
                else:
                    print("用法: append <name> <content>")

            elif cmd == 'rename':
                if len(args) >= 2:
                    fs.rename(args[0], args[1])
                else:
                    print("用法: rename <old> <new>")

            elif cmd == 'info':
                if args:
                    fs.show_file_info(args[0])
                else:
                    print("用法: info <name>")

            elif cmd == 'method':
                if args:
                    method_map = {
                        'contiguous': AllocationMethod.CONTIGUOUS,
                        'linked': AllocationMethod.LINKED,
                        'indexed': AllocationMethod.INDEXED
                    }
                    if args[0].lower() in method_map:
                        fs.set_allocation_method(method_map[args[0].lower()])
                    else:
                        print("无效的分配方式，可选: contiguous, linked, indexed")
                else:
                    print("用法: method <contiguous|linked|indexed>")

            elif cmd == 'disk':
                fs.show_disk_status()

            elif cmd == 'vdisk':
                fs.visualize_disk()

            elif cmd == 'log':
                fs.show_operation_log()

            else:
                print(f"未知命令: {cmd}，输入 'help' 查看帮助")

        except KeyboardInterrupt:
            print("\n输入 'exit' 退出")
        except Exception as e:
            print(f"错误: {e}")


def demo_mode():
    """演示模式"""
    print("\n" + "="*60)
    print("文件系统演示")
    print("="*60)

    fs = FileSystem(total_blocks=64, block_size=4)

    print("\n--- 创建目录结构 ---")
    fs.mkdir("docs")
    fs.mkdir("images")
    fs.cd("docs")
    fs.mkdir("work")
    fs.mkdir("personal")
    fs.cd("/")

    print("\n--- 创建文件 ---")
    fs.create("readme.txt", "这是一个文件系统模拟程序")
    fs.create("config.ini", "version=1.0\nmode=demo")

    fs.cd("docs/work")
    fs.create("report.txt", "操作系统课程设计报告\n作者: 学生")
    fs.cd("/")

    print("\n--- 目录结构 ---")
    fs.show_tree()

    print("\n--- 读取文件 ---")
    fs.read("readme.txt")

    print("\n--- 追加内容 ---")
    fs.write("readme.txt", "\n可以模拟文件操作", append=True)
    fs.read("readme.txt")

    print("\n--- 磁盘状态 ---")
    fs.show_disk_status()

    print("\n--- 演示不同分配方式 ---")
    fs.set_allocation_method(AllocationMethod.LINKED)
    fs.create("linked_file.txt", "使用链接分配方式的文件")

    fs.set_allocation_method(AllocationMethod.INDEXED)
    fs.create("indexed_file.txt", "使用索引分配方式的文件")

    print("\n--- 磁盘状态 ---")
    fs.show_disk_status()

    print("\n--- 操作日志 ---")
    fs.show_operation_log()


def main():
    """主函数"""
    print("="*60)
    print(" 文件系统模拟")
    print("="*60)

    while True:
        print("\n请选择模式:")
        print("  1. 交互式命令行模式")
        print("  2. 演示模式")
        print("  0. 退出")

        choice = input("\n请输入选项: ").strip()

        if choice == '0':
            print("\n程序已退出。")
            break
        elif choice == '1':
            interactive_mode()
        elif choice == '2':
            demo_mode()
        else:
            print("无效选项，请重新输入。")


if __name__ == "__main__":
    main()
