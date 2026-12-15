#include "MergeSort.h"
#include "MergeSort_ext.h"

// 合并：把同一数组内两个已排好序的相邻区间 [front, mid] 和 [mid+1, end]
// 合并为一个有序区间。借助辅助数组暂存，再写回 Array 的对应位置。
void Merge(vector<int> &Array, int front, int mid, int end)
{
    // 把待合并区间整体拷贝到辅助数组，接下来从辅助数组取值比较，
    // 直接写回 Array 的 [front, end]。
    vector<int> tmp(Array.begin() + front, Array.begin() + end + 1);

    int i = 0;                    // 左半段在 tmp 中的起点
    int j = mid - front + 1;      // 右半段在 tmp 中的起点
    int i_end = j;                // 左半段结束（不含）
    int j_end = end - front + 1;  // 右半段结束（不含）
    int k = front;                // 写回 Array 的位置

    // 两段都没取完时，每次取较小者写回（相等时取左半段，保证稳定）。
    while (i < i_end && j < j_end) {
        if (tmp[i] <= tmp[j]) {
            Array[k++] = tmp[i++];
        } else {
            Array[k++] = tmp[j++];
        }
    }
    // 某一段取完后，把另一段剩余元素依次写回。
    while (i < i_end) {
        Array[k++] = tmp[i++];
    }
    while (j < j_end) {
        Array[k++] = tmp[j++];
    }
}

// 归并排序：递归划分区间 [front, end]，长度 <= 1 时天然有序。
void MergeSort(vector<int> &Array, int front, int end)
{
    if (front >= end) {
        return;
    }
    int mid = front + (end - front) / 2;  // 取中点，避免加法溢出
    MergeSort(Array, front, mid);         // 排序左半段 [front, mid]
    MergeSort(Array, mid + 1, end);       // 排序右半段 [mid+1, end]
    Merge(Array, front, mid, end);        // 合并两个有序半段
}

namespace {

// 合并两个有序链表 a、b，返回合并后的头节点。
// 相等时优先取 a（左半段），从而保持稳定。
ListNode *MergeTwo(ListNode *a, ListNode *b)
{
    ListNode dummy;          // 哨兵头，避免为头节点写特判
    ListNode *tail = &dummy;
    while (a != nullptr && b != nullptr) {
        if (a->val <= b->val) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != nullptr) ? a : b;  // 接上未取完的一段
    return dummy.next;
}

// 从 head 起数前 n 个节点，切断其与第 n+1 个节点的连接，
// 返回第 n+1 个节点（后半段的新头）。head 为空时返回 nullptr。
ListNode *Split(ListNode *head, int n)
{
    for (int i = 1; head != nullptr && i < n; ++i) {
        head = head->next;
    }
    if (head == nullptr) {
        return nullptr;
    }
    ListNode *rest = head->next;
    head->next = nullptr;
    return rest;
}

}  // namespace

// 自底向上链表归并排序：不需要递归，额外空间只用了几个指针变量。
ListNode *mergeSortList(ListNode *head)
{
    // 先数出链表长度，用来控制合并宽度。
    int length = 0;
    for (ListNode *p = head; p != nullptr; p = p->next) {
        ++length;
    }

    ListNode dummy;
    dummy.next = head;

    // 宽度 width 从 1 逐轮翻倍，直到覆盖整个链表。
    for (int width = 1; width < length; width *= 2) {
        ListNode *prev = &dummy;   // 已合并部分的尾部
        ListNode *cur = dummy.next;
        while (cur != nullptr) {
            ListNode *left = cur;
            ListNode *right = Split(left, width);   // 左段取 width 个
            cur = Split(right, width);              // 右段取 width 个，cur 指向下一对起点
            prev->next = MergeTwo(left, right);     // 合并这对并接到已排序尾部
            while (prev->next != nullptr) {         // prev 走到合并结果的末尾
                prev = prev->next;
            }
        }
    }

    return dummy.next;
}