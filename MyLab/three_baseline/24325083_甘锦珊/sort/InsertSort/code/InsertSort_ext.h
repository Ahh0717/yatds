#ifndef INSERT_SORT_EXT_H
#define INSERT_SORT_EXT_H

// 插入排序扩展：二分插入排序 + 比较/移动次数统计。
// 题面原接口在 InsertSort.h（未改动），此头文件只放扩展相关声明。

#include <vector>

// 元素比较次数统计：直接插入（InsertSort）与二分插入（BinaryInsertSort）
// 每做一次元素间比较就自增一。排序前请先清零。
extern long long InsertCompareCount;

// 元素移动次数统计：每把元素写到一个新位置就自增一（右移和最后的落位都算）。
// 用来佐证"二分只减少比较次数，移动次数不变"。
extern long long InsertMoveCount;

// 二分插入排序：在已排序区间内用二分查找定位插入位置（upper_bound 语义，
// 定位到第一个大于 key 的位置，相等的 key 落在所有相等元素之后），再整体后移。
void BinaryInsertSort(std::vector<int>& arr);

#endif