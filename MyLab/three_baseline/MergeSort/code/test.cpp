#include "MergeSort.h"
#include "MergeSort_ext.h"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
// 直接声明控制台代码页 API，避免 <windows.h> 在 using namespace std 下与 std::byte 冲突。
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int code_page);
extern "C" __declspec(dllimport) unsigned int __stdcall GetConsoleOutputCP(void);

// 进入时切到 UTF-8 输出代码页，退出时恢复原代码页。
struct ConsoleUtf8Guard {
    unsigned int old_code_page;
    ConsoleUtf8Guard() : old_code_page(GetConsoleOutputCP()) { SetConsoleOutputCP(65001u); }
    ~ConsoleUtf8Guard() {
        std::cout.flush();
        if (old_code_page != 0) { SetConsoleOutputCP(old_code_page); }
    }
};
#endif

namespace {

int g_failed = 0;
int g_passed = 0;

void Check(bool condition, const std::string& name, const std::string& detail)
{
    if (condition) {
        ++g_passed;
        std::cout << "PASS  " << name << "\n";
    } else {
        ++g_failed;
        std::cout << "FAIL  " << name << "  (" << detail << ")\n";
    }
}

// 把 vector 拼成字符串；元素太多时只取前后若干项，避免刷屏。
std::string Join(const std::vector<int>& v)
{
    const std::size_t kMaxShow = 12;
    std::string s = "[";
    std::size_t show = v.size() < kMaxShow ? v.size() : kMaxShow;
    for (std::size_t i = 0; i < show; ++i) {
        if (i != 0) {
            s += ", ";
        }
        s += std::to_string(v[i]);
    }
    if (v.size() > kMaxShow) {
        s += ", ... (" + std::to_string(v.size()) + " 项)";
    }
    s += "]";
    return s;
}

// 由 vector 构造链表，返回头节点。
ListNode *BuildList(const std::vector<int>& input)
{
    ListNode *head = nullptr;
    ListNode **tail = &head;
    for (int x : input) {
        *tail = new ListNode(x);
        tail = &(*tail)->next;
    }
    return head;
}

// 把链表内容读成 vector，便于与数组版结果比对。
std::vector<int> ListToVector(ListNode *head)
{
    std::vector<int> out;
    for (ListNode *p = head; p != nullptr; p = p->next) {
        out.push_back(p->val);
    }
    return out;
}

// 释放整条链表。
void FreeList(ListNode *head)
{
    while (head != nullptr) {
        ListNode *next = head->next;
        delete head;
        head = next;
    }
}

// 对数组版做原地排序（空输入时 front >= end，直接返回）。
void SortVector(std::vector<int>& v)
{
    int n = static_cast<int>(v.size());
    MergeSort(v, 0, n - 1);
}

// 同一组输入分别用数组版和链表版排序，都要等于期望，且两版结果互相一致。
void RunBoth(const std::string& name, const std::vector<int>& input,
             const std::vector<int>& expected)
{
    std::vector<int> arr = input;
    SortVector(arr);
    Check(arr == expected, name + " [array]",
          "got " + Join(arr) + " want " + Join(expected));

    ListNode *sorted = mergeSortList(BuildList(input));
    std::vector<int> listed = ListToVector(sorted);
    Check(listed == expected, name + " [list]",
          "got " + Join(listed) + " want " + Join(expected));
    Check(listed == arr, name + " [list==array]",
          "链" + Join(listed) + " vs 数组 " + Join(arr));
    FreeList(sorted);
}

// 大数组：期望由 std::sort 生成。
void RunLarge(const std::string& name, const std::vector<int>& input)
{
    std::vector<int> expected = input;
    std::sort(expected.begin(), expected.end());
    RunBoth(name, input, expected);
}

// 稳定性专项：用原节点指针作为身份，排序后同一取值的分组内，
// 原创建顺序必须保持；同时验证所有原节点指针都还在（说明排序没有新建节点，
// 额外空间只是常数个指针）。
void CheckStability(const std::string& name, const std::vector<int>& input)
{
    // 记录每个节点与其原始下标。
    std::vector<ListNode *> original;
    std::vector<int> original_index;
    ListNode *head = nullptr;
    ListNode **tail = &head;
    for (std::size_t idx = 0; idx < input.size(); ++idx) {
        ListNode *node = new ListNode(input[idx]);
        original.push_back(node);
        original_index.push_back(static_cast<int>(idx));
        *tail = node;
        tail = &node->next;
    }

    ListNode *sorted = mergeSortList(head);
    std::vector<int> listed = ListToVector(sorted);

    // 生成 节点指针 -> 原始下标 的映射。
    std::unordered_map<ListNode *, int> index_of;
    for (std::size_t i = 0; i < original.size(); ++i) {
        index_of[original[i]] = original_index[i];
    }

    // 检查非递减，并检查同一取值的分组内原始下标严格递增（等价于稳定）。
    bool stable = true;
    std::vector<int> seen_index;
    for (ListNode *p = sorted; p != nullptr; p = p->next) {
        seen_index.push_back(index_of[p]);
    }
    for (std::size_t i = 1; i < listed.size(); ++i) {
        if (listed[i - 1] > listed[i]) {
            stable = false;  // 未排序：违反非递减
        }
    }
    // 逐个取值分组检查原始下标递增。
    std::size_t start = 0;
    while (start < listed.size()) {
        std::size_t end = start;
        while (end + 1 < listed.size() && listed[end + 1] == listed[start]) {
            ++end;
        }
        for (std::size_t k = start + 1; k <= end; ++k) {
            if (seen_index[k - 1] >= seen_index[k]) {
                stable = false;  // 等值元素相对顺序被破坏
            }
        }
        start = end + 1;
    }
    Check(stable, name + " [stable]",
          "排序 " + Join(listed) + "，等值分组内原顺序保持");

    // O(1) 辅助空间佐证：排序后节点指针集合与排序前完全相同 —— 没有新建节点。
    std::unordered_set<ListNode *> before(original.begin(), original.end());
    bool same_nodes = true;
    std::size_t count = 0;
    for (ListNode *p = sorted; p != nullptr; p = p->next) {
        ++count;
        if (before.count(p) == 0) {
            same_nodes = false;  // 出现了排序前没有的节点（即被新建）
        }
    }
    Check(same_nodes && count == original.size(), name + " [no-new-node]",
          "排序后仍是原来那 " + std::to_string(count) + " 个节点，未新建节点");

    FreeList(sorted);
}

}  // namespace

int main()
{
#ifdef _WIN32
    // Windows 控制台默认按 GBK 解码，这里把输出代码页切到 UTF-8，
    // 让中文标题和 PASS 说明在 cmd / PowerShell 下正常显示，退出时恢复原代码页。
    ConsoleUtf8Guard console_guard;
#endif
    std::cout << "==== 正确性测试（数组版 + 链表版）====\n";

    // 小数组全部手写期望。
    RunBoth("empty", {}, {});
    RunBoth("single", {42}, {42});
    RunBoth("sorted", {1, 2, 3, 4, 5}, {1, 2, 3, 4, 5});
    RunBoth("reverse", {5, 4, 3, 2, 1}, {1, 2, 3, 4, 5});
    RunBoth("duplicates", {3, 1, 3, 2, 1, 3, 2}, {1, 1, 2, 2, 3, 3, 3});
    RunBoth("all-equal", {7, 7, 7, 7, 7}, {7, 7, 7, 7, 7});
    RunBoth("mixed-sign", {0, -3, 5, -1, 4, -3}, {-3, -3, -1, 0, 4, 5});
    RunBoth("two-asc", {1, 2}, {1, 2});
    RunBoth("two-desc", {2, 1}, {1, 2});
    RunBoth("mutual-merge", {4, 1, 3, 2, 8, 6, 7, 5},
            {1, 2, 3, 4, 5, 6, 7, 8});

    // 随机大数组：std::sort 作预言机。
    {
        std::mt19937 rng(20231214);
        std::uniform_int_distribution<int> dist(-1000000, 1000000);
        std::vector<int> input(100000);
        for (int& x : input) {
            x = dist(rng);
        }
        RunLarge("large-random", input);
    }
    // 大数组但取值域很小，制造大量重复，顺便压一下稳定性路径。
    {
        std::mt19937 rng(99);
        std::uniform_int_distribution<int> dist(0, 9);
        std::vector<int> input(100000);
        for (int& x : input) {
            x = dist(rng);
        }
        RunLarge("large-many-dups", input);
    }

    std::cout << "\n==== 稳定性专项（链表版）====\n";
    CheckStability("stability-basic", {2, 1, 2, 1, 2, 1});
    CheckStability("stability-runs", {5, 3, 5, 3, 5, 3, 4, 4, 3, 5});
    {
        // 中等规模、大量重复，验证稳定性在更大输入下仍成立。
        std::mt19937 rng(2024);
        std::uniform_int_distribution<int> dist(0, 4);
        std::vector<int> input(5000);
        for (int& x : input) {
            x = dist(rng);
        }
        CheckStability("stability-large", input);
    }

    std::cout << "\n==== 空间复杂度对比 ====\n";
    std::cout << "数组版 MergeSort：递归划分 O(log n) 栈 + Merge 每次申请与合并区间等长的\n"
              << "  辅助数组，最上层一次就 O(n)，峰值额外空间 O(n)。\n";
    std::cout << "链表版 mergeSortList：自底向上，只用 Split/MergeTwo 里几个指针变量，\n"
              << "  全程只改 next，不新建节点、无递归栈，额外空间 O(1)（上面 no-new-node 已佐证）。\n";

    std::cout << "\n==== 汇总 ====\n";
    std::cout << "PASS " << g_passed << " / " << (g_passed + g_failed)
              << "，FAIL " << g_failed << "\n";
    if (g_failed != 0) {
        std::cout << "存在失败用例\n";
        return 1;
    }
    std::cout << "全部通过\n";
    return 0;
}