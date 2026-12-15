#include "ordered_search.h"

namespace yatds::search::ordered {

// 二分查找：每次取区间中点与 key 比较，命中返回下标，否则折半。
// 比较次数按"探针"计：每取一次中点、与 key 比较一次，comparisons 加一。
SearchResult BinarySearch(const vector<int>& data, int key)
{
    SearchResult result;

    int lo = 0;
    // 用 int 承接长度，空数组时 hi 落到 -1，循环直接不进入，
    // 避免 size_t 在空数组上 size()-1 下溢。
    int hi = static_cast<int>(data.size()) - 1;

    while (lo <= hi) {
        // 取中点，写成 lo + (hi-lo)/2 防止 lo+hi 溢出。
        int mid = lo + (hi - lo) / 2;

        // 每探一次中点就是一次关键字比较，如实累计，供性能分析。
        ++result.comparisons;

        if (data[mid] == key) {
            result.found = true;
            result.index = static_cast<size_t>(mid);
            return result;
        } else if (data[mid] < key) {
            lo = mid + 1;  // key 更大，去右半区间
        } else {
            hi = mid - 1;  // key 更小，去左半区间
        }
    }

    // 区间为空仍未命中：found 保持 false，下标保持默认 0。
    return result;
}

// 插值查找：按 key 与区间端点的比例估算探针位置，探一次累计一次比较。
// 均匀分布下往往一两次命中；分布越不均匀，探针越不准。
SearchResult InterpolationSearch(const vector<int>& data, int key)
{
    SearchResult result;

    int lo = 0;
    int hi = static_cast<int>(data.size()) - 1;

    // 循环条件同时夹住 key 必须落在 [data[lo], data[hi]] 内，
    // 所以 key 小于最小值或大于最大值时一次探针都不做，直接未命中。
    while (lo <= hi && key >= data[lo] && key <= data[hi]) {
        // 端点相等：整个区间都是同一个值，key 必等于它（由循环条件保证）。
        // 这里专门防除零：不做 (data[hi]-data[lo]) 的除法，直接判定命中。
        if (data[lo] == data[hi]) {
            ++result.comparisons;
            result.found = true;
            result.index = static_cast<size_t>(lo);
            return result;
        }

        // 按比例估算探针位置。差值、跨度用 long long 承接，避免乘法溢出。
        long long span = static_cast<long long>(hi - lo);
        long long denom = static_cast<long long>(data[hi]) - data[lo];
        long long num = static_cast<long long>(key) - data[lo];
        int probe = lo + static_cast<int>(num * span / denom);

        ++result.comparisons;  // 一次探针 = 一次比较

        if (data[probe] == key) {
            result.found = true;
            result.index = static_cast<size_t>(probe);
            return result;
        } else if (data[probe] < key) {
            lo = probe + 1;
        } else {
            hi = probe - 1;
        }
    }

    return result;
}

// 斐波那契查找：用 Fibonacci 数列把区间按 F(k-1)/F(k-2) 不等比例分割。
// 返回原数组下标；补到 F(k) 大小的"补位"元素视为 +∞，只在逻辑上存在，
// 不真的分配内存，探到补位时计一次比较并视为 key 更小、向左收缩。
SearchResult FibonacciSearch(const vector<int>& data, int key)
{
    SearchResult result;

    int n = static_cast<int>(data.size());
    if (n == 0) {
        return result;  // 空数组，未命中，比较次数为 0
    }

    // 找到最小的 Fibonacci 数 fk >= n。
    int f2 = 0;   // F(k-2)
    int f1 = 1;   // F(k-1)
    int fk = f2 + f1;  // F(k)
    while (fk < n) {
        f2 = f1;
        f1 = fk;
        fk = f2 + f1;
    }

    int offset = -1;  // 已排除区间右端点的前一位
    while (fk > 1) {
        int i = offset + f2;
        if (i >= n) {
            // 探针落进补位区（虚拟 +∞）：计一次比较，key 必在其左侧，向左收缩。
            ++result.comparisons;
            fk = f2;
            f1 = f1 - f2;
            f2 = fk - f1;
            continue;
        }

        ++result.comparisons;  // 一次探针 = 一次比较

        if (data[i] < key) {
            // key 更大，去到右半，区间变成 F(k-2) 大小。
            offset = i;
            fk = f1;
            f1 = f2;
            f2 = fk - f1;
        } else if (data[i] > key) {
            // key 更小，留在左半，区间变成 F(k-1) 大小。
            fk = f2;
            f1 = f1 - f2;
            f2 = fk - f1;
        } else {
            result.found = true;
            result.index = static_cast<size_t>(i);
            return result;
        }
    }

    // 剩一个元素待确认（区间缩到 F(1) 时还会漏最后一项）。
    if (offset + 1 < n) {
        ++result.comparisons;
        if (data[offset + 1] == key) {
            result.found = true;
            result.index = static_cast<size_t>(offset + 1);
            return result;
        }
    }

    return result;
}

}  // namespace yatds::search::ordered