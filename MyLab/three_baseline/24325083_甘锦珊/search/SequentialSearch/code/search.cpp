#include "search.h"

namespace yatds::search::sequential {

// 顺序查找：从表头逐个与 key 比较，命中返回下标，扫完未命中返回 false。
// 比较次数按"关键字比较"计：每比较一个元素（含命中的那次）加一，
// 空表不做比较，comparisons 为 0。
SearchResult SequentialSearch(const vector<int>& data, int key)
{
    SearchResult result;

    const int n = static_cast<int>(data.size());
    for (int i = 0; i < n; ++i) {
        ++result.comparisons;
        if (data[i] == key) {
            result.found = true;
            result.index = static_cast<size_t>(i);
            return result;
        }
    }

    return result;
}

// 哨兵顺序查找：在表头放一个 key 当哨兵，从表尾向表头扫，
// 一定能停在 key 上，从而去掉循环里的"是否越界"判断，只剩关键字比较。
//
// 因为入参是 const vector 不能就地改，先拷贝一份 buf，把 buf[0] 写成 key。
// 停在下标 0 时要区分两种情况：
//   - 原数组 data[0] 本来就是 key  -> 真实命中下标 0；
//   - 只是撞上了哨兵              -> 查找失败。
// 做法：改写 buf[0] 之前先记下 origZeroIsKey = (data[0] == key)。
//
// 从表尾扫描，重复元素时命中最后一个匹配项（基础版命中第一个），
// 结果同样满足 data[index] == key，测试只校验这一点。
SearchResult SentinelSequentialSearch(const vector<int>& data, int key)
{
    SearchResult result;

    if (data.empty()) {
        return result;  // 空表无哨兵可放，直接未命中，0 次比较
    }

    // 先记下原 0 号是不是 key，再在拷贝上放哨兵。
    const bool origZeroIsKey = (data[0] == key);
    vector<int> buf = data;
    buf[0] = key;

    const int n = static_cast<int>(buf.size());
    int i = n - 1;
    for (;;) {
        ++result.comparisons;  // 只做关键字比较，不再判越界
        if (buf[i] == key) {
            break;
        }
        --i;
    }

    if (i > 0) {
        result.found = true;
        result.index = static_cast<size_t>(i);
    } else if (origZeroIsKey) {
        // 停在 0 号且原 0 号确实是 key：真实命中。
        result.found = true;
        result.index = 0;
    }
    // 否则停下的只是哨兵：found 保持 false，index 保持默认 0。

    return result;
}

}  // namespace yatds::search::sequential