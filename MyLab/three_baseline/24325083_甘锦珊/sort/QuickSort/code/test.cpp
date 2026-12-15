#include "QuickSort.h"
#include "QuickSort_ext.h"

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
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i != 0) {
            s += ", ";
        }
        s += std::to_string(v[i]);
    }
    s += "]";
    return s;
}

// 对 C 数组执行排序（左闭右闭区间 [0, n-1]），n <= 1 时无需排序。
void SortInPlace(int* a, int n, bool use_median)
{
    if (n <= 1) {
        return;
    }
    if (use_median) {
        QuickSortMedian(a, 0, n - 1);
    } else {
        QuickSort(a, 0, n - 1);
    }
}

// 小数组正确性：给定原始数组与手写期望，两种版本都要得到期望结果。
void CheckCase(const std::string& name, std::vector<int> input,
               const std::vector<int>& expected)
{
    for (int variant = 0; variant < 2; ++variant) {
        bool use_median = (variant == 1);
        std::vector<int> work = input;
        SortInPlace(work.data(), static_cast<int>(work.size()), use_median);
        const std::string suffix = use_median ? " [median]" : " [basic]";
        Check(work == expected, name + suffix,
              "got " + Join(work) + " want " + Join(expected));
    }
}

// 大数组正确性：用 std::sort 生成期望，再比对两种版本的结果。
void CheckLarge(const std::string& name, const std::vector<int>& input)
{
    std::vector<int> expected = input;
    std::sort(expected.begin(), expected.end());
    for (int variant = 0; variant < 2; ++variant) {
        bool use_median = (variant == 1);
        std::vector<int> work = input;
        SortInPlace(work.data(), static_cast<int>(work.size()), use_median);
        const std::string suffix = use_median ? " [median]" : " [basic]";
        Check(work == expected, name + suffix,
              "n=" + std::to_string(input.size()) + " 与 std::sort 结果一致");
    }
}

// 统计某一版本排序 a 时的元素比较次数。
long long CountComparisons(std::vector<int> a, bool use_median)
{
    CompareCount = 0;
    SortInPlace(a.data(), static_cast<int>(a.size()), use_median);
    return CompareCount;
}

void RunComparison(const std::string& name, const std::vector<int>& input)
{
    long long basic = CountComparisons(input, false);
    long long median = CountComparisons(input, true);
    double ratio = basic > 0 ? static_cast<double>(basic) / static_cast<double>(median) : 0.0;
    std::cout << "CMP   " << name << "  n=" << input.size()
              << "  basic=" << basic
              << "  median=" << median
              << "  basic/median=" << ratio << "\n";
}

}  // namespace

int main()
{
#ifdef _WIN32
    // Windows 控制台默认按 GBK 解码，这里把输出代码页切到 UTF-8，
    // 让中文标题和 PASS 说明在 cmd / PowerShell 下正常显示，退出时恢复原代码页。
    ConsoleUtf8Guard console_guard;
#endif
    std::cout.setf(std::ios::boolalpha);

    // ---------- 第一类：正确性 ----------
    std::cout << "==== 正确性测试 ====\n";

    // 空数组：无元素，排序后仍为空。
    CheckCase("empty", {}, {});

    // 单元素：原样返回。
    CheckCase("single", {42}, {42});

    // 已有序：不应被破坏。
    CheckCase("sorted", {1, 2, 3, 4, 5}, {1, 2, 3, 4, 5});

    // 逆序：需反转成升序。
    CheckCase("reverse", {5, 4, 3, 2, 1}, {1, 2, 3, 4, 5});

    // 重复元素：含多个相等关键字的块。
    CheckCase("duplicates", {3, 1, 3, 2, 1, 3, 2}, {1, 1, 2, 2, 3, 3, 3});

    // 全相等：所有元素相同。
    CheckCase("all-equal", {7, 7, 7, 7, 7}, {7, 7, 7, 7, 7});

    // 含负数与零的手写样例。
    CheckCase("mixed-sign", {0, -3, 5, -1, 4, -3}, {-3, -3, -1, 0, 4, 5});

    // 双元素（升 / 降各一）。
    CheckCase("two-asc", {1, 2}, {1, 2});
    CheckCase("two-desc", {2, 1}, {1, 2});

    // 随机数组（固定种子，结果可复现）——手写期望无从谈起，但小规模直接
    // 用 std::sort 作为预言机；这里 n=50 仍属“小数组”，单独命名为 random-small。
    {
        std::mt19937 rng(12345);
        std::uniform_int_distribution<int> dist(-100, 100);
        std::vector<int> input(50);
        for (int& x : input) {
            x = dist(rng);
        }
        CheckLarge("random-small", input);
    }

    // 大数组：n = 100000，随机，期望由 std::sort 产生。
    {
        std::mt19937 rng(20231214);
        std::uniform_int_distribution<int> dist(-1000000, 1000000);
        std::vector<int> input(100000);
        for (int& x : input) {
            x = dist(rng);
        }
        CheckLarge("large-random", input);
    }

    // ---------- 第二类：优化前后比较次数对比 ----------
    std::cout << "\n==== 比较次数对比（基础版 vs 三数取中）====\n";

    const int cmp_n = 2000;  // 控制规模：基础版在有序/逆序下是 O(n^2)

    std::vector<int> sorted_arr(cmp_n);
    for (int i = 0; i < cmp_n; ++i) {
        sorted_arr[i] = i;
    }
    std::vector<int> reverse_arr(sorted_arr.rbegin(), sorted_arr.rend());

    std::vector<int> random_arr(cmp_n);
    {
        std::mt19937 rng(777);
        std::uniform_int_distribution<int> dist(-1000000, 1000000);
        for (int& x : random_arr) {
            x = dist(rng);
        }
    }

    RunComparison("sorted", sorted_arr);
    RunComparison("reverse", reverse_arr);
    RunComparison("random", random_arr);

    // ---------- 汇总 ----------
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