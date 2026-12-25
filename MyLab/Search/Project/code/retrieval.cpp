#include "retrieval.h"

#include <algorithm>
#include <utility>

namespace yatds::search::project {

namespace {

// 把结果记录按 ID 升序排好，保证列表类查询的展示顺序稳定。
void SortById(std::vector<Record>& records)
{
    std::sort(records.begin(), records.end(), [](const Record& a, const Record& b) {
        return a.id < b.id;
    });
}

// 同一条记录里可能有重复关键词，去重后逐个处理，避免倒排列表里出现重复 ID。
std::vector<std::string> UniqueKeywords(const std::vector<std::string>& keywords)
{
    std::vector<std::string> unique;
    unique.reserve(keywords.size());
    for (const std::string& keyword : keywords) {
        if (std::find(unique.begin(), unique.end(), keyword) == unique.end()) {
            unique.push_back(keyword);
        }
    }
    return unique;
}

}  // namespace

Retrieval::Retrieval(const std::vector<Record>& records)
{
    Build(records);
}

void Retrieval::Build(const std::vector<Record>& records)
{
    records_ = records;

    // 清空旧索引。
    id_tree_ = yatds::search::tree::AVLTree{};
    title_trie_ = yatds::search::trie::Trie{};
    id_position_.clear();
    title_index_.clear();
    keyword_index_.clear();
    category_index_.clear();
    heat_order_.clear();

    for (size_t i = 0; i < records_.size(); ++i) {
        id_position_[records_[i].id] = i;
    }
    for (const Record& rec : records_) {
        IndexRecord(rec);
    }
}

// ============================================================================
// 动态维护
// ============================================================================

void Retrieval::IndexRecord(const Record& record)
{
    // 索引 1：ID 进 AVL 树。
    id_tree_.Insert(record.id);

    // 索引 2：标题进 Trie 与标题 -> ID 表。
    title_trie_.Insert(record.title);
    title_index_[record.title].push_back(record.id);

    // 索引 3：每个关键词指向本记录的 ID（同一条记录内去重）。
    for (const std::string& keyword : UniqueKeywords(record.keywords)) {
        keyword_index_[keyword].push_back(record.id);
    }

    // 索引 4：分类 -> ID。
    category_index_[record.category].push_back(record.id);

    // 热门榜：按 heat 降序（同热度按 ID 升序）插入有序表。
    InsertHeatOrder(record.id);
}

void Retrieval::UnindexRecord(const Record& record)
{
    // 索引 1：ID 从 AVL 树删除。
    id_tree_.Remove(record.id);

    // 索引 2：标题从标题表删除；只有没有任何记录再用这个标题时，才从 Trie 删词。
    RemoveIdFromIndex(title_index_, record.title, record.id);
    const auto title_it = title_index_.find(record.title);
    if (title_it == title_index_.end()) {
        title_trie_.Remove(record.title);
    }

    // 索引 3：关键词倒排索引。
    for (const std::string& keyword : UniqueKeywords(record.keywords)) {
        RemoveIdFromIndex(keyword_index_, keyword, record.id);
    }

    // 索引 4：分类倒排索引。
    RemoveIdFromIndex(category_index_, record.category, record.id);

    // 热门榜：从有序表里移除该 ID。
    for (auto it = heat_order_.begin(); it != heat_order_.end(); ++it) {
        if (*it == record.id) {
            heat_order_.erase(it);
            break;
        }
    }
}

void Retrieval::InsertHeatOrder(int id)
{
    const Record* record = FindRecord(id);
    if (record == nullptr) {
        return;
    }
    // 找到第一个「应该排在它后面」的位置：heat 更小，或 heat 相同但 ID 更大。
    size_t pos = 0;
    while (pos < heat_order_.size()) {
        const Record* other = FindRecord(heat_order_[pos]);
        if (other == nullptr) {
            ++pos;
            continue;
        }
        const bool goes_before = record->heat > other->heat ||
                                 (record->heat == other->heat && record->id < other->id);
        if (goes_before) {
            break;
        }
        ++pos;
    }
    heat_order_.insert(heat_order_.begin() + static_cast<std::ptrdiff_t>(pos), id);
}

void Retrieval::ReindexPositions()
{
    id_position_.clear();
    for (size_t i = 0; i < records_.size(); ++i) {
        id_position_[records_[i].id] = i;
    }
}

void Retrieval::RemoveIdFromIndex(std::unordered_map<std::string, std::vector<int>>& index,
                                  const std::string& key, int id)
{
    const auto it = index.find(key);
    if (it == index.end()) {
        return;
    }
    std::vector<int>& ids = it->second;
    ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
    if (ids.empty()) {
        index.erase(it);  // 该关键词 / 分类已无记录引用，整条索引删掉
    }
}

const Record* Retrieval::FindRecord(int id) const
{
    const auto it = id_position_.find(id);
    if (it == id_position_.end()) {
        return nullptr;
    }
    return &records_[it->second];
}

bool Retrieval::AddRecord(DataStore& store, const Record& record, std::string& error)
{
    // 先改数据仓库：校验失败 / ID 重复时 store 不变，索引也不动。
    if (!store.Add(record)) {
        error = store.LastError();
        return false;
    }

    // 与 store 保持一致，再更新四种索引与热门榜。
    records_.push_back(record);
    id_position_[record.id] = records_.size() - 1;
    IndexRecord(record);
    error.clear();
    return true;
}

bool Retrieval::RemoveRecord(DataStore& store, int id, std::string& error)
{
    const Record* existing = store.FindById(id);
    if (existing == nullptr) {
        error = "删除失败: 不存在 ID 为 " + std::to_string(id) + " 的记录";
        return false;
    }
    const Record old_record = *existing;

    if (!store.Remove(id)) {
        error = store.LastError();
        return false;
    }

    UnindexRecord(old_record);
    for (auto it = records_.begin(); it != records_.end(); ++it) {
        if (it->id == id) {
            records_.erase(it);
            break;
        }
    }
    ReindexPositions();
    error.clear();
    return true;
}

bool Retrieval::UpdateRecord(DataStore& store, int old_id, const Record& record, std::string& error)
{
    // 先改数据仓库并拿到旧记录：校验失败 / 新 ID 与其他记录冲突 / 旧 ID 不存在时
    // store 不变，直接返回。
    Record old_record;
    if (!store.Update(old_id, record, &old_record)) {
        error = store.LastError();
        return false;
    }

    // 先清旧索引，再写新记录，再建新索引。
    UnindexRecord(old_record);
    for (Record& existing : records_) {
        if (existing.id == old_id) {
            existing = record;
            break;
        }
    }
    ReindexPositions();
    IndexRecord(record);
    error.clear();
    return true;
}

// ============================================================================
// 查询
// ============================================================================

RetrievalResult Retrieval::SearchById(int id) const
{
    RetrievalResult result;
    result.condition = "ID = " + std::to_string(id);
    result.structure = "AVL 树";

    // 在 AVL 树里按 ID 查找：既有命中与否，也有比较次数。
    const yatds::search::tree::SearchResult hit = id_tree_.Search(id);
    result.comparisons = hit.comparisons;
    if (hit.found) {
        const Record* record = FindRecord(id);
        if (record != nullptr) {
            result.records.push_back(*record);
            result.found = true;
            result.matched = 1;
        }
    }
    return result;
}

RetrievalResult Retrieval::SearchByTitlePrefix(const std::string& prefix) const
{
    RetrievalResult result;
    result.condition = "标题前缀 = " + prefix;
    result.structure = "Trie";

    // 用 Trie 枚举以 prefix 开头的全部标题。
    result.terms = title_trie_.WordsWithPrefix(prefix);
    // Trie 的比较次数按前缀字符数计：沿前缀路径逐字符匹配，O(m)。
    result.comparisons = static_cast<int>(prefix.size());

    // 由标题回填记录 ID，再取记录本体（按 ID 排好）。
    std::vector<int> ids;
    for (const std::string& title : result.terms) {
        const auto it = title_index_.find(title);
        if (it == title_index_.end()) {
            continue;
        }
        ids.insert(ids.end(), it->second.begin(), it->second.end());
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());

    result.records.reserve(ids.size());
    for (int id : ids) {
        const Record* record = FindRecord(id);
        if (record != nullptr) {
            result.records.push_back(*record);
        }
    }
    SortById(result.records);

    result.matched = result.records.size();
    result.found = !result.records.empty();
    return result;
}

RetrievalResult Retrieval::SearchByKeyword(const std::string& keyword) const
{
    RetrievalResult result;
    result.condition = "关键词 = " + keyword;
    result.structure = "关键词倒排索引";
    result.comparisons = 1;  // 一次哈希定位

    const auto it = keyword_index_.find(keyword);
    if (it != keyword_index_.end()) {
        result.records.reserve(it->second.size());
        for (int id : it->second) {
            const Record* record = FindRecord(id);
            if (record != nullptr) {
                result.records.push_back(*record);
            }
        }
    }
    SortById(result.records);

    result.matched = result.records.size();
    result.found = !result.records.empty();
    return result;
}

RetrievalResult Retrieval::FilterByCategory(const std::string& category) const
{
    RetrievalResult result;
    result.condition = "分类 = " + category;
    result.structure = "分类倒排索引";
    result.comparisons = 1;  // 一次哈希定位

    const auto it = category_index_.find(category);
    if (it != category_index_.end()) {
        result.records.reserve(it->second.size());
        for (int id : it->second) {
            const Record* record = FindRecord(id);
            if (record != nullptr) {
                result.records.push_back(*record);
            }
        }
    }
    SortById(result.records);

    result.matched = result.records.size();
    result.found = !result.records.empty();
    return result;
}

RetrievalResult Retrieval::TopK(int k) const
{
    RetrievalResult result;
    result.condition = "热门 Top " + std::to_string(k);
    result.structure = "热度有序表（按 heat 降序）";
    result.comparisons = 0;  // 直接取已排好序的前 k 条，不做关键字比较

    if (k > 0) {
        const size_t limit = std::min(static_cast<size_t>(k), heat_order_.size());
        result.records.reserve(limit);
        for (size_t i = 0; i < limit; ++i) {
            const Record* record = FindRecord(heat_order_[i]);
            if (record != nullptr) {
                result.records.push_back(*record);
            }
        }
    }

    result.matched = result.records.size();
    result.found = !result.records.empty();
    return result;
}

RetrievalStats Retrieval::Stats() const
{
    RetrievalStats stats;
    stats.records = records_.size();
    stats.distinct_titles = title_index_.size();
    stats.distinct_keywords = keyword_index_.size();
    stats.distinct_categories = category_index_.size();
    stats.id_tree_height = id_tree_.Height();
    stats.id_tree_nodes = id_tree_.NodeCount();
    stats.id_tree_rotations = id_tree_.RotationCount();
    stats.title_trie_nodes = title_trie_.NodeCount();
    stats.title_trie_height = title_trie_.Height();

    // 平均热度。
    long long heat_sum = 0;
    for (const Record& record : records_) {
        heat_sum += record.heat;
    }
    stats.average_heat = records_.empty()
                             ? 0.0
                             : static_cast<double>(heat_sum) / static_cast<double>(records_.size());

    // 各分类条数，按分类名升序。
    stats.category_counts.reserve(category_index_.size());
    for (const auto& entry : category_index_) {
        stats.category_counts.emplace_back(entry.first, entry.second.size());
    }
    std::sort(stats.category_counts.begin(), stats.category_counts.end(),
              [](const std::pair<std::string, size_t>& a, const std::pair<std::string, size_t>& b) {
                  return a.first < b.first;
              });
    return stats;
}

size_t Retrieval::Count() const
{
    return records_.size();
}

bool Retrieval::Empty() const
{
    return records_.empty();
}

const std::vector<Record>& Retrieval::Records() const
{
    return records_;
}

}  // namespace yatds::search::project
