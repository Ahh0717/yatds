#include "ordered_search.h"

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

using yatds::search::ordered::BinarySearch;
using yatds::search::ordered::FibonacciSearch;
using yatds::search::ordered::InterpolationSearch;
using yatds::search::ordered::SearchResult;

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

std::string Join(const std::vector<int>& v)
{
    const std::size_t kMaxShow = 16;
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

// 三个算法各自对同一输入求一次结果。
struct Triple {
    SearchResult bin;
    SearchResult interp;
    SearchResult fib;
};

Triple RunAll(const std::vector<int>& data, int key)
{
    return {BinarySearch(data, key), InterpolationSearch(data, key), FibonacciSearch(data, key)};
}

// 正确性：命中/未命中与下标。exactIndex >= 0 时要求下标恰好相等，
// exactIndex < 0 时只要求 data[index] == key（重复元素下标可能因算法而异）。
void ExpectFind(const std::string& name, const std::vector<int>& data, int key,
                bool expectFound, int exactIndex)
{
    Triple t = RunAll(data, key);
    const auto& results = {std::make_pair(std::string("bin"), t.bin),
                           std::make_pair(std::string("interp"), t.interp),
                           std::make_pair(std::string("fib"), t.fib)};
    for (const auto& item : results) {
        const std::string who = name + " [" + item.first + "] key=" + std::to_string(key);
        const SearchResult& r = item.second;
        if (!expectFound) {
            Check(!r.found, who, "期望未命中，实际命中 index=" + std::to_string(r.index));
            continue;
        }
        if (!r.found) {
            Check(false, who, "期望命中，实际未命中");
            continue;
        }
        if (exactIndex >= 0) {
            Check(r.index == static_cast<size_t>(exactIndex), who,
                  "期望 index=" + std::to_string(exactIndex) +
                      "，实际 " + std::to_string(r.index) + "（数据 " + Join(data) + "）");
        } else {
            Check(r.index < data.size() && data[r.index] == key, who,
                  "命中的下标处值应为 " + std::to_string(key) + "，实际 index=" +
                      std::to_string(r.index));
        }
    }
}

// 比较次数对拍：三个算法一次跑完，分别与手算值比对。
void ExpectComp(const std::string& name, const std::vector<int>& data, int key,
                int expBin, int expInterp, int expFib)
{
    Triple t = RunAll(data, key);
    const std::string base = name + " key=" + std::to_string(key) + " 数据 " + Join(data);
    Check(t.bin.comparisons == expBin, base + " [bin 比较次数]",
          "期望 " + std::to_string(expBin) + "，实际 " + std::to_string(t.bin.comparisons));
    Check(t.interp.comparisons == expInterp, base + " [interp 比较次数]",
          "期望 " + std::to_string(expInterp) + "，实际 " + std::to_string(t.interp.comparisons));
    Check(t.fib.comparisons == expFib, base + " [fib 比较次数]",
          "期望 " + std::to_string(expFib) + "，实际 " + std::to_string(t.fib.comparisons));
}

// 线性参考：判断 key 是否真的存在（用于随机对拍，独立于被测算法）。
bool LinearContains(const std::vector<int>& data, int key)
{
    for (int x : data) {
        if (x == key) {
            return true;
        }
    }
    return false;
}

}  // namespace

int main()
{
#ifdef _WIN32
    // Windows 控制台默认按 GBK 解码，这里把输出代码页切到 UTF-8，
    // 让中文标题和 PASS 说明在 cmd / PowerShell 下正常显示，退出时恢复原代码页。
    ConsoleUtf8Guard console_guard;
#endif
    // ===================== 第一类：正确性 =====================
    std::cout << "==== 正确性测试 ====\n";

    // 空数组：任意 key 都未命中。
    ExpectFind("empty", {}, 0, false, -1);
    ExpectFind("empty", {}, 42, false, -1);
    ExpectFind("empty", {}, -7, false, -1);

    // 单元素：命中 / 下方 / 上方。
    ExpectFind("single", {42}, 42, true, 0);
    ExpectFind("single", {42}, 41, false, -1);
    ExpectFind("single", {42}, 43, false, -1);

    // 有序数组命中各位置。
    const std::vector<int> a = {1, 3, 5, 7, 9};
    ExpectFind("odd-present", a, 1, true, 0);
    ExpectFind("odd-present", a, 5, true, 2);
    ExpectFind("odd-present", a, 9, true, 4);

    // 未命中：区间内 / 两端之外。
    ExpectFind("odd-absent", a, 0, false, -1);
    ExpectFind("odd-absent", a, 4, false, -1);
    ExpectFind("odd-absent", a, 10, false, -1);

    // 重复元素：只要求命中且下标处值为 key（不同算法可能停在不同副本）。
    const std::vector<int> dup = {2, 2, 2, 2, 2};
    ExpectFind("all-equal", dup, 2, true, -1);
    ExpectFind("all-equal", dup, 1, false, -1);
    ExpectFind("all-equal", dup, 3, false, -1);

    const std::vector<int> dup2 = {1, 2, 2, 2, 4, 4, 5};
    ExpectFind("dups", dup2, 2, true, -1);
    ExpectFind("dups", dup2, 4, true, -1);
    ExpectFind("dups", dup2, 3, false, -1);

    // 偶数长度、target 在两端。
    const std::vector<int> even = {10, 20, 30, 40};
    ExpectFind("even-ends", even, 10, true, 0);
    ExpectFind("even-ends", even, 40, true, 3);
    ExpectFind("even-ends", even, 25, false, -1);

    // ===================== 第二类：比较次数手算对拍 =====================
    std::cout << "\n==== 比较次数手算对拍 ====\n";

    // 空数组：三个算法都不做比较。
    ExpectComp("comp-empty", {}, 1, 0, 0, 0);

    // 单元素 [42]。
    ExpectComp("comp-single", {42}, 42, 1, 1, 1);   // 都一次命中
    ExpectComp("comp-single", {42}, 41, 1, 0, 1);   // 插值：key<最小，0 次
    ExpectComp("comp-single", {42}, 43, 1, 0, 1);   // 插值：key>最大，0 次

    // [1,3,5,7,9] 手推：
    //   key=5(中) fib: 探 index1(3)<5 → 探 index2(5) 命中，2 次
    //   key=1(首) fib: 探 index1(3)>1 → 探 index0(1) 命中，2 次
    //   key=9(尾) fib: 探 1,2,3 后剩尾元素补查，共 4 次
    ExpectComp("comp-odd", a, 5, 1, 1, 2);
    ExpectComp("comp-odd", a, 1, 2, 1, 2);
    ExpectComp("comp-odd", a, 9, 3, 1, 4);
    ExpectComp("comp-odd", a, 0, 2, 0, 3);   // 插值：key<最小，0 次
    ExpectComp("comp-odd", a, 10, 3, 0, 4);  // 插值：key>最大，0 次
    ExpectComp("comp-odd", a, 4, 3, 1, 3);

    // [10,20,30,40,50] 等距，插值一次命中，最能体现比例估算优势。
    const std::vector<int> b = {10, 20, 30, 40, 50};
    ExpectComp("comp-uniform", b, 30, 1, 1, 2);
    ExpectComp("comp-uniform", b, 10, 2, 1, 2);
    ExpectComp("comp-uniform", b, 50, 3, 1, 4);
    ExpectComp("comp-uniform", b, 25, 3, 1, 3);
    ExpectComp("comp-uniform", b, 5, 2, 0, 3);
    ExpectComp("comp-uniform", b, 55, 3, 0, 4);

    // 全相等 [2,2,2,2,2]，插值走"端点相等"分支一次命中，避免除零。
    ExpectComp("comp-equal", dup, 2, 1, 1, 1);

    // ===================== 第三类：随机对拍（正确性兜底）=====================
    std::cout << "\n==== 随机对拍（与线性参考比对）====\n";
    {
        std::mt19937 rng(20231215);
        std::uniform_int_distribution<int> sizeDist(0, 40);
        std::uniform_int_distribution<int> valDist(0, 10);
        std::uniform_int_distribution<int> keyDist(0, 12);
        int mismatches = 0;
        for (int iter = 0; iter < 3000; ++iter) {
            int n = sizeDist(rng);
            std::vector<int> data(n);
            for (int& x : data) {
                x = valDist(rng);
            }
            std::sort(data.begin(), data.end());
            int key = keyDist(rng);
            bool want = LinearContains(data, key);
            Triple t = RunAll(data, key);
            const SearchResult* rs[3] = {&t.bin, &t.interp, &t.fib};
            for (const SearchResult* r : rs) {
                if (r->found != want ||
                    (r->found && (r->index >= data.size() || data[r->index] != key))) {
                    ++mismatches;
                }
            }
        }
        Check(mismatches == 0, "random-crosscheck",
              "3000 组随机数组×key，三算法与线性参考应完全一致，不一致次数=" +
                  std::to_string(mismatches));
    }

    // ===================== 第四类：均匀 vs 非均匀 比较次数对比 =====================
    std::cout << "\n==== 三种查找：均匀 / 非均匀数据比较次数对比 ====\n";
    {
        const int n = 20000;
        const int stride = 97;  // 抽样的查询间隔

        // 均匀：等差 0,1,2,...
        std::vector<int> uniform(n);
        for (int i = 0; i < n; ++i) {
            uniform[i] = i;
        }
        // 非均匀：二次增长 0,1,4,9,...，密度两端差异大，插值探针会失准。
        std::vector<int> skewed(n);
        for (int i = 0; i < n; ++i) {
            skewed[i] = i * i;
        }

        auto average = [](const std::vector<int>& data, int strideStep,
                          SearchResult (*fn)(const std::vector<int>&, int),
                          const std::string& label) {
            long long total = 0;
            long long queries = 0;
            for (int i = 0; i < static_cast<int>(data.size()); i += strideStep) {
                SearchResult r = fn(data, data[i]);  // 查询存在元素
                total += r.comparisons;
                ++queries;
            }
            double avg = queries > 0 ? static_cast<double>(total) / queries : 0.0;
            std::cout << "  " << label << " 平均比较次数 = " << avg
                      << "  (共 " << queries << " 次查询)\n";
            return avg;
        };

        std::cout << "均匀数据 (0..n-1)：\n";
        double uBin = average(uniform, stride, BinarySearch, "二分  ");
        double uInt = average(uniform, stride, InterpolationSearch, "插值  ");
        double uFib = average(uniform, stride, FibonacciSearch, "斐波那契");
        std::cout << "非均匀数据 (i^2)：\n";
        double sBin = average(skewed, stride, BinarySearch, "二分  ");
        double sInt = average(skewed, stride, InterpolationSearch, "插值  ");
        double sFib = average(skewed, stride, FibonacciSearch, "斐波那契");

        // 稳健的定性断言：均匀数据下插值应明显优于二分。
        Check(uInt < uBin, "uniform-interp-wins",
              "均匀数据插值(" + std::to_string(uInt) + ") 应小于二分(" +
                  std::to_string(uBin) + ")");
        std::cout << "  —— 均匀数据插值 " << uInt << " vs 二分 " << uBin
                  << " vs 斐波那契 " << uFib << "\n";
        std::cout << "  —— 非均匀数据插值 " << sInt << " vs 二分 " << sBin
                  << " vs 斐波那契 " << sFib
                  << "（插值优势随分布变差而收窄甚至消失）\n";
    }

    // ===================== 汇总 =====================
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