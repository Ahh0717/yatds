#include "indexed_sequential_search.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <numeric>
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

using namespace yatds::search::indexed;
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

struct Want {
    bool found;
    int index;
    int comparisons;
};

// 手算期望：found、index、comparisons 三项都要对上。
void CheckCase(const string& name, const vector<int>& data, std::size_t block_size,
               int key, const Want& want)
{
    IndexedSequentialTable table(data, block_size);
    const SearchResult got = table.Search(key);
    const bool ok = got.found == want.found
                    && static_cast<int>(got.index) == want.index
                    && got.comparisons == want.comparisons;
    const string detail = "block=" + std::to_string(block_size)
                          + ", key=" + std::to_string(key)
                          + " -> found=" + (got.found ? "true" : "false")
                          + ", index=" + std::to_string(got.index)
                          + ", comparisons=" + std::to_string(got.comparisons)
                          + " (期望 found=" + (want.found ? "true" : "false")
                          + ", index=" + std::to_string(want.index)
                          + ", comparisons=" + std::to_string(want.comparisons) + ")";
    Check(ok, name, detail);
}

// 随机正确性：只校验命中与否和（命中时）下标是否等于首个匹配。
// 比较次数在小数组手算里已覆盖，这里不重复断言，避免再造一份同构模型。
void CheckRandomOnSorted(const string& name, unsigned seed)
{
    std::mt19937 rng(seed);
    bool ok = true;
    string bad;

    const std::size_t sizes[] = {0, 1, 2, 5, 17, 40, 97};
    const std::size_t blocks[] = {0, 1, 2, 3, 4, 8, 16, 1000};

    for (std::size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]) && ok; ++si) {
        const std::size_t n = sizes[si];
        vector<int> data(n);
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = static_cast<int>(i * 2);
        }
        for (std::size_t bi = 0; bi < sizeof(blocks) / sizeof(blocks[0]) && ok; ++bi) {
            const std::size_t bs = blocks[bi];
            IndexedSequentialTable table(data, bs);
            for (int t = 0; t < 50 && ok; ++t) {
                const int key = static_cast<int>(rng() % (n == 0 ? 1 : n * 2 + 4)) - 2;
                const SearchResult r = table.Search(key);
                const bool exists =
                    std::binary_search(data.begin(), data.end(), key);
                if (r.found != exists) {
                    ok = false;
                    bad = "n=" + std::to_string(n) + " b=" + std::to_string(bs)
                          + " key=" + std::to_string(key) + " 命中判断错";
                } else if (r.found) {
                    const auto lb =
                        std::lower_bound(data.begin(), data.end(), key) - data.begin();
                    if (static_cast<std::size_t>(r.index) != static_cast<std::size_t>(lb)) {
                        ok = false;
                        bad = "n=" + std::to_string(n) + " b=" + std::to_string(bs)
                              + " key=" + std::to_string(key) + " 下标不是首个匹配";
                    }
                }
            }
        }
    }

    Check(ok, name, ok ? "多种 n/block_size 随机组合通过" : bad);
}

// 块大小扫描：n=1024，逐个查全部存在元素，统计平均比较次数，
// 观察块大小接近 sqrt(n) 时是否最省。
void RunBlockSizeSweep()
{
    const int n = 1024;
    vector<int> data(static_cast<std::size_t>(n));
    std::iota(data.begin(), data.end(), 0);

    const std::size_t block_sizes[] = {4, 8, 16, 32, 64};
    std::cout << "\n==== 块大小扫描 (n=" << n << ", sqrt(n)=" << static_cast<int>(std::sqrt(n))
              << ", 查全部 n 个元素) ====\n";
    std::cout << "block_size | 块数 b | 平均比较次数 | 理论 (b+1)/2+(s+1)/2\n";

    double best = std::numeric_limits<double>::infinity();
    std::size_t best_block = 0;
    double avg_by_block[sizeof(block_sizes) / sizeof(block_sizes[0])] = {};

    for (std::size_t idx = 0; idx < sizeof(block_sizes) / sizeof(block_sizes[0]); ++idx) {
        const std::size_t bs = block_sizes[idx];
        const std::size_t b = (static_cast<std::size_t>(n) + bs - 1) / bs;
        IndexedSequentialTable table(data, bs);
        long long total = 0;
        for (int key = 0; key < n; ++key) {
            total += table.Search(key).comparisons;
        }
        const double avg = static_cast<double>(total) / n;
        const double theory = (b + 1) / 2.0 + (bs + 1) / 2.0;
        avg_by_block[idx] = avg;
        std::cout << "    " << bs << "      |  " << b << "    |    " << avg
                  << "      |  " << theory << "\n";
        if (avg < best) {
            best = avg;
            best_block = bs;
        }
    }

    // 最小平均比较次数应出现在最接近 sqrt(n)=32 的块大小上。
    Check(best_block == 32, "sweep [best-at-sqrt-n]",
          "最小平均比较次数出现在 block_size=" + std::to_string(best_block)
              + "（sqrt(n)=32）");
    Check(avg_by_block[3] < avg_by_block[2] && avg_by_block[3] < avg_by_block[4],
          "sweep [sqrt-beats-neighbors]",
          "block=32 (" + std::to_string(avg_by_block[3]) + ") 优于 16 ("
              + std::to_string(avg_by_block[2]) + ") 与 64 ("
              + std::to_string(avg_by_block[4]) + ")");
}

}  // namespace

int main()
{
#ifdef _WIN32
    // Windows 控制台默认按 GBK 解码，这里把输出代码页切到 UTF-8，
    // 让中文标题和 PASS 说明在 cmd / PowerShell 下正常显示，退出时恢复原代码页。
    ConsoleUtf8Guard console_guard;
#endif
    std::cout << "==== 正确性：边界与普通命中/未命中（手算比较次数） ====\n";

    // 空表：索引为空，0 次比较。
    CheckCase("empty", {}, 4, 5, Want{false, 0, 0});

    // 单元素。
    CheckCase("single-hit", {7}, 2, 7, Want{true, 0, 2});
    CheckCase("single-miss-in-range", {7}, 2, 5, Want{false, 0, 2});
    CheckCase("single-miss-above", {7}, 2, 9, Want{false, 0, 1});

    // block_size == 0：视作整表一块。
    CheckCase("block-zero", {10, 20, 30}, 0, 20, Want{true, 1, 3});
    // block_size 大于数组长度：只切一块。
    CheckCase("block-too-big", {10, 20, 30}, 100, 30, Want{true, 2, 4});

    // 题面样例 [3,8,15,20,28,35]，block_size=2，块 max = 8 / 20 / 35。
    const vector<int> sample = {3, 8, 15, 20, 28, 35};
    CheckCase("sample-head", sample, 2, 3, Want{true, 0, 2});
    CheckCase("sample-in-block-gap", sample, 2, 10, Want{false, 0, 4});
    CheckCase("sample-hit", sample, 2, 20, Want{true, 3, 4});
    CheckCase("sample-hit-3rd-block", sample, 2, 28, Want{true, 4, 4});
    CheckCase("sample-tail", sample, 2, 35, Want{true, 5, 5});
    CheckCase("sample-above-all", sample, 2, 99, Want{false, 0, 3});

    // 最后一块不足 block_size：[1,2] [3,4] [5]。
    const vector<int> partial = {1, 2, 3, 4, 5};
    CheckCase("partial-last-block-3", partial, 2, 3, Want{true, 2, 3});
    CheckCase("partial-last-block-4", partial, 2, 4, Want{true, 3, 4});
    CheckCase("partial-last-block-5", partial, 2, 5, Want{true, 4, 4});
    CheckCase("partial-above-all", partial, 2, 6, Want{false, 0, 3});

    // 重复元素：[1,2] [2,2] [3]，命中块内第一个副本。
    CheckCase("dups", {1, 2, 2, 2, 3}, 2, 2, Want{true, 1, 3});

    // 块内无序：max_key 用扫描求最大值才正确（块 max = 5 / 9 / 15）。
    CheckCase("block-inner-unordered", {1, 5, 3, 8, 6, 9, 12, 10, 15}, 3, 6,
              Want{true, 4, 4});
    CheckCase("block-inner-unordered-miss", {1, 5, 3, 8, 6, 9, 12, 10, 15}, 3, 7,
              Want{false, 0, 5});

    std::cout << "\n==== 随机正确性（命中判断 + 首个匹配下标） ====\n";
    CheckRandomOnSorted("random[multi-n,multi-block]", 20261215u);

    RunBlockSizeSweep();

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