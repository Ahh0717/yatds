#include "InsertSort.h"

#include "InsertSort_ext.h"

// 计数器定义（声明在 InsertSort_ext.h）。基础版与二分版共用同一组计数器，
// 对比实验才能在同一口径下比较。
long long InsertCompareCount = 0;
long long InsertMoveCount = 0;

// 直接插入排序：把 arr[0,1] 视为已排序，从下标 1 开始逐个插入。
// 内层从后往前比较，比 base 大的元素右移一位；遇到 <= base 的元素即停下，
// 这样相等元素不会被挪动，排序稳定。
void InsertSort(int arr[], int len)
{
    for (int i = 1; i < len; ++i)
    {
        int base = arr[i];
        int j = i - 1;
        while (j >= 0 && arr[j] > base)  // 严格大于才右移，相等不挪 -> 稳定
        {
            ++InsertCompareCount;
            arr[j + 1] = arr[j];
            ++InsertMoveCount;
            --j;
        }
        if (j >= 0)
        {
            ++InsertCompareCount;  // 停在某个 <= base 的元素上，这次比较也要记
        }
        arr[j + 1] = base;
        ++InsertMoveCount;
    }
}

// 二分插入排序：对每个 arr[i]，在已排序区间 [0, i) 上用二分查找定位插入位置。
// 采用 upper_bound 语义：找到第一个 > key 的位置，于是所有等于 key 的元素都留在
// 它左边，相等元素的相对顺序不变 -> 稳定。
// 二分只把"查找比较"从线性降到对数，元素后移的搬运量完全不变。
void BinaryInsertSort(std::vector<int>& arr)
{
    const int n = static_cast<int>(arr.size());
    for (int i = 1; i < n; ++i)
    {
        int base = arr[i];
        int lo = 0;
        int hi = i;  // 查找区间 [lo, hi)，把 base 视作插在 hi 处的哨兵
        while (lo < hi)
        {
            int mid = lo + (hi - lo) / 2;
            ++InsertCompareCount;
            if (arr[mid] <= base)  // <= 说明 base 应落在 mid 右边，保证稳定性
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        // lo 即第一个 > base 的位置，[lo, i) 整体右移一格，再落位 base。
        for (int k = i; k > lo; --k)
        {
            arr[k] = arr[k - 1];
            ++InsertMoveCount;
        }
        arr[lo] = base;
        ++InsertMoveCount;
    }
}