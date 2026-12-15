#ifndef QUICKSORT_EXT_H
#define QUICKSORT_EXT_H

// 快速排序扩展：三数取中基准优化 + 比较次数统计。
// 题面原接口在 QuickSort.h（未改动），此头文件只放扩展相关声明。

// 元素比较次数统计：Partition / QuickSort / 扩展版每做一次元素间比较就自增，
// 供测试程序统计"优化前后"的比较次数。排序前请先把它清零。
extern long long CompareCount;

// 三数取中：在 a[left]、a[mid]、a[right] 三者中取出中位数，
// 将其调整到下标 mid 处，并返回 mid。三者有序化过程中发生的比较计入 CompareCount。
int MedianThree(int a[], int left, int mid, int right);

// 分区函数（三数取中版：先用 MedianThree 选基准，再落到 a[left] 做哨兵划分）
int PartitionMedian(int a[], int left, int right);

// 快速排序（三数取中版）
void QuickSortMedian(int a[], int left, int right);

#endif