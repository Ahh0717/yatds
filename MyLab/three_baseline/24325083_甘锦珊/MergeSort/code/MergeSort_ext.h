#ifndef MERGESORT_EXT_H
#define MERGESORT_EXT_H

// 归并排序扩展：迭代版（自底向上）链表归并排序。
// 题面原接口在 MergeSort.h（未改动），此头文件只放扩展相关声明。

// 单链表节点：值 + 后继指针
struct ListNode {
    int val;
    ListNode *next;
    ListNode() : val(0), next(nullptr) {}
    ListNode(int v) : val(v), next(nullptr) {}
    ListNode(int v, ListNode *n) : val(v), next(n) {}
};

// 迭代版（自底向上）链表归并排序。
// 按宽度 1, 2, 4, ... 把链表两两合并，全程只改 next 指针，
// 不需要递归栈，额外空间为 O(1)。返回排序后的头节点。
ListNode *mergeSortList(ListNode *head);

#endif