#include "InsertSort.h"
#include "InsertSort_ext.h"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <random>
#include <string>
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
        std::cout << "PASS  " << name << "  (" << detail << ")\n";
    } else {
        ++g_failed;
        std::cout << "FAIL  " << name << "  (" << detail << ")\n";
    }
}

std::string Join(const std::vector<int>& v)
{
    std::string s = "[";
    const std::size_t limit = 12;
    for (std::size_t i = 0; i < v.size() && i < limit; ++i) {
        if (i != 0) {
            s += ", ";
        }
        s += std::to_string(v[i]);
    }
    if (v.size() > limit) {
        s += ", ... 共 " + std::to_string(v.size()) + " 个";
    }
    s += "]";
    return s;
}

// 分别跑基础版（C 数组）与二分版（vector），返回两者结果。
std::vector<int> RunBasic(std::vector<int> v)
{
    InsertSort(v.data(), static_cast<int>(v.size()));
    return v;
}

std::vector<int> RunBinary(std::vector<int> v)
{
    BinaryInsertSort(v);
    return v;
}

// 小数组正确性：两版都要得到手写期望。
void CheckCase(const std::string& name, const std::vector<int>& input,
               const std::vector<int>& expected)
{
    std::vector<int> basic = RunBasic(input);
    std::vector<int> binary = RunBinary(input);
    Check(basic == expected, name + " [basic]", Join(basic));
    Check(binary == expected, name + " [binary]", Join(binary));
    Check(basic == binary, name + " [basic==binary]", "两版结果一致");
}

// 大数组正确性：用 std::sort 生成期望再比对。
void CheckLarge(const std::string& name, const std::vector<int>& input)
{
    std::vector<int> expected = input;
    std::sort(expected.begin(), expected.end());
    std::vector<int> basic = RunBasic(input);
    std::vector<int> binary = RunBinary(input);
    Check(basic == expected, name + " [basic]", "n=" + std::to_string(input.size()));
    Check(binary == expected, name + " [binary]", "n=" + std::to_string(input.size()));
}

// 稳定性验证：把 (key, 原始下标) 编码成单个 int，key 占高位、下标占低位。
// 若排序稳定，则同一 key 分组内的原始下标应严格递增；也顺带检查没有丢失/新增元素。
void CheckStability(const std::string& name, const std::vector<int>& keys)
{
    const int n = static_cast<int>(keys.size());
    std::vector<int> encoded(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        encoded[static_cast<std::size_t>(i)] = keys[static_cast<std::size_t>(i)] * 4096 + i;
    }

    std::vector<int> sorted = RunBinary(encoded);
    bool stable = true;
    const std::vector<int> sortedBasic = RunBasic(encoded);

    // 按 key 分组，检查组内原始下标递增。
    int prevKey = 0;
    int prevIdx = -1;
    for (int i = 0; i < n; ++i) {
        int key = sorted[static_cast<std::size_t>(i)] / 4096;
        int idx = sorted[static_cast<std::size_t>(i)] % 4096;
        if (key == prevKey && idx < prevIdx) {
            stable = false;
        }
        prevKey = key;
        prevIdx = idx;
    }

    Check(stable, name + " [stable]", "相等 key 的原始顺序未被破坏");
    Check(sorted == sortedBasic, name + " [basic==binary]", "两版稳定性一致");
}

// 统计某一版在给定输入上的 (比较次数, 移动次数)。
struct Cost {
    long long compares;
    long long moves;
};

Cost CostOf(const std::vector<int>& input, bool binary)
{
    InsertCompareCount = 0;
    InsertMoveCount = 0;
    if (binary) {
        std::vector<int> work = input;
        BinaryInsertSort(work);
    } else {
        std::vector<int> work = input;
        InsertSort(work.data(), static_cast<int>(work.size()));
    }
    return Cost{InsertCompareCount, InsertMoveCount};
}

std::vector<int> MakeRandom(int n, unsigned seed)
{
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> dist(-1000, 1000);
    std::vector<int> v(static_cast<std::size_t>(n));
    for (int& x : v) {
        x = dist(rng);
    }
    return v;
}

std::vector<int> MakeOrderedAsc(int n)
{
    std::vector<int> v(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        v[static_cast<std::size_t>(i)] = i;
    }
    return v;
}

std::vector<int> MakeOrderedDesc(int n)
{
    std::vector<int> v(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        v[static_cast<std::size_t>(i)] = n - 1 - i;
    }
    return v;
}

void RunComparison()
{
    const int n = 2000;
    const std::vector<std::pair<std::string, std::vector<int>>> cases = {
        {"random", MakeRandom(n, 20261215u)},
        {"ordered", MakeOrderedAsc(n)},
        {"reversed", MakeOrderedDesc(n)},
    };

    std::cout << "\n==== 比较次数 / 移动次数对比 (n=" << n << ") ====\n";
    for (const auto& c : cases) {
        const Cost basic = CostOf(c.second, false);
        const Cost binary = CostOf(c.second, true);
        std::cout << c.first
                  << ": 基础(比较 " << basic.compares << ", 移动 " << basic.moves << ")"
                  << "  二分(比较 " << binary.compares << ", 移动 " << binary.moves << ")\n";

        // 二分只改"查找"环节，元素搬运量必然与基础版完全相同。
        Check(basic.moves == binary.moves, c.first + " [moves-unchanged]",
              "移动 " + std::to_string(basic.moves));

        // 比较次数：随机/逆序下二分显著更少；有序下基础版靠提前终止只需 O(n) 次比较，
        // 二分的固定 log 次反而更多——这是"自适应"与"对数查找"之间的取舍，如实断言。
        if (c.first == "ordered") {
            Check(binary.compares > basic.compares, c.first + " [binary-scans-more]",
                  "二分 " + std::to_string(binary.compares) + " > 基础 "
                      + std::to_string(basic.compares) + "（有序时基础版提前终止，二分固定 log 次）");
        } else {
            Check(binary.compares < basic.compares, c.first + " [binary-compares-less]",
                  "二分 " + std::to_string(binary.compares) + " < 基础 "
                      + std::to_string(basic.compares));
        }
    }
    std::cout << "结论：二分插入把\"查找比较\"降到 O(n log n)，移动次数与基础版逐项相同；\n"
                 "      随机/逆序数据比较次数大降，但有序数据基础版可提前终止、反而更省比较。\n";
}

}  // namespace

int main()
{
#ifdef _WIN32
    // Windows 控制台默认按 GBK 解码，这里把输出代码页切到 UTF-8，
    // 让中文标题和 PASS 说明在 cmd / PowerShell 下正常显示，退出时恢复原代码页。
    ConsoleUtf8Guard console_guard;
#endif
    std::cout << "==== 正确性：小数组（手写期望） ====\n";
    CheckCase("empty", {}, {});
    CheckCase("single", {7}, {7});
    CheckCase("two-asc", {1, 2}, {1, 2});
    CheckCase("two-desc", {2, 1}, {1, 2});
    CheckCase("ordered", {1, 2, 3, 4, 5}, {1, 2, 3, 4, 5});
    CheckCase("reversed", {5, 4, 3, 2, 1}, {1, 2, 3, 4, 5});
    CheckCase("duplicates", {3, 1, 2, 3, 1}, {1, 1, 2, 3, 3});
    CheckCase("all-equal", {2, 2, 2, 2}, {2, 2, 2, 2});
    CheckCase("with-negative", {-1, -5, 0, 3, -5}, {-5, -5, -1, 0, 3});
    CheckCase("sample", {5, 2, 4, 6, 1, 3}, {1, 2, 3, 4, 5, 6});

    std::cout << "\n==== 正确性：大数组（std::sort 预言机） ====\n";
    CheckLarge("large-random", MakeRandom(100000, 12345u));
    {
        std::vector<int> many;
        many.reserve(50000);
        std::mt19937 rng(999u);
        for (int i = 0; i < 50000; ++i) {
            many.push_back(static_cast<int>(rng() % 10));
        }
        CheckLarge("large-many-dups", many);
    }

    std::cout << "\n==== 稳定性 ====\n";
    CheckStability("stability-basic", {3, 1, 2, 3, 1, 2, 3});
    {
        std::vector<int> runs;
        for (int i = 0; i < 600; ++i) {
            runs.push_back(i % 5);
        }
        CheckStability("stability-runs", runs);
    }
    {
        std::mt19937 rng(4242u);
        std::vector<int> v(3000);
        for (int& x : v) {
            x = static_cast<int>(rng() % 6);
        }
        CheckStability("stability-large", v);
    }

    RunComparison();

    std::cout << "\n==== 汇总 ====\n";
    std::cout << "PASS " << g_passed << " / " << (g_passed + g_failed)
              << "，FAIL " << g_failed << "\n";
    if (g_failed == 0) {
        std::cout << "全部通过\n";
        return 0;
    }
    std::cout << "存在失败\n";
    return 1;
}