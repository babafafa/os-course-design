/**
 文件系统模拟 
 * 实现：
 *   - 文件创建、读写、删除、重命名
 *   - 目录管理 (mkdir, rmdir, cd, ls, tree)
 *   - 空闲空间管理（位图法）
 *   - 磁盘块分配（连续/链接/索引）
 *
 * 编译: g++ -std=c++17 -O2 file_system.cpp -o file_system
 * 运行: ./file_system
 */

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ==================== 枚举定义 ====================
enum class FileType { FILE_TYPE, DIRECTORY };
enum class AllocationMethod { CONTIGUOUS, LINKED, INDEXED };

string fileTypeStr(FileType t) { return t == FileType::DIRECTORY ? "目录" : "文件"; }

string allocMethodStr(AllocationMethod m) {
    switch (m) {
        case AllocationMethod::CONTIGUOUS: return "连续分配";
        case AllocationMethod::LINKED:     return "链接分配";
        case AllocationMethod::INDEXED:    return "索引分配";
        default: return "未知";
    }
}

// 获取当前时间字符串
string nowStr() {
    auto now = chrono::system_clock::now();
    auto t = chrono::system_clock::to_time_t(now);
    stringstream ss;
    ss << put_time(localtime(&t), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

// ==================== 磁盘管理 ====================
struct DiskBlock {
    int block_id;
    string data;
    int next_block = -1;  // 链接分配用
    bool is_free = true;
};

class DiskManager {
public:
    DiskManager(int total_blocks = 64, int block_size = 4)
        : total_blocks_(total_blocks), block_size_(block_size),
          bitmap_(total_blocks, true) {
        blocks_.resize(total_blocks);
        for (int i = 0; i < total_blocks; i++)
            blocks_[i].block_id = i;
    }

    void setAllocationMethod(AllocationMethod m) { method_ = m; }
    AllocationMethod getAllocationMethod() const { return method_; }
    int getBlockSize() const { return block_size_; }

    // 连续分配
    vector<int> allocateContiguous(int num_blocks) {
        if (num_blocks <= 0) return {};

        int consecutive = 0, start_idx = -1;
        for (int i = 0; i < total_blocks_; i++) {
            if (bitmap_[i]) {
                consecutive++;
                if (consecutive == num_blocks) {
                    start_idx = i - num_blocks + 1;
                    break;
                }
            } else {
                consecutive = 0;
            }
        }

        if (start_idx == -1) return {};

        vector<int> allocated;
        for (int i = start_idx; i < start_idx + num_blocks; i++) {
            bitmap_[i] = false;
            blocks_[i].is_free = false;
            allocated.push_back(i);
        }
        return allocated;
    }

    // 链接分配
    vector<int> allocateLinked(int num_blocks) {
        if (num_blocks <= 0) return {};

        vector<int> free_blocks;
        for (int i = 0; i < total_blocks_; i++)
            if (bitmap_[i]) free_blocks.push_back(i);

        if ((int)free_blocks.size() < num_blocks) return {};

        vector<int> allocated(free_blocks.begin(), free_blocks.begin() + num_blocks);

        // 建立链接
        for (int i = 0; i < (int)allocated.size() - 1; i++)
            blocks_[allocated[i]].next_block = allocated[i + 1];
        blocks_[allocated.back()].next_block = -1;

        for (int id : allocated) {
            bitmap_[id] = false;
            blocks_[id].is_free = false;
        }
        return allocated;
    }

    // 索引分配
    vector<int> allocateIndexed(int num_blocks) {
        if (num_blocks <= 0) return {};

        vector<int> free_blocks;
        for (int i = 0; i < total_blocks_; i++)
            if (bitmap_[i]) free_blocks.push_back(i);

        if ((int)free_blocks.size() < num_blocks) return {};

        vector<int> allocated(free_blocks.begin(), free_blocks.begin() + num_blocks);
        for (int id : allocated) {
            bitmap_[id] = false;
            blocks_[id].is_free = false;
        }
        return allocated;
    }

    vector<int> allocate(int num_blocks) {
        switch (method_) {
            case AllocationMethod::CONTIGUOUS: return allocateContiguous(num_blocks);
            case AllocationMethod::LINKED:     return allocateLinked(num_blocks);
            case AllocationMethod::INDEXED:    return allocateIndexed(num_blocks);
            default: return {};
        }
    }

    void free(const vector<int>& block_ids) {
        for (int id : block_ids) {
            bitmap_[id] = true;
            blocks_[id].is_free = true;
            blocks_[id].data = "";
            blocks_[id].next_block = -1;
        }
    }

    void writeData(const vector<int>& block_ids, const string& data) {
        for (int i = 0; i < (int)block_ids.size(); i++) {
            int start = i * block_size_;
            int end = start + block_size_;
            blocks_[block_ids[i]].data = (start < (int)data.size()) ?
                data.substr(start, min(block_size_, (int)data.size() - start)) : "";
        }
    }

    string readData(const vector<int>& block_ids) const {
        string data;
        for (int id : block_ids) data += blocks_[id].data;
        return data;
    }

    int getFreeBlocksCount() const {
        int count = 0;
        for (bool b : bitmap_) if (b) count++;
        return count;
    }

    int getUsedBlocksCount() const { return total_blocks_ - getFreeBlocksCount(); }
    int getTotalBlocks() const { return total_blocks_; }
    bool isBlockFree(int id) const { return bitmap_[id]; }

    void printStatus() const {
        cout << "\n磁盘状态:\n";
        cout << string(50, '-') << "\n";
        cout << "总块数: " << total_blocks_ << " | 块大小: " << block_size_ << "字符\n";
        cout << "已用: " << getUsedBlocksCount() << " | 空闲: " << getFreeBlocksCount() << "\n";
        cout << "分配方式: " << allocMethodStr(method_) << "\n";
        cout << string(50, '-') << "\n";
        cout << "位图 (O=已用, .=空闲):\n";
        for (int i = 0; i < total_blocks_; i += 32) {
            stringstream ss;
            ss << setw(2) << i << "-" << setw(2) << min(i + 31, total_blocks_ - 1) << ": ";
            for (int j = 0; j < 32 && i + j < total_blocks_; j++) {
                ss << (bitmap_[i + j] ? "." : "O");
            }
            cout << "  " << ss.str() << "\n";
        }
    }

private:
    int total_blocks_;
    int block_size_;
    vector<DiskBlock> blocks_;
    vector<bool> bitmap_;
    AllocationMethod method_ = AllocationMethod::CONTIGUOUS;
};

// ==================== 文件节点 ====================
struct FileNode {
    string name;
    FileType type;
    FileNode* parent = nullptr;
    vector<FileNode*> children;

    // 文件属性
    int size = 0;
    vector<int> blocks;
    string content;
    string created_time;
    string modified_time;

    FileNode(const string& n, FileType t, FileNode* p = nullptr)
        : name(n), type(t), parent(p) {
        created_time = nowStr();
        modified_time = created_time;
    }

    bool isDirectory() const { return type == FileType::DIRECTORY; }
    bool isFile() const { return type == FileType::FILE_TYPE; }

    string getPath() const {
        if (parent == nullptr) return name.empty() ? "/" : "/" + name;
        string pp = parent->getPath();
        if (pp == "/") return "/" + name;
        return pp + "/" + name;
    }
};

// ==================== 文件系统 ====================
class FileSystem {
public:
    FileSystem(int total_blocks = 64, int block_size = 4)
        : disk_(total_blocks, block_size) {
        root_ = new FileNode("", FileType::DIRECTORY);
        current_dir_ = root_;
    }

    ~FileSystem() { destroyTree(root_); }

    void setAllocationMethod(AllocationMethod m) {
        disk_.setAllocationMethod(m);
        log("设置分配方式: " + allocMethodStr(m));
    }

    // ============ 目录操作 ============
    bool mkdir(const string& name) {
        if (findChild(name)) {
            cout << "错误: 目录 '" << name << "' 已存在\n";
            return false;
        }
        auto* dir = new FileNode(name, FileType::DIRECTORY, current_dir_);
        current_dir_->children.push_back(dir);
        log("创建目录: " + dir->getPath());
        cout << "目录 '" << name << "' 创建成功\n";
        return true;
    }

    bool rmdir(const string& name) {
        auto* child = findChild(name);
        if (!child) {
            cout << "错误: 目录 '" << name << "' 不存在\n";
            return false;
        }
        if (!child->isDirectory()) {
            cout << "错误: '" << name << "' 不是目录\n";
            return false;
        }
        if (!child->children.empty()) {
            cout << "错误: 目录 '" << name << "' 不为空\n";
            return false;
        }
        auto& children = current_dir_->children;
        children.erase(std::remove(children.begin(), children.end(), child), children.end());
        log("删除目录: " + child->getPath());
        delete child;
        cout << "目录 '" << name << "' 删除成功\n";
        return true;
    }

    bool cd(const string& path) {
        if (path == "/") {
            current_dir_ = root_;
            return true;
        }
        if (path == "..") {
            if (current_dir_->parent) current_dir_ = current_dir_->parent;
            return true;
        }
        if (path == ".") return true;

        // 绝对路径
        if (!path.empty() && path[0] == '/') {
            auto* target = resolvePath(path);
            if (target && target->isDirectory()) {
                current_dir_ = target;
                return true;
            }
            cout << "错误: 目录 '" << path << "' 不存在\n";
            return false;
        }

        // 相对路径
        auto* child = findChild(path);
        if (child && child->isDirectory()) {
            current_dir_ = child;
            return true;
        }
        cout << "错误: 目录 '" << path << "' 不存在\n";
        return false;
    }

    void ls(bool show_details = false) const {
        if (current_dir_->children.empty()) {
            cout << "(空目录)\n";
            return;
        }
        if (show_details) {
            cout << left << setw(15) << "名称" << setw(8) << "类型"
                 << setw(10) << "大小" << setw(20) << "修改时间" << "\n";
            cout << string(60, '-') << "\n";
            for (auto* c : current_dir_->children) {
                string type_str = c->isDirectory() ? "目录" : "文件";
                string size_str = c->isFile() ? to_string(c->size) + "B" : "-";
                cout << left << setw(15) << c->name << setw(8) << type_str
                     << setw(10) << size_str << setw(20) << c->modified_time << "\n";
            }
        } else {
            for (auto* c : current_dir_->children) {
                cout << (c->isDirectory() ? "[D] " : "[F] ") << c->name << "\n";
            }
        }
    }

    string pwd() const {
        string path = current_dir_->getPath();
        cout << path << "\n";
        return path;
    }

    void tree(FileNode* node = nullptr, int indent = 0) const {
        if (node == nullptr) node = root_;

        string prefix(indent * 2, ' ');
        if (node == root_) {
            cout << "/ (根目录)\n";
        } else {
            cout << prefix << "├── " << node->name
                 << (node->isDirectory() ? "/" : "") << "\n";
        }
        for (auto* c : node->children)
            tree(c, indent + 1);
    }

    // ============ 文件操作 ============
    bool create(const string& name, const string& content = "") {
        if (findChild(name)) {
            cout << "错误: 文件 '" << name << "' 已存在\n";
            return false;
        }

        int num_blocks = content.empty() ? 0 :
            ((int)content.size() + disk_.getBlockSize() - 1) / disk_.getBlockSize();

        auto allocated = disk_.allocate(num_blocks);
        if (num_blocks > 0 && allocated.empty()) {
            cout << "错误: 磁盘空间不足\n";
            return false;
        }

        auto* file = new FileNode(name, FileType::FILE_TYPE, current_dir_);
        file->size = content.size();
        file->blocks = allocated;
        file->content = content;

        if (!content.empty()) disk_.writeData(allocated, content);

        current_dir_->children.push_back(file);
        log("创建文件: " + file->getPath() + " (块: " + blocksStr(allocated) + ")");
        cout << "文件 '" << name << "' 创建成功，分配块: " << blocksStr(allocated) << "\n";
        return true;
    }

    bool remove(const string& name) {
        auto* child = findChild(name);
        if (!child) {
            cout << "错误: 文件 '" << name << "' 不存在\n";
            return false;
        }
        if (child->isDirectory()) {
            cout << "错误: '" << name << "' 是目录，请使用 rmdir\n";
            return false;
        }

        disk_.free(child->blocks);
        auto& children = current_dir_->children;
        children.erase(std::remove(children.begin(), children.end(), child), children.end());
        log("删除文件: " + child->getPath());
        delete child;
        cout << "文件 '" << name << "' 删除成功\n";
        return true;
    }

    string read(const string& name) const {
        auto* child = findChild(name);
        if (!child) {
            cout << "错误: 文件 '" << name << "' 不存在\n";
            return "";
        }
        if (child->isDirectory()) {
            cout << "错误: '" << name << "' 是目录\n";
            return "";
        }

        string content = disk_.readData(child->blocks);
        cout << "文件 '" << name << "' 内容:\n";
        cout << string(40, '-') << "\n";
        cout << content << "\n";
        cout << string(40, '-') << "\n";
        return content;
    }

    bool write(const string& name, const string& content, bool append = false) {
        auto* child = findChild(name);
        if (!child) {
            cout << "错误: 文件 '" << name << "' 不存在\n";
            return false;
        }
        if (child->isDirectory()) {
            cout << "错误: '" << name << "' 是目录\n";
            return false;
        }

        string new_content = append ? child->content + content : content;
        int new_num_blocks = new_content.empty() ? 0 :
            ((int)new_content.size() + disk_.getBlockSize() - 1) / disk_.getBlockSize();

        if (new_num_blocks > (int)child->blocks.size()) {
            // 需要更多空间，重新分配
            disk_.free(child->blocks);
            auto new_blocks = disk_.allocate(new_num_blocks);
            if (new_blocks.empty()) {
                cout << "错误: 磁盘空间不足\n";
                return false;
            }
            child->blocks = new_blocks;
        } else if (new_num_blocks < (int)child->blocks.size()) {
            // 释放多余空间
            vector<int> extra(child->blocks.begin() + new_num_blocks, child->blocks.end());
            disk_.free(extra);
            child->blocks.resize(new_num_blocks);
        }

        if (!new_content.empty()) disk_.writeData(child->blocks, new_content);

        child->content = new_content;
        child->size = new_content.size();
        child->modified_time = nowStr();

        log("写入文件: " + child->getPath());
        cout << "文件 '" << name << "' 写入成功\n";
        return true;
    }

    bool rename(const string& old_name, const string& new_name) {
        auto* child = findChild(old_name);
        if (!child) {
            cout << "错误: '" << old_name << "' 不存在\n";
            return false;
        }
        if (findChild(new_name)) {
            cout << "错误: '" << new_name << "' 已存在\n";
            return false;
        }

        string old_path = child->getPath();
        child->name = new_name;
        log("重命名: " + old_path + " -> " + child->getPath());
        cout << "'" << old_name << "' 已重命名为 '" << new_name << "'\n";
        return true;
    }

    void info(const string& name) const {
        auto* child = findChild(name);
        if (!child) {
            cout << "错误: '" << name << "' 不存在\n";
            return;
        }

        cout << "\n========================================\n";
        cout << "名称: " << child->name << "\n";
        cout << "类型: " << fileTypeStr(child->type) << "\n";
        cout << "路径: " << child->getPath() << "\n";
        cout << "创建时间: " << child->created_time << "\n";
        cout << "修改时间: " << child->modified_time << "\n";

        if (child->isFile()) {
            cout << "大小: " << child->size << " 字节\n";
            cout << "占用块: " << blocksStr(child->blocks) << "\n";
            cout << "分配方式: " << allocMethodStr(disk_.getAllocationMethod()) << "\n";
        }
        cout << "========================================\n";
    }

    void showDiskStatus() { disk_.printStatus(); }
    void showLog() const {
        cout << "\n操作日志:\n";
        cout << string(60, '=') << "\n";
        for (auto& l : log_) cout << l << "\n";
    }

    string getCurrentPath() const { return current_dir_->getPath(); }

private:
    FileNode* findChild(const string& name) const {
        for (auto* c : current_dir_->children)
            if (c->name == name) return c;
        return nullptr;
    }

    FileNode* resolvePath(const string& path) const {
        vector<string> parts;
        stringstream ss(path);
        string part;
        while (getline(ss, part, '/'))
            if (!part.empty()) parts.push_back(part);

        FileNode* current = root_;
        for (auto& p : parts) {
            bool found = false;
            for (auto* c : current->children) {
                if (c->name == p) { current = c; found = true; break; }
            }
            if (!found) return nullptr;
        }
        return current;
    }

    void destroyTree(FileNode* node) {
        for (auto* c : node->children) destroyTree(c);
        delete node;
    }

    void log(const string& msg) {
        stringstream ss;
        ss << "[" << nowStr() << "] " << msg;
        log_.push_back(ss.str());
    }

    string blocksStr(const vector<int>& blocks) const {
        string s = "[";
        for (int i = 0; i < (int)blocks.size(); i++) {
            if (i > 0) s += ", ";
            s += to_string(blocks[i]);
        }
        s += "]";
        return s;
    }

    DiskManager disk_;
    FileNode* root_;
    FileNode* current_dir_;
    vector<string> log_;
};

// ==================== 帮助信息 ====================
void printHelp() {
    cout << R"(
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
    log              - 显示操作日志
    help             - 显示帮助
    exit             - 退出
)";
}

// ==================== 交互模式 ====================
void interactiveMode() {
    FileSystem fs(64, 4);
    cout << "============================================================\n";
    cout << "      操作系统课程设计 - 文件系统模拟 (C++)\n";
    cout << "============================================================\n";
    cout << "输入 'help' 查看可用命令\n\n";

    while (true) {
        cout << fs.getCurrentPath() << "> ";
        string line;
        getline(cin, line);

        if (line.empty()) continue;

        // 解析命令
        stringstream ss(line);
        string cmd;
        ss >> cmd;

        // 收集剩余参数
        string remaining;
        getline(ss, remaining);
        // 去掉首空格
        if (!remaining.empty() && remaining[0] == ' ') remaining = remaining.substr(1);

        // 解析 args
        vector<string> args;
        {
            stringstream rs(remaining);
            string arg;
            while (getline(rs, arg, ' ')) {
                if (!arg.empty()) {
                    // 处理引号内的空格
                    if (arg.front() == '"') {
                        string combined = arg.substr(1);
                        while (getline(rs, arg, ' ')) {
                            if (arg.back() == '"') {
                                combined += " " + arg.substr(0, arg.size() - 1);
                                break;
                            }
                            combined += " " + arg;
                        }
                        args.push_back(combined);
                    } else {
                        args.push_back(arg);
                    }
                }
            }
        }

        if (cmd == "exit" || cmd == "quit") {
            cout << "退出文件系统模拟。\n";
            break;
        } else if (cmd == "help") printHelp();
        else if (cmd == "mkdir") {
            if (!args.empty()) fs.mkdir(args[0]);
            else cout << "用法: mkdir <name>\n";
        } else if (cmd == "rmdir") {
            if (!args.empty()) fs.rmdir(args[0]);
            else cout << "用法: rmdir <name>\n";
        } else if (cmd == "cd") {
            if (!args.empty()) fs.cd(args[0]);
            else cout << "用法: cd <path>\n";
        } else if (cmd == "ls") {
            bool details = !args.empty() && args[0] == "-l";
            fs.ls(details);
        } else if (cmd == "pwd") fs.pwd();
        else if (cmd == "tree") fs.tree();
        else if (cmd == "create") {
            if (!args.empty()) {
                string content = args.size() > 1 ? remaining.substr(args[0].size() + 1) : "";
                fs.create(args[0], content);
            } else cout << "用法: create <name> [content]\n";
        } else if (cmd == "delete") {
            if (!args.empty()) fs.remove(args[0]);
            else cout << "用法: delete <name>\n";
        } else if (cmd == "read") {
            if (!args.empty()) fs.read(args[0]);
            else cout << "用法: read <name>\n";
        } else if (cmd == "write") {
            if (args.size() >= 2) {
                string content = remaining.substr(args[0].size() + 1);
                fs.write(args[0], content);
            } else cout << "用法: write <name> <content>\n";
        } else if (cmd == "append") {
            if (args.size() >= 2) {
                string content = remaining.substr(args[0].size() + 1);
                fs.write(args[0], content, true);
            } else cout << "用法: append <name> <content>\n";
        } else if (cmd == "rename") {
            if (args.size() >= 2) fs.rename(args[0], args[1]);
            else cout << "用法: rename <old> <new>\n";
        } else if (cmd == "info") {
            if (!args.empty()) fs.info(args[0]);
            else cout << "用法: info <name>\n";
        } else if (cmd == "method") {
            if (!args.empty()) {
                if (args[0] == "contiguous" || args[0] == "c")
                    fs.setAllocationMethod(AllocationMethod::CONTIGUOUS);
                else if (args[0] == "linked" || args[0] == "l")
                    fs.setAllocationMethod(AllocationMethod::LINKED);
                else if (args[0] == "indexed" || args[0] == "i")
                    fs.setAllocationMethod(AllocationMethod::INDEXED);
                else cout << "无效分配方式: " << args[0]
                          << "，可选: contiguous, linked, indexed\n";
            } else cout << "用法: method <contiguous|linked|indexed>\n";
        } else if (cmd == "disk") fs.showDiskStatus();
        else if (cmd == "log") fs.showLog();
        else cout << "未知命令: " << cmd << "，输入 'help' 查看帮助\n";
    }
}

// ==================== 演示模式 ====================
void demoMode() {
    cout << "\n============================================================\n";
    cout << "文件系统演示\n";
    cout << "============================================================\n";

    FileSystem fs(64, 4);

    cout << "\n--- 创建目录结构 ---\n";
    fs.mkdir("docs");
    fs.mkdir("images");
    fs.cd("docs");
    fs.mkdir("work");
    fs.mkdir("personal");
    fs.cd("/");

    cout << "\n--- 创建文件 ---\n";
    fs.create("readme.txt", "这是一个文件系统模拟程序");
    fs.create("config.ini", "version=1.0\nmode=demo");

    fs.cd("docs/work");
    fs.create("report.txt", "操作系统课程设计报告\n作者: 学生");
    fs.cd("/");

    cout << "\n--- 目录结构 ---\n";
    fs.tree();

    cout << "\n--- 读取文件 ---\n";
    fs.read("readme.txt");

    cout << "\n--- 追加内容 ---\n";
    fs.write("readme.txt", "\n可以模拟文件操作", true);
    fs.read("readme.txt");

    cout << "\n--- 磁盘状态 ---\n";
    fs.showDiskStatus();

    cout << "\n--- 演示不同分配方式 ---\n";
    fs.setAllocationMethod(AllocationMethod::LINKED);
    fs.create("linked_file.txt", "使用链接分配方式的文件");

    fs.setAllocationMethod(AllocationMethod::INDEXED);
    fs.create("indexed_file.txt", "使用索引分配方式的文件");

    cout << "\n--- 磁盘状态 ---\n";
    fs.showDiskStatus();

    cout << "\n--- 操作日志 ---\n";
    fs.showLog();
}

// ==================== 主程序 ====================
int main() {
#ifdef _WIN32
    system("chcp 65001 > nul");
#endif
    cout << "============================================================\n";
    cout << "      操作系统课程设计 - 文件系统模拟 (C++)\n";
    cout << "============================================================\n";

    while (true) {
        cout << "\n请选择模式:\n";
        cout << "  1. 交互式命令行模式\n";
        cout << "  2. 演示模式\n";
        cout << "  0. 退出\n";

        string choice;
        cout << "\n请输入选项: ";
        getline(cin, choice);

        if (choice == "0") {
            cout << "\n程序已退出。\n";
            break;
        } else if (choice == "1") interactiveMode();
        else if (choice == "2") demoMode();
        else cout << "无效选项，请重新输入。\n";
    }
    return 0;
}
