#include "search.h"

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

using namespace yatds::search::sequential;
using std::string;
using std::vector;

namespace {

int g_failed = 0;
int g_passed = 0;

void Check(bool condition, const string& name, const string& detail)
{
    if (condition) {
        ++g_passed;
        std::cout << "PASS  " << name << "  (" << detail << ")\n";
    } else {
        ++g_failed;
        std::cout << "FAIL  " << name << "  (" << detail << ")\n";
    }
}

string Join(const vector<int>& v)
{
    string s = "[";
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

// 手写期望：found、index、comparisons 三项都要对上。
struct Want {
    bool found;
    int index;
    int comparisons;
};

void CheckOne(const string& label, const SearchResult& got, const Want& want)
{
    bool ok = got.found == want.found
              && static_cast<int>(got.index) == want.index
              && got.comparisons == want.comparisons;
    string detail = string("found=") + (got.found ? "true" : "false")
                    + ", index=" + std::to_string(got.index)
                    + ", comparisons=" + std::to_string(got.comparisons)
                    + " (期望 found=" + (want.found ? "true" : "false")
                    + ", index=" + std::to_string(want.index)
                    + ", comparisons=" + std::to_string(want.comparisons) + ")";
    Check(ok, label, detail);
}

// 一个用例同时核对两个算法的手算期望。
void CheckCase(const string& name, const vector<int>& data, int key,
               const Want& want_seq, const Want& want_sent)
{
    CheckOne(name + " [sequential]", SequentialSearch(data, key), want_seq);
    CheckOne(name + " [sentinel]", SentinelSequentialSearch(data, key), want_sent);
}

// 独立参考模型（不是被测代码）：给定数组与 key，推出比较次数。
// 顺序查找命中第一个匹配，比较 p+1 次；未命中比较 n 次。
// 哨兵从表尾扫，命中最后一个匹配，比较 n-last；未命中比较 n 次。
int ModelSeqComparisons(const vector<int>& data, int key)
{
    const int n = static_cast<int>(data.size());
    for (int i = 0; i < n; ++i) {
        if (data[i] == key) {
            return i + 1;
        }
    }
    return n;
}

int ModelSentComparisons(const vector<int>& data, int key)
{
    const int n = static_cast<int>(data.size());
    for (int i = n - 1; i >= 0; --i) {
        if (data[i] == key) {
            return n - i;
        }
    }
    return n;
}

// 随机对拍：只校验"命中与否正确、index 处值确为 key、比较次数与参考模型一致"。
// 重复元素下两版命中不同副本是允许的，所以不锁定具体下标。
void CheckRandom(const string& name, unsigned seed)
{
    std::mt19937 rng(seed);
    bool ok = true;
    string bad;

    for (int t = 0; t < 3000 && ok; ++t) {
        const int n = static_cast<int>(rng() % 30);
        vector<int> data(static_cast<std::size_t>(n));
        for (int& x : data) {
            x = static_cast<int>(rng() % 8) - 2;  // 含重复与负数
        }
        const int key = static_cast<int>(rng() % 10) - 2;

        const SearchResult seq = SequentialSearch(data, key);
        const SearchResult sent = SentinelSequentialSearch(data, key);

        const bool keyExists = std::find(data.begin(), data.end(), key) != data.end();

        if (seq.found != keyExists || (seq.found && data[seq.index] != key)) {
            ok = false;
            bad = "sequential 结果错: " + Join(data) + " key=" + std::to_string(key);
        } else if (seq.comparisons != ModelSeqComparisons(data, key)) {
            ok = false;
            bad = "sequential 比较次数错: " + Join(data) + " key=" + std::to_string(key);
        } else if (sent.found != keyExists || (sent.found && data[sent.index] != key)) {
            ok = false;
            bad = "sentinel 结果错: " + Join(data) + " key=" + std::to_string(key);
        } else if (sent.comparisons != ModelSentComparisons(data, key)) {
            ok = false;
            bad = "sentinel 比较次数错: " + Join(data) + " key=" + std::to_string(key);
        }
    }

    Check(ok, name, ok ? "3000 组随机对拍通过" : bad);
}

// 大数组平均比较次数对比：用互不相同的随机排列，命中位置均匀分布，
// 两版的理论平均都应是 (n+1)/2。
void RunLargeAverage()
{
    const int n = 100000;
    vector<int> data(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        data[static_cast<std::size_t>(i)] = i;
    }
    std::mt19937 rng(20261215u);
    std::shuffle(data.begin(), data.end(), rng);

    const int samples = 2000;
    long long seqSumFound = 0;
    long long sentSumFound = 0;
    long long seqSumAbsent = 0;
    long long sentSumAbsent = 0;

    // 命中：随机取数组里真实存在的值。
    std::uniform_int_distribution<int> pos(0, n - 1);
    for (int s = 0; s < samples; ++s) {
        const int key = data[static_cast<std::size_t>(pos(rng))];
        seqSumFound += SequentialSearch(data, key).comparisons;
        sentSumFound += SentinelSequentialSearch(data, key).comparisons;
    }
    // 未命中：key 取不可能出现的值。
    const int missing = -1;
    for (int s = 0; s < samples; ++s) {
        seqSumAbsent += SequentialSearch(data, missing).comparisons;
        sentSumAbsent += SentinelSequentialSearch(data, missing).comparisons;
    }

    const double seqFound = static_cast<double>(seqSumFound) / samples;
    const double sentFound = static_cast<double>(sentSumFound) / samples;
    const double seqAbsent = static_cast<double>(seqSumAbsent) / samples;
    const double sentAbsent = static_cast<double>(sentSumAbsent) / samples;

    std::cout << "\n==== 大数组平均关键字比较次数 (n=" << n << ", 样本 " << samples << ") ====\n";
    std::cout << "命中:   顺序 " << seqFound << "，哨兵 " << sentFound
              << "（理论 (n+1)/2 = " << (n + 1) / 2.0 << "）\n";
    std::cout << "未命中: 顺序 " << seqAbsent << "，哨兵 " << sentAbsent
              << "（理论 n = " << n << "）\n";

    // 两版关键字比较次数应几乎相同（差异只来自命中位置不同带来的随机波动）。
    Check(std::abs(seqFound - sentFound) < 0.05 * (n + 1) / 2.0, "large [found-close]",
          "两版命中平均相差 <5%");
    Check(seqAbsent == n && sentAbsent == n, "large [absent-equals-n]",
          "未命中两者都恰好比较 n 次");

    std::cout << "说明：哨兵省掉的是每轮循环里\"是否越界\"的边界判断（基础版每轮 2 次判断、\n"
                 "      哨兵每轮 1 次），循环内的关键字比较次数并未减少；只统计关键字比较时\n"
                 "      两版自然接近。真实收益要看总条件判断次数，报告里单独分析。\n";
}

}  // namespace

int main()
{
#ifdef _WIN32
    // Windows 控制台默认按 GBK 解码，这里把输出代码页切到 UTF-8，
    // 让中文标题和 PASS 说明在 cmd / PowerShell 下正常显示，退出时恢复原代码页。
    ConsoleUtf8Guard console_guard;
#endif
    std::cout << "==== 正确性：小数组（手写期望 + 手算比较次数） ====\n";
    // 空表：不比较任何元素。
    CheckCase("empty", {}, 5, Want{false, 0, 0}, Want{false, 0, 0});
    // 单元素。
    CheckCase("single-hit", {7}, 7, Want{true, 0, 1}, Want{true, 0, 1});
    CheckCase("single-miss", {7}, 5, Want{false, 0, 1}, Want{false, 0, 1});
    // 首、中、尾。
    CheckCase("head", {3, 5, 1, 7, 2, 6}, 3, Want{true, 0, 1}, Want{true, 0, 6});
    CheckCase("middle", {3, 5, 1, 7, 2, 6}, 1, Want{true, 2, 3}, Want{true, 2, 4});
    CheckCase("tail", {3, 5, 1, 7, 2, 6}, 6, Want{true, 5, 6}, Want{true, 5, 1});
    // 不存在：两版都要扫满 n 次。
    CheckCase("absent", {3, 5, 1, 7, 2, 6}, 9, Want{false, 0, 6}, Want{false, 0, 6});
    CheckCase("absent-negative", {3, 5, 1, 7, 2, 6}, -1, Want{false, 0, 6}, Want{false, 0, 6});
    // 重复元素：顺序命中第一个副本（0 号 1 次），哨兵从尾命中最后一个副本（3 号 1 次）。
    CheckCase("dups-first", {3, 3, 7, 3}, 3, Want{true, 0, 1}, Want{true, 3, 1});
    CheckCase("dups-middle", {3, 3, 7, 3}, 7, Want{true, 2, 3}, Want{true, 2, 2});
    // 0 号就是 key：哨兵停在 0 号，必须识别为真实命中而不是哨兵。
    CheckCase("zero-is-key", {9, 4, 2, 8}, 9, Want{true, 0, 1}, Want{true, 0, 4});

    std::cout << "\n==== 随机对拍（与独立参考模型比对结果与比较次数） ====\n";
    CheckRandom("random-3000", 777u);

    std::cout << "\n==== 大数组重复元素：只要求命中与否正确、index 处值正确 ====\n";
    {
        std::mt19937 rng(31u);
        vector<int> data(50000);
        for (int& x : data) {
            x = static_cast<int>(rng() % 10);
        }
        bool ok = true;
        for (int s = 0; s < 2000 && ok; ++s) {
            const int key = static_cast<int>(rng() % 10) - 1;  // -1 必不存在
            for (int which = 0; which < 2; ++which) {
                const SearchResult r = which == 0 ? SequentialSearch(data, key)
                                                  : SentinelSequentialSearch(data, key);
                const bool exists = key >= 0 && key <= 9;
                if (r.found != exists || (r.found && data[r.index] != key)) {
                    ok = false;
                }
            }
        }
        Check(ok, "large-dups [both]", "50000 元素、2000 次查询");
    }

    RunLargeAverage();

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