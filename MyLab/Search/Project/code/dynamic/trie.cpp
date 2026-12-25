#include "trie.h"

#include <algorithm>

namespace yatds::search::trie {

// 约定：
//   - 根节点 root_ 本身不存字符；从根出发每走一条边消耗一个字符；
//   - is_word 标记「从根到该节点的路径拼成的字符串是一个完整的词」，
//     因此 "do" 是 "dog" 的前缀时，o 节点同时可以是 is_word 且有孩子 g；
//   - 空字符串是合法词，落在根节点上（root_.is_word = true）；
//   - NodeCount() 含根节点，Height() 为最长词长度（边数），空 Trie 为 0。

// 在 node 的孩子里按字符线性查找；没找到返回 nullptr。
Trie::Node* Trie::FindChild(Node* node, char ch) const
{
    for (const auto& entry : node->children) {
        if (entry.first == ch) {
            return entry.second.get();
        }
    }
    return nullptr;
}

const Trie::Node* Trie::FindChild(const Node* node, char ch) const
{
    for (const auto& entry : node->children) {
        if (entry.first == ch) {
            return entry.second.get();
        }
    }
    return nullptr;
}

// 插入：从根出发逐字符前进，缺失的孩子就新建，走完后把终点标记为词尾。
// 重复插入同一个词只会再次置位 is_word，不新增节点。
void Trie::Insert(const string& word)
{
    Node* node = &root_;
    for (char ch : word) {
        Node* child = FindChild(node, ch);
        if (child == nullptr) {
            node->children.push_back(std::make_pair(ch, std::make_unique<Node>()));
            child = node->children.back().second.get();
        }
        node = child;
    }
    node->is_word = true;
}

// 查找：沿字符路径走到终点，只有终点 is_word 为真才算命中。
bool Trie::Search(const string& word) const
{
    const Node* node = &root_;
    for (char ch : word) {
        node = FindChild(node, ch);
        if (node == nullptr) {
            return false;
        }
    }
    return node->is_word;
}

// 前缀判定：只看路径是否存在，不要求终点是完整词。
// 空前缀对任何非空路径都成立（根节点总是存在），返回 true。
bool Trie::StartsWith(const string& prefix) const
{
    const Node* node = &root_;
    for (char ch : prefix) {
        node = FindChild(node, ch);
        if (node == nullptr) {
            return false;
        }
    }
    return true;
}

// 删除：先确认词存在，再递归清理。
// 只有「不再是任何词的前缀、且自身不是词尾」的节点才会被回收：
//   - 公共前缀节点还有别的孩子 -> 保留；
//   - 该节点自身仍是另一个词的词尾 -> 保留。
// 返回 true 表示「node 这棵子树已无用，调用者可以把它从孩子表里摘掉」。
bool Trie::Remove(Node* node, const string& word, size_t depth)
{
    if (depth == word.size()) {
        node->is_word = false;          // 取消词尾标记
        return node->children.empty();  // 无孩子才允许回收
    }

    Node* child = FindChild(node, word[depth]);
    if (child == nullptr) {
        return false;  // 路径不存在（调用前已 Search 校验，这里兜底）
    }

    const bool child_removed = Remove(child, word, depth + 1);
    if (!child_removed) {
        return false;
    }

    // 摘掉已经被判定为无用的孩子节点（释放其内存）。
    for (auto it = node->children.begin(); it != node->children.end(); ++it) {
        if (it->second.get() == child) {
            node->children.erase(it);
            break;
        }
    }
    return node->children.empty() && !node->is_word;
}

bool Trie::Remove(const string& word)
{
    if (!Search(word)) {
        return false;  // 词不存在，什么都不改
    }
    // 根节点永远保留，返回值只对上层递归有意义，这里忽略。
    Remove(&root_, word, 0);
    return true;
}

// 枚举以 prefix 开头的全部词：先沿 prefix 走到节点，再对子树做 DFS。
vector<string> Trie::WordsWithPrefix(const string& prefix) const
{
    vector<string> words;
    const Node* node = &root_;
    for (char ch : prefix) {
        node = FindChild(node, ch);
        if (node == nullptr) {
            return words;  // 前缀路径不存在
        }
    }
    string current = prefix;
    CollectWords(node, current, words);
    return words;
}

// DFS 收集子树中的词尾节点：current 是「从根走到 node 拼出的字符串」。
void Trie::CollectWords(const Node* node, string& current, vector<string>& output) const
{
    if (node->is_word) {
        output.push_back(current);
    }
    for (const auto& entry : node->children) {
        current.push_back(entry.first);
        CollectWords(entry.second.get(), current, output);
        current.pop_back();
    }
}

int Trie::NodeCount() const
{
    return NodeCount(&root_);
}

int Trie::NodeCount(const Node* node) const
{
    int count = 1;  // 计入自身
    for (const auto& entry : node->children) {
        count += NodeCount(entry.second.get());
    }
    return count;
}

int Trie::Height() const
{
    return Height(&root_);
}

int Trie::Height(const Node* node) const
{
    int best = 0;
    for (const auto& entry : node->children) {
        best = std::max(best, 1 + Height(entry.second.get()));
    }
    return best;
}

}  // namespace yatds::search::trie
