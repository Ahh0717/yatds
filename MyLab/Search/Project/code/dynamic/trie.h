#ifndef YATDS_SEARCH_BASELINE_TRIE_H_
#define YATDS_SEARCH_BASELINE_TRIE_H_

#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace yatds::search::trie {

class Trie {
 public:
  void Insert(const string& word);
  bool Search(const string& word) const;
  bool StartsWith(const string& prefix) const;
  bool Remove(const string& word);

  // 枚举以 prefix 开头的全部词（depth-first，按孩子插入顺序）。
  // prefix 路径不存在时返回空列表。
  vector<string> WordsWithPrefix(const string& prefix) const;

  // 只读统计接口（项目副本追加，供性能测评读取）。
  int NodeCount() const;  // 节点总数，含根节点（空 Trie 为 1）
  int Height() const;     // 最长词长度，按边数计（空 Trie 为 0）

 private:
  struct Node {
    bool is_word = false;
    vector<pair<char, unique_ptr<Node>>> children;
  };

  Node* FindChild(Node* node, char ch) const;
  const Node* FindChild(const Node* node, char ch) const;
  bool Remove(Node* node, const string& word, size_t depth);
  void CollectWords(const Node* node, string& current, vector<string>& output) const;
  int NodeCount(const Node* node) const;
  int Height(const Node* node) const;

  Node root_;
};

}  // namespace yatds::search::trie

#endif  // YATDS_SEARCH_BASELINE_TRIE_H_
