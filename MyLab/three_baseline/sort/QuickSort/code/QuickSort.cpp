#include "QuickSort.h"
#include "QuickSort_ext.h"

#include <utility>

// 全局元素比较计数，测试程序读取它来对比优化前后。
long long CompareCount = 0;

namespace {

// 以 a[left] 为基准的哨兵划分，Partition 与 PartitionMedian 共用。
// 返回基准最终落到的下标。
int PartitionPivotAtLeft(int a[], int left, int right)
{
    int pivot = a[left];
    int i = left;
    int j = right;

    while (i < j) {
        // 右指针先走：跳过 >= 基准的元素，停在第一个 < 基准的位置
        while (i < j) {
            ++CompareCount;
            if (a[j] < pivot) {
                break;
            }
            --j;
        }
        // 左指针再走：跳过 <= 基准的元素，停在第一个 > 基准的位置
        while (i < j) {
            ++CompareCount;
            if (a[i] > pivot) {
                break;
            }
            ++i;
        }
        // 两指针都停住且未相遇，交换这对逆序元素
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }

    // 相遇处即基准的最终位置
    std::swap(a[left], a[j]);
    return j;
}

}  // namespace

// 基础版分区：直接以 a[left] 为基准。
int Partition(int a[], int left, int right)
{
    return PartitionPivotAtLeft(a, left, right);
}

// 基础版快速排序。
void QuickSort(int a[], int left, int right)
{
    if (left >= right) {
        return;
    }
    int pivot_pos = Partition(a, left, right);
    QuickSort(a, left, pivot_pos - 1);
    QuickSort(a, pivot_pos + 1, right);
}

// 三数取中：把 a[left] <= a[mid] <= a[right] 排好，中位数停在 mid。
int MedianThree(int a[], int left, int mid, int right)
{
    // 三次比较完成三个元素的排序网络
    ++CompareCount;
    if (a[mid] < a[left]) {
        std::swap(a[left], a[mid]);
    }
    ++CompareCount;
    if (a[right] < a[mid]) {
        std::swap(a[mid], a[right]);
    }
    ++CompareCount;
    if (a[mid] < a[left]) {
        std::swap(a[left], a[mid]);
    }
    return mid;  // 此时 a[mid] 即三者中位数
}

// 三数取中版分区：先选出中位数基准并挪到 a[left]，再复用哨兵划分。
int PartitionMedian(int a[], int left, int right)
{
    int mid = left + (right - left) / 2;
    MedianThree(a, left, mid, right);  // a[mid] 变为中位数
    std::swap(a[left], a[mid]);        // 中位数挪到最左当基准
    return PartitionPivotAtLeft(a, left, right);
}

// 三数取中版快速排序。
void QuickSortMedian(int a[], int left, int right)
{
    if (left >= right) {
        return;
    }
    int pivot_pos = PartitionMedian(a, left, right);
    QuickSortMedian(a, left, pivot_pos - 1);
    QuickSortMedian(a, pivot_pos + 1, right);
}