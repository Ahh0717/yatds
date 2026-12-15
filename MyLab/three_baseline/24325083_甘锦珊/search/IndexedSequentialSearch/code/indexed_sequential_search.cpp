#include "indexed_sequential_search.h"

#include <algorithm>

namespace yatds::search::indexed {

// 构造：按 block_size 把表切成若干块，每块记 max_key / start / length。
//
// 边界处理：
//   - 空表：索引表为空，Search 直接未命中；
//   - block_size == 0：视作"整表一块"，保证查找仍然可用（否则无法切块）；
//   - block_size > data.size()：自然只切出一块；
//   - 最后一块不足 block_size：按实际剩余长度记 length。
//
// max_key 用块内扫描求最大值，而不是直接取块尾元素——题面允许"块内无序"，
// 扫描求最大值才能覆盖这种情况。
IndexedSequentialTable::IndexedSequentialTable(const vector<int>& data, size_t block_size)
    : data_(data), index_()
{
    const size_t n = data_.size();
    if (n == 0) {
        return;
    }
    if (block_size == 0) {
        block_size = n;
    }

    for (size_t start = 0; start < n; start += block_size) {
        const size_t end = std::min(start + block_size, n);
        IndexEntry entry;
        entry.start = start;
        entry.length = end - start;
        entry.max_key = data_[start];
        for (size_t i = start + 1; i < end; ++i) {
            entry.max_key = std::max(entry.max_key, data_[i]);
        }
        index_.push_back(entry);
    }
}

// 查找：先在索引表里顺序扫描，找到第一个 max_key >= key 的块；再在块内顺序比较。
// comparisons 同时累计"索引比较"和"块内比较"。
//   - key 大于所有块最大值：索引比较完整个索引表后未命中，不进入任何块；
//   - key 落在某块区间但块内不存在：该块逐项比完仍未命中；
//   - 重复元素：命中所在块内的第一个副本（块内顺序扫描天然返回最左匹配）。
SearchResult IndexedSequentialTable::Search(int key) const
{
    SearchResult result;

    // 第一步：顺序查找索引表，定位候选块。
    size_t block = index_.size();  // 初始化为"未定位到任何块"
    for (size_t i = 0; i < index_.size(); ++i) {
        ++result.comparisons;  // 每次索引项与 key 比较
        if (index_[i].max_key >= key) {
            block = i;
            break;
        }
    }
    if (block == index_.size()) {
        return result;  // key 大于所有块的最大值（或索引为空）
    }

    // 第二步：在块内从起点顺序比较。
    const IndexEntry& entry = index_[block];
    for (size_t offset = 0; offset < entry.length; ++offset) {
        ++result.comparisons;
        if (data_[entry.start + offset] == key) {
            result.found = true;
            result.index = entry.start + offset;
            return result;
        }
    }

    return result;  // 块内未找到
}

}  // namespace yatds::search::indexed