#ifndef YATDS_SEARCH_PROJECT_RETRIEVAL_H_
#define YATDS_SEARCH_PROJECT_RETRIEVAL_H_

#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "bst_avl.h"
#include "data_store.h"
#include "record.h"
#include "trie.h"

namespace yatds::search::project {

// 一次查询的结果：查询条件、所用结构、命中条数、比较次数、命中记录。
struct RetrievalResult {
    std::string condition;           // 查询条件的文字描述，如 "ID = 1001"
    std::string structure;           // 本次查询使用的查找结构
    bool found = false;              // 精确查找是否命中；列表查询表示是否有结果
    size_t matched = 0;              // 命中记录条数（= records.size()）
    int comparisons = 0;             // 关键字 / 字符比较次数（倒排索引记哈希探测次数）
    std::vector<Record> records;     // 命中的记录
    std::vector<std::string> terms;  // Trie 枚举出的匹配标题（仅前缀查询填充）
};

// 索引规模与结构统计，供界面「查询统计」与性能测评使用。
struct RetrievalStats {
    size_t records = 0;
    size_t distinct_titles = 0;
    size_t distinct_keywords = 0;
    size_t distinct_categories = 0;
    int id_tree_height = 0;
    int id_tree_nodes = 0;
    long long id_tree_rotations = 0;
    int title_trie_nodes = 0;
    int title_trie_height = 0;
    double average_heat = 0.0;
    // 各分类条数，按分类名升序，便于界面稳定展示。
    std::vector<std::pair<std::string, size_t>> category_counts;
};

// 子项目一的检索核心，维护四种索引：
//   1. 按 ID 的 AVL 树        —— 精确查找与动态维护（O(log n)）；
//   2. 按标题的 Trie          —— 标题前缀查找（逐字符路径匹配）；
//   3. 按关键词的倒排索引     —— 关键词 -> 记录 ID 列表（unordered_map）；
//   4. 按分类的倒排索引       —— 分类   -> 记录 ID 列表（unordered_map）。
// 另外构造期按 heat 降序维护一份有序表（heat_order_），供「热门资料 Top K」直接切片。
//
// 记录本体存放在 records_ 中；AVL 树里只存 ID 作为关键字，查得命中后再通过
// id_position_ 取回记录本体（相当于「索引 + 存储」两层）。
//
// 动态维护：AddRecord / RemoveRecord / UpdateRecord 通过 DataStore& 同步修改
// 数据仓库与全部索引（AVL 树、Trie、关键词倒排、分类倒排、热门榜），
// 保证 DataStore::All() 与索引始终一致；校验失败时 DataStore 与索引都不变。
class Retrieval {
 public:
    Retrieval() = default;
    explicit Retrieval(const std::vector<Record>& records);

    // 用全部记录重建四种索引；重复调用会整体替换旧索引。
    // 要求输入的记录 ID 唯一（DataStore::Load 已保证）。
    void Build(const std::vector<Record>& records);

    // ---- 查询 ----

    // 按 ID 精确查找（AVL 树）：命中返回单条记录与查找比较次数。
    RetrievalResult SearchById(int id) const;

    // 按标题前缀查找（Trie）：返回所有以 prefix 开头的标题对应的记录，
    // terms 中给出 Trie 枚举出的匹配标题。
    RetrievalResult SearchByTitlePrefix(const std::string& prefix) const;

    // 按关键词查找（关键词倒排索引）：返回包含该关键词的全部记录。
    RetrievalResult SearchByKeyword(const std::string& keyword) const;

    // 按分类筛选（分类倒排索引）：返回该分类下的全部记录。
    RetrievalResult FilterByCategory(const std::string& category) const;

    // 热门资料 Top K：按 heat 降序（热度相同按 ID 升序）取前 k 条。
    RetrievalResult TopK(int k) const;

    // 查询统计：总数、各分类条数、关键词种类数、平均热度、结构统计。
    RetrievalStats Stats() const;

    // 记录条数 / 是否为空 / 全部记录（供界面遍历）。
    size_t Count() const;
    bool Empty() const;
    const std::vector<Record>& Records() const;

    // ---- 动态维护（同时更新 DataStore 与全部索引，失败时两边都不变） ----

    // 新增记录：ID 不能重复，记录需通过 ValidateRecord。
    bool AddRecord(DataStore& store, const Record& record, std::string& error);

    // 按 ID 删除记录。
    bool RemoveRecord(DataStore& store, int id, std::string& error);

    // 按 old_id 找到旧记录并整体替换为 record（record.id 可以与 old_id 不同，
    // 但不能与其他已有记录重复）。旧、新记录的标题 / 关键词 / 分类 / 热度变化
    // 都会同步到四种索引与热门榜。
    bool UpdateRecord(DataStore& store, int old_id, const Record& record, std::string& error);

 private:
    // 把一条记录加入四种索引与热门榜（记录需已在 records_ 中，id_position_ 已就位）。
    void IndexRecord(const Record& record);
    // 把一条记录从四种索引与热门榜中移除（Trie 仅在标题不再被其他记录使用时才删词）。
    void UnindexRecord(const Record& record);
    // 按 heat 降序（同热度按 ID 升序）把 id 插入热门榜有序表。
    void InsertHeatOrder(int id);
    // 从 records_ 的 id_position_ 中重建 ID -> 下标映射。
    void ReindexPositions();
    // 从倒排索引的某个键的 ID 列表中删除 id，列表空了就把键一并删掉。
    static void RemoveIdFromIndex(std::unordered_map<std::string, std::vector<int>>& index,
                                  const std::string& key, int id);
    // 按 ID 取记录本体，找不到返回 nullptr。
    const Record* FindRecord(int id) const;

    std::vector<Record> records_;  // 记录本体，顺序与 Build 的输入一致

    // 索引 1：ID 的 AVL 树（关键字 = 记录 ID）。
    yatds::search::tree::AVLTree id_tree_;
    // ID -> 记录在 records_ 中的下标，命中后取记录本体用。
    std::unordered_map<int, size_t> id_position_;

    // 索引 2：标题的 Trie。
    yatds::search::trie::Trie title_trie_;
    // 标题 -> 记录 ID 列表（同名标题可能对应多条记录）。
    std::unordered_map<std::string, std::vector<int>> title_index_;

    // 索引 3：关键词倒排索引：关键词 -> 记录 ID 列表。
    std::unordered_map<std::string, std::vector<int>> keyword_index_;

    // 索引 4：分类倒排索引：分类 -> 记录 ID 列表。
    std::unordered_map<std::string, std::vector<int>> category_index_;

    // 热门榜：按 heat 降序（同热度按 ID 升序）排好的记录 ID。
    std::vector<int> heat_order_;
};

}  // namespace yatds::search::project

#endif  // YATDS_SEARCH_PROJECT_RETRIEVAL_H_
