#include "bst_avl.h"

#include <algorithm>
#include <utility>

namespace yatds::search::tree {

// ============================================================================
// BinarySearchTree
// ============================================================================
//
// 约定：
//   - 关键字互异，重复插入返回 false；删除不存在的关键字返回 false；
//   - 搜索比较次数按访问的节点数计（命中节点的比较也计入），
//     空树或未命中一路走到底，比较次数为路径上的节点数。

bool BinarySearchTree::Insert(int key)
{
    if (!root_) {
        root_ = std::make_unique<Node>(key);
        return true;
    }

    Node* cur = root_.get();
    for (;;) {
        if (key == cur->key) {
            return false;  // 重复关键字，不插入
        }
        unique_ptr<Node>& next = (key < cur->key) ? cur->left : cur->right;
        if (!next) {
            next = std::make_unique<Node>(key);
            return true;
        }
        cur = next.get();
    }
}

bool BinarySearchTree::Remove(int key)
{
    return Remove(root_, key);
}

// 删除的三种情况：
//   1. 叶子（无左右孩子）：直接把父指针置空；
//   2. 只有一个孩子：用这个孩子顶替自己；
//   3. 两个孩子：用右子树最小节点（中序后继）的关键字覆盖自己，
//      再递归删除那个后继节点（后继最多只有右孩子，退化为情况 2）。
bool BinarySearchTree::Remove(unique_ptr<Node>& node, int key)
{
    if (!node) {
        return false;
    }

    if (key < node->key) {
        return Remove(node->left, key);
    }
    if (key > node->key) {
        return Remove(node->right, key);
    }

    // 找到待删节点 node。
    if (!node->left) {
        node = std::move(node->right);  // 情况 1 / 2：无左孩子
        return true;
    }
    if (!node->right) {
        node = std::move(node->left);   // 情况 2：只有左孩子
        return true;
    }

    // 情况 3：两个孩子，找右子树最小节点作后继。
    Node* successor = node->right.get();
    while (successor->left) {
        successor = successor->left.get();
    }
    node->key = successor->key;
    return Remove(node->right, successor->key);
}

SearchResult BinarySearchTree::Search(int key) const
{
    SearchResult result;

    const Node* cur = root_.get();
    while (cur) {
        ++result.comparisons;
        if (key == cur->key) {
            result.found = true;
            return result;
        }
        cur = (key < cur->key) ? cur->left.get() : cur->right.get();
    }

    return result;
}

vector<int> BinarySearchTree::InOrder() const
{
    vector<int> output;
    InOrder(root_, output);
    return output;
}

void BinarySearchTree::InOrder(const unique_ptr<Node>& node, vector<int>& output) const
{
    if (!node) {
        return;
    }
    InOrder(node->left, output);
    output.push_back(node->key);
    InOrder(node->right, output);
}

int BinarySearchTree::Height() const
{
    return Height(root_);
}

// 树高按节点层数计：空树 0，叶子 1。
int BinarySearchTree::Height(const unique_ptr<Node>& node) const
{
    if (!node) {
        return 0;
    }
    return 1 + std::max(Height(node->left), Height(node->right));
}

int BinarySearchTree::NodeCount() const
{
    return NodeCount(root_);
}

int BinarySearchTree::NodeCount(const unique_ptr<Node>& node) const
{
    if (!node) {
        return 0;
    }
    return 1 + NodeCount(node->left) + NodeCount(node->right);
}

// ============================================================================
// AVLTree
// ============================================================================
//
// 约定：
//   - 每个节点维护 height（空树 0，叶子 1），平衡因子 = 左高 - 右高，
//     任意节点平衡因子绝对值不超过 1；
//   - 旋转计数 RotationCount() 统计单次旋转的次数：单旋 +1，
//     LR / RL 双旋各消耗两次单旋，因此 +2；
//   - 搜索比较次数与 BST 相同：按访问节点数计。

bool AVLTree::Insert(int key)
{
    bool inserted = false;
    root_ = Insert(std::move(root_), key, inserted);
    return inserted;
}

bool AVLTree::Remove(int key)
{
    bool removed = false;
    root_ = Remove(std::move(root_), key, removed);
    return removed;
}

SearchResult AVLTree::Search(int key) const
{
    SearchResult result;

    const Node* cur = root_.get();
    while (cur) {
        ++result.comparisons;
        if (key == cur->key) {
            result.found = true;
            return result;
        }
        cur = (key < cur->key) ? cur->left.get() : cur->right.get();
    }

    return result;
}

vector<int> AVLTree::InOrder() const
{
    vector<int> output;
    InOrder(root_, output);
    return output;
}

void AVLTree::InOrder(const unique_ptr<Node>& node, vector<int>& output) const
{
    if (!node) {
        return;
    }
    InOrder(node->left, output);
    output.push_back(node->key);
    InOrder(node->right, output);
}

int AVLTree::Height() const
{
    return Height(root_);
}

int AVLTree::Height(const unique_ptr<Node>& node) const
{
    return node ? node->height : 0;
}

void AVLTree::UpdateHeight(Node* node)
{
    if (node) {
        node->height = 1 + std::max(Height(node->left), Height(node->right));
    }
}

int AVLTree::BalanceFactor(const unique_ptr<Node>& node) const
{
    if (!node) {
        return 0;
    }
    return Height(node->left) - Height(node->right);
}

// 右旋：y 的左孩子 x 上升为根，y 变成 x 的右孩子，x 原来的右子树挂到 y 的左边。
unique_ptr<AVLTree::Node> AVLTree::RotateRight(unique_ptr<Node> y)
{
    unique_ptr<Node> x = std::move(y->left);
    y->left = std::move(x->right);
    x->right = std::move(y);
    UpdateHeight(x->right.get());  // 先更新降层的 y，再更新升层的 x
    UpdateHeight(x.get());
    ++rotation_count_;
    return x;
}

// 左旋：与右旋镜像，x 的右孩子 y 上升为根。
unique_ptr<AVLTree::Node> AVLTree::RotateLeft(unique_ptr<Node> x)
{
    unique_ptr<Node> y = std::move(x->right);
    x->right = std::move(y->left);
    y->left = std::move(x);
    UpdateHeight(y->left.get());
    UpdateHeight(y.get());
    ++rotation_count_;
    return y;
}

// 回溯时对节点做一次平衡判定与修复，返回新的子树根。
// 四种失衡形态：
//   LL：bf > 1 且 左孩子 bf >= 0 -> 右旋
//   LR：bf > 1 且 左孩子 bf <  0 -> 先左旋左孩子，再右旋
//   RR：bf < -1 且 右孩子 bf <= 0 -> 左旋
//   RL：bf < -1 且 右孩子 bf >  0 -> 先右旋右孩子，再左旋
// 删除场景下子树可能刚好平衡成 bf == 0，所以用 >= / <= 把等号归入单旋分支。
unique_ptr<AVLTree::Node> AVLTree::Balance(unique_ptr<Node> node)
{
    if (!node) {
        return node;
    }

    UpdateHeight(node.get());
    const int bf = BalanceFactor(node);

    if (bf > 1) {
        if (BalanceFactor(node->left) < 0) {
            node->left = RotateLeft(std::move(node->left));  // LR：先左旋左孩子
        }
        return RotateRight(std::move(node));                 // LL / LR 收尾右旋
    }
    if (bf < -1) {
        if (BalanceFactor(node->right) > 0) {
            node->right = RotateRight(std::move(node->right));  // RL：先右旋右孩子
        }
        return RotateLeft(std::move(node));                    // RR / RL 收尾左旋
    }
    return node;
}

// 递归插入：一路向下找到空位插入，回溯时逐层 Balance。
// 未插入（重复关键字）的路径上树高不变，直接原样返回即可。
unique_ptr<AVLTree::Node> AVLTree::Insert(unique_ptr<Node> node, int key, bool& inserted)
{
    if (!node) {
        inserted = true;
        return std::make_unique<Node>(key);
    }

    if (key < node->key) {
        node->left = Insert(std::move(node->left), key, inserted);
    } else if (key > node->key) {
        node->right = Insert(std::move(node->right), key, inserted);
    } else {
        inserted = false;
        return node;
    }

    if (!inserted) {
        return node;
    }
    return Balance(std::move(node));
}

// 递归删除：找到节点后按 BST 的三种情况摘除，回溯时逐层 Balance。
// 注意被删节点替换为后继时，关键字变了但高度可能变，因此回溯必须重新平衡。
unique_ptr<AVLTree::Node> AVLTree::Remove(unique_ptr<Node> node, int key, bool& removed)
{
    if (!node) {
        return node;
    }

    if (key < node->key) {
        node->left = Remove(std::move(node->left), key, removed);
    } else if (key > node->key) {
        node->right = Remove(std::move(node->right), key, removed);
    } else {
        removed = true;
        if (!node->left) {
            return std::move(node->right);
        }
        if (!node->right) {
            return std::move(node->left);
        }
        // 两个孩子：用右子树最小节点（中序后继）的关键字覆盖，再摘除后继。
        Node* successor = node->right.get();
        while (successor->left) {
            successor = successor->left.get();
        }
        node->key = successor->key;
        bool successor_removed = false;
        node->right = Remove(std::move(node->right), successor->key, successor_removed);
    }

    if (!removed) {
        return node;
    }
    return Balance(std::move(node));
}

int AVLTree::NodeCount() const
{
    return NodeCount(root_);
}

int AVLTree::NodeCount(const unique_ptr<Node>& node) const
{
    if (!node) {
        return 0;
    }
    return 1 + NodeCount(node->left) + NodeCount(node->right);
}

long long AVLTree::RotationCount() const
{
    return rotation_count_;
}

}  // namespace yatds::search::tree
