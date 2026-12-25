#include "benchmark.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <unordered_set>

#include "bst_avl.h"
#include "indexed_sequential_search.h"
#include "ordered_search.h"
#include "search.h"
#include "trie.h"

namespace yatds::search::project {

namespace {

using Clock = std::chrono::steady_clock;

double ElapsedMs(Clock::time_point begin, Clock::time_point end)
{
    return std::chrono::duration<double, std::milli>(end - begin).count();
}

double ElapsedUs(Clock::time_point begin, Clock::time_point end)
{
    return std::chrono::duration<double, std::micro>(end - begin).count();
}

std::string FormatFixed(double value, int precision)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << value;
    return out.str();
}

// 静态结构名 -> 中文显示名。
std::string StructureLabel(const std::string& structure)
{
    if (structure == "sequential") {
        return "顺序查找";
    }
    if (structure == "sentinel_sequential") {
        return "哨兵顺序查找";
    }
    if (structure == "binary_search") {
        return "有序表二分查找";
    }
    if (structure == "indexed_sequential") {
        return "索引顺序表";
    }
    return structure;
}

// 动态结构用哪一组规模：近乎有序数据只测到 sorted_sizes
// （BST 在有序数据上建树 O(n^2)、查找 O(n)，n = 100000 时耗时过长）。
std::vector<int> DynamicSizeListFor(const BenchmarkConfig& config, const std::string& dataset)
{
    return dataset == "nearly_sorted" ? config.sorted_sizes : config.sizes;
}

// 生成一个数据集（随机种子固定，可复现）：
//   random        : n 个互不相同的随机整数，取值 0..10n，顺序打乱；
//   nearly_sorted : 1..n 升序后做 max(1, n/50) 次相邻交换；
//   duplicates    : 仅 n/20 个不同关键字（取值 1..n/20），随机重复 n 次。
std::vector<int> GenerateDataset(const std::string& dataset, int n, std::mt19937& rng)
{
    std::vector<int> keys;
    keys.reserve(static_cast<size_t>(n));
    if (n <= 0) {
        return keys;
    }

    if (dataset == "random") {
        const int range = n * 10 + 1;  // 候选值 [0, 10n]
        std::vector<char> used(static_cast<size_t>(range), 0);
        std::uniform_int_distribution<int> dist(0, range - 1);
        while (static_cast<int>(keys.size()) < n) {
            const int value = dist(rng);
            if (used[static_cast<size_t>(value)] == 0) {
                used[static_cast<size_t>(value)] = 1;
                keys.push_back(value);
            }
        }
        std::shuffle(keys.begin(), keys.end(), rng);
        return keys;
    }

    if (dataset == "nearly_sorted") {
        for (int i = 0; i < n; ++i) {
            keys.push_back(i + 1);
        }
        if (n >= 2) {
            const int swaps = std::max(1, n / 50);
            std::uniform_int_distribution<int> dist(0, n - 2);
            for (int s = 0; s < swaps; ++s) {
                const int j = dist(rng);
                std::swap(keys[static_cast<size_t>(j)], keys[static_cast<size_t>(j + 1)]);
            }
        }
        return keys;
    }

    if (dataset == "duplicates") {
        const int pool = std::max(2, n / 20);
        std::uniform_int_distribution<int> dist(1, pool);
        for (int i = 0; i < n; ++i) {
            keys.push_back(dist(rng));
        }
        return keys;
    }

    return keys;
}

// 成功查询样本：从已有 key 里均匀抽（可重复）。
std::vector<int> MakeSuccessQueries(const std::vector<int>& keys, int count, std::mt19937& rng)
{
    std::vector<int> queries;
    if (keys.empty() || count <= 0) {
        return queries;
    }
    queries.reserve(static_cast<size_t>(count));
    std::uniform_int_distribution<size_t> dist(0, keys.size() - 1);
    for (int i = 0; i < count; ++i) {
        queries.push_back(keys[dist(rng)]);
    }
    return queries;
}

// 失败查询样本：在 [min - count, max + count] 里拒绝采样，只取不存在的 key；
// 若采样次数用尽仍不够（极小的值域），用 max 之后的连续整数补齐。
std::vector<int> MakeFailQueries(const std::vector<int>& keys,
                                 const std::unordered_set<int>& present, int count,
                                 std::mt19937& rng)
{
    std::vector<int> queries;
    if (keys.empty() || count <= 0) {
        return queries;
    }
    queries.reserve(static_cast<size_t>(count));
    const auto minmax = std::minmax_element(keys.begin(), keys.end());
    const long long low = static_cast<long long>(*minmax.first) - count;
    const long long high = static_cast<long long>(*minmax.second) + count;
    std::uniform_int_distribution<long long> dist(low, high);

    const int max_attempts = count * 200 + 1000;
    for (int attempts = 0; static_cast<int>(queries.size()) < count && attempts < max_attempts;
         ++attempts) {
        const long long value = dist(rng);
        if (value < -2147483647LL || value > 2147483647LL) {
            continue;
        }
        const int key = static_cast<int>(value);
        if (present.count(key) == 0) {
            queries.push_back(key);
        }
    }
    long long next = static_cast<long long>(*minmax.second) + 1;
    while (static_cast<int>(queries.size()) < count) {
        const int key = static_cast<int>(next);
        if (present.count(key) == 0) {
            queries.push_back(key);
        }
        ++next;
    }
    return queries;
}

// 动态结构批量插入用的新 key：互不相同、且不在原数据集里。
std::vector<int> MakeInsertBatch(int n, const std::unordered_set<int>& present, int count,
                                 std::mt19937& rng)
{
    std::vector<int> keys;
    if (count <= 0) {
        return keys;
    }
    keys.reserve(static_cast<size_t>(count));
    // 候选值域比原数据集宽，保证有足够空间抽到 count 个不在原数据集里的新 key。
    const int high = std::max(n * 10 + 1, count * 4 + 16);
    std::uniform_int_distribution<int> dist(0, high - 1);
    std::unordered_set<int> chosen;
    const int max_attempts = count * 100 + 1000;
    for (int attempts = 0; static_cast<int>(keys.size()) < count && attempts < max_attempts;
         ++attempts) {
        const int value = dist(rng);
        if (present.count(value) != 0 || chosen.count(value) != 0) {
            continue;
        }
        chosen.insert(value);
        keys.push_back(value);
    }
    long long next = high;
    while (static_cast<int>(keys.size()) < count) {  // 兜底：往后取未使用的值
        const int key = static_cast<int>(next);
        ++next;
        if (present.count(key) == 0 && chosen.count(key) == 0) {
            chosen.insert(key);
            keys.push_back(key);
        }
    }
    return keys;
}

struct QueryMeasure {
    double avg_comparisons_success = 0.0;
    double avg_comparisons_fail = 0.0;
    double avg_time_success_us = 0.0;
    double avg_time_fail_us = 0.0;
    bool ok = true;
};

// 用同样的成功 / 失败查询样本测一个查找函数：累计比较次数与耗时。
// fn(int key) 的返回值只需有 found 与 comparisons 两个字段。
template <typename SearchFn>
QueryMeasure MeasureSearch(const std::vector<int>& success, const std::vector<int>& fail,
                           SearchFn fn)
{
    QueryMeasure measure;

    long long comparisons_success = 0;
    const Clock::time_point s0 = Clock::now();
    for (int key : success) {
        const auto result = fn(key);
        comparisons_success += result.comparisons;
        measure.ok = measure.ok && result.found;
    }
    const Clock::time_point s1 = Clock::now();

    long long comparisons_fail = 0;
    const Clock::time_point f0 = Clock::now();
    for (int key : fail) {
        const auto result = fn(key);
        comparisons_fail += result.comparisons;
        measure.ok = measure.ok && !result.found;
    }
    const Clock::time_point f1 = Clock::now();

    if (!success.empty()) {
        measure.avg_comparisons_success =
            static_cast<double>(comparisons_success) / static_cast<double>(success.size());
        measure.avg_time_success_us = ElapsedUs(s0, s1) / static_cast<double>(success.size());
    }
    if (!fail.empty()) {
        measure.avg_comparisons_fail =
            static_cast<double>(comparisons_fail) / static_cast<double>(fail.size());
        measure.avg_time_fail_us = ElapsedUs(f0, f1) / static_cast<double>(fail.size());
    }
    return measure;
}

// ---- 动态结构（BST / AVL）----

// 建树阶段发生的单次旋转次数：BST 恒为 0，AVL 读 RotationCount()。
long long RotationsOf(const yatds::search::tree::BinarySearchTree&)
{
    return 0;
}

long long RotationsOf(const yatds::search::tree::AVLTree& tree)
{
    return tree.RotationCount();
}

// 用同一组数据、同一批查询和同一批插入 / 删除 key 测一棵树（BST 或 AVL）：
//   1. 逐个 Insert 建树（计时、读树高 / 节点数 / 旋转次数）；
//   2. 用成功 / 失败查询样本测比较次数与耗时；
//   3. 批量插入一组新 key（固定个数，计时）；
//   4. 从当前全部 key 里随机删一组 key（固定个数，计时）。
// Tree 只需具备 Insert / Remove / Search / InOrder / Height / NodeCount。
template <typename Tree>
DynamicBenchmarkRow RunTreeBenchmark(const std::string& dataset, int n,
                                     const std::string& structure, const std::vector<int>& keys,
                                     const std::vector<int>& success, const std::vector<int>& fail,
                                     const std::vector<int>& insert_keys,
                                     const std::vector<int>& delete_keys)
{
    DynamicBenchmarkRow row;
    row.dataset = dataset;
    row.n = n;
    row.structure = structure;

    // 1. 建树。
    Tree tree;
    const Clock::time_point b0 = Clock::now();
    for (int key : keys) {
        tree.Insert(key);
    }
    const Clock::time_point b1 = Clock::now();
    row.build_ms = ElapsedMs(b0, b1);
    row.height = tree.Height();
    row.nodes = tree.NodeCount();
    row.rotations = RotationsOf(tree);
    const int nodes_after_build = tree.NodeCount();

    // 2. 查找成功 / 失败的平均比较次数与单次耗时。
    const QueryMeasure m = MeasureSearch(
        success, fail, [&tree](int key) { return tree.Search(key); });
    row.avg_comparisons_success = m.avg_comparisons_success;
    row.avg_comparisons_fail = m.avg_comparisons_fail;
    row.avg_time_success_us = m.avg_time_success_us;
    row.avg_time_fail_us = m.avg_time_fail_us;
    bool ok = m.ok;

    // 3. 批量插入。
    row.insert_ops = static_cast<int>(insert_keys.size());
    bool insert_all_ok = true;
    const Clock::time_point i0 = Clock::now();
    for (int key : insert_keys) {
        if (!tree.Insert(key)) {
            insert_all_ok = false;
        }
    }
    const Clock::time_point i1 = Clock::now();
    row.insert_ms = ElapsedMs(i0, i1);
    const bool nodes_grew = tree.NodeCount() == nodes_after_build + row.insert_ops;

    // 4. 批量删除。
    row.delete_ops = static_cast<int>(delete_keys.size());
    bool delete_all_ok = true;
    const Clock::time_point d0 = Clock::now();
    for (int key : delete_keys) {
        if (!tree.Remove(key)) {
            delete_all_ok = false;
        }
    }
    const Clock::time_point d1 = Clock::now();
    row.delete_ms = ElapsedMs(d0, d1);
    const bool nodes_shrunk = tree.NodeCount() == nodes_after_build + row.insert_ops - row.delete_ops;

    // 删除后中序遍历仍应有序，且节点个数与 NodeCount() 一致。
    const std::vector<int> remaining = tree.InOrder();
    const bool in_order_sorted = std::is_sorted(remaining.begin(), remaining.end());
    const bool remaining_ok = static_cast<int>(remaining.size()) == tree.NodeCount();
    ok = ok && insert_all_ok && delete_all_ok && nodes_grew && nodes_shrunk && in_order_sorted &&
         remaining_ok;

    row.queries_ok = ok;
    return row;
}

// ---- Trie 字符串数据集 ----

// 24 个双字符音节：生成「首音节 + 中音节 + 1 位序列字符」的 5 字符词，
// 词与词之间共享 2 字符音节前缀，用来观察 Trie 的前缀共享。
const std::vector<std::string>& Syllables()
{
    static const std::vector<std::string> kSyllables = {
        "al", "an", "ar", "ba", "be", "bi", "ca", "co", "da", "de", "di", "fa",
        "fi", "ga", "go", "ha", "he", "ka", "ki", "la", "le", "ma", "me", "na"};
    return kSyllables;
}

const std::string& SerialChars()
{
    static const std::string kSerial = "0123456789abcdefghijklmnopqrstuvwxyz";
    return kSerial;
}

// 带公共前缀的词表：24 × 24 × 36 = 20736 个互不相同的 5 字符词（词长固定为 5，
// 前 2 个字符是首音节，中间 2 个字符是中音节，最后 1 个字符是序列字符），
// 用固定种子打乱后取前 n 个；n 超过 20736 时给词追加序列字符继续扩。
std::vector<std::string> GeneratePrefixedWords(int n, std::mt19937& rng)
{
    std::vector<std::string> words;
    if (n <= 0) {
        return words;
    }
    const std::vector<std::string>& syllables = Syllables();
    const std::string& serial = SerialChars();
    std::vector<std::string> combos;
    combos.reserve(syllables.size() * syllables.size() * serial.size());
    for (const std::string& first : syllables) {
        for (const std::string& second : syllables) {
            for (char ch : serial) {
                combos.push_back(first + second + ch);
            }
        }
    }
    std::shuffle(combos.begin(), combos.end(), rng);
    words.reserve(static_cast<size_t>(n));
    size_t round = 0;
    while (static_cast<int>(words.size()) < n) {
        for (const std::string& combo : combos) {
            if (static_cast<int>(words.size()) >= n) {
                break;
            }
            if (round == 0) {
                words.push_back(combo);
            } else {
                words.push_back(combo + serial[round % serial.size()]);
            }
        }
        ++round;
    }
    return words;
}

// 随机字母数字串（对照数据集）：长度 8~12，几乎不存在公共前缀。
std::string RandomAlnumWord(std::mt19937& rng)
{
    const std::string& alphabet = SerialChars();
    std::uniform_int_distribution<int> len_dist(8, 12);
    std::uniform_int_distribution<int> ch_dist(0, static_cast<int>(alphabet.size()) - 1);
    const int len = len_dist(rng);
    std::string word;
    word.reserve(static_cast<size_t>(len));
    for (int i = 0; i < len; ++i) {
        word.push_back(alphabet[static_cast<size_t>(ch_dist(rng))]);
    }
    return word;
}

std::vector<std::string> GenerateRandomWords(int n, std::mt19937& rng)
{
    std::vector<std::string> words;
    if (n <= 0) {
        return words;
    }
    words.reserve(static_cast<size_t>(n));
    std::unordered_set<std::string> seen;
    const int max_attempts = n * 50 + 1000;
    for (int attempts = 0; static_cast<int>(words.size()) < n && attempts < max_attempts;
         ++attempts) {
        std::string word = RandomAlnumWord(rng);
        if (seen.insert(word).second) {
            words.push_back(std::move(word));
        }
    }
    long long serial = 0;
    while (static_cast<int>(words.size()) < n) {  // 兜底（正常到不了）
        std::string word = "rand" + std::to_string(serial);
        ++serial;
        if (seen.insert(word).second) {
            words.push_back(std::move(word));
        }
    }
    return words;
}

// 构造一批「不在词表里的词」，用于精确查找的失败查询样本。
//   prefixed_words : 直接枚举全部有效组合，取不在词表里的那些（确定、无重试），循环取样；
//   random_words   : 随机生成 8~12 位字母数字串，拒绝已在词表里的（几乎一次就成）。
std::vector<std::string> MakeAbsentWords(const std::string& dataset,
                                         const std::vector<std::string>& words,
                                         const std::unordered_set<std::string>& word_set,
                                         int count, std::mt19937& rng)
{
    std::vector<std::string> result;
    if (words.empty() || count <= 0) {
        return result;
    }
    result.reserve(static_cast<size_t>(count));

    if (dataset == "prefixed_words") {
        const std::vector<std::string>& syllables = Syllables();
        const std::string& serial = SerialChars();
        std::vector<std::string> absent;
        for (const std::string& first : syllables) {
            for (const std::string& second : syllables) {
                for (char ch : serial) {
                    std::string combo = first + second + ch;
                    if (word_set.count(combo) == 0) {
                        absent.push_back(std::move(combo));
                    }
                }
            }
        }
        if (!absent.empty()) {
            std::shuffle(absent.begin(), absent.end(), rng);
            for (int i = 0; i < count; ++i) {
                result.push_back(absent[static_cast<size_t>(i) % absent.size()]);
            }
            return result;
        }
    }

    const std::string& serial = SerialChars();
    const int max_attempts = count * 50 + 1000;
    for (int attempts = 0; static_cast<int>(result.size()) < count && attempts < max_attempts;
         ++attempts) {
        std::string candidate = RandomAlnumWord(rng);
        if (word_set.count(candidate) == 0) {
            result.push_back(std::move(candidate));
        }
    }
    // 兜底：给已有词追加一个字符，直到凑够数量。
    size_t i = 0;
    while (static_cast<int>(result.size()) < count) {
        std::string candidate = words[i % words.size()] + serial[i % serial.size()];
        ++i;
        if (word_set.count(candidate) == 0) {
            result.push_back(std::move(candidate));
        }
    }
    return result;
}

// 测一个 Trie：建树、节点数、树高、前缀共享率、精确查找与前缀查找耗时。
// 前缀共享率 = 1 - (节点数 - 1) / 总字符数：
//   所有词的字符数之和是把每个词独立存一份的代价，节点数 - 1 是 Trie 实际新建的节点数，
//   二者之比就是被公共前缀省下来的字符比例。
TrieBenchmarkRow RunTrieBenchmark(const std::string& dataset,
                                  const std::vector<std::string>& words, int trie_queries,
                                  std::mt19937& query_rng)
{
    TrieBenchmarkRow row;
    row.dataset = dataset;
    row.words = static_cast<int>(words.size());

    long long total_chars = 0;
    for (const std::string& word : words) {
        total_chars += static_cast<long long>(word.size());
    }
    row.total_chars = total_chars;

    // 1. 建树。
    yatds::search::trie::Trie trie;
    const Clock::time_point b0 = Clock::now();
    for (const std::string& word : words) {
        trie.Insert(word);
    }
    const Clock::time_point b1 = Clock::now();
    row.build_ms = ElapsedMs(b0, b1);
    row.nodes = trie.NodeCount();
    row.height = trie.Height();
    row.prefix_sharing =
        total_chars > 0 ? 1.0 - static_cast<double>(row.nodes - 1) / static_cast<double>(total_chars)
                        : 0.0;

    const std::unordered_set<std::string> word_set(words.begin(), words.end());
    std::uniform_int_distribution<size_t> word_dist(0, words.size() - 1);

    // 2. 精确查找：一半命中（从词表里抽），一半未命中（从词表外抽）。
    const int hit_count = trie_queries / 2;
    const int miss_count = trie_queries - hit_count;
    std::vector<std::string> hits;
    hits.reserve(static_cast<size_t>(hit_count));
    for (int i = 0; i < hit_count; ++i) {
        hits.push_back(words[word_dist(query_rng)]);
    }
    const std::vector<std::string> misses =
        MakeAbsentWords(dataset, words, word_set, miss_count, query_rng);

    bool ok = true;
    const Clock::time_point e0 = Clock::now();
    for (const std::string& word : hits) {
        if (!trie.Search(word)) {
            ok = false;
        }
    }
    for (const std::string& word : misses) {
        if (trie.Search(word)) {
            ok = false;
        }
    }
    const Clock::time_point e1 = Clock::now();
    row.exact_queries = hit_count + static_cast<int>(misses.size());
    row.exact_search_us =
        row.exact_queries > 0
            ? ElapsedUs(e0, e1) / static_cast<double>(row.exact_queries)
            : 0.0;

    // 3. 前缀查找：从词表里抽词，取其前 k 个字符作为前缀。
    //    prefixed_words 词长 5，k 取 2..4；random_words 词长 8..12，k 取 1..3。
    const int prefix_min = dataset == "prefixed_words" ? 2 : 1;
    const int prefix_max = dataset == "prefixed_words" ? 4 : 3;
    const int prefix_count = std::max(1, trie_queries / 2);
    std::uniform_int_distribution<int> len_dist(prefix_min, prefix_max);
    std::vector<std::string> prefixes;
    std::vector<std::string> sources;
    prefixes.reserve(static_cast<size_t>(prefix_count));
    sources.reserve(static_cast<size_t>(prefix_count));
    for (int i = 0; i < prefix_count; ++i) {
        const std::string& word = words[word_dist(query_rng)];
        size_t len = static_cast<size_t>(len_dist(query_rng));
        if (len > word.size()) {
            len = word.size();
        }
        prefixes.push_back(word.substr(0, len));
        sources.push_back(word);
    }

    long long total_matches = 0;
    const Clock::time_point p0 = Clock::now();
    for (const std::string& prefix : prefixes) {
        const std::vector<std::string> found = trie.WordsWithPrefix(prefix);
        total_matches += static_cast<long long>(found.size());
    }
    const Clock::time_point p1 = Clock::now();
    row.prefix_queries = prefix_count;
    row.prefix_search_us = ElapsedUs(p0, p1) / static_cast<double>(prefix_count);
    row.avg_prefix_matches = static_cast<double>(total_matches) / static_cast<double>(prefix_count);

    // 4. 校验前缀查找结果：返回的词都以 prefix 开头、都在词表里，且源词一定被命中。
    for (int i = 0; i < prefix_count && ok; ++i) {
        const std::string& prefix = prefixes[static_cast<size_t>(i)];
        const std::string& source = sources[static_cast<size_t>(i)];
        const std::vector<std::string> found = trie.WordsWithPrefix(prefix);
        bool contains_source = false;
        for (const std::string& item : found) {
            if (item.compare(0, prefix.size(), prefix) != 0 || word_set.count(item) == 0) {
                ok = false;
            }
            if (item == source) {
                contains_source = true;
            }
        }
        if (!contains_source || !trie.StartsWith(prefix)) {
            ok = false;
        }
    }

    row.queries_ok = ok;
    return row;
}

}  // namespace

Benchmark::Benchmark(BenchmarkConfig config) : config_(std::move(config))
{
}

const BenchmarkConfig& Benchmark::Config() const
{
    return config_;
}

StaticBenchmarkReport Benchmark::RunStaticBenchmark() const
{
    StaticBenchmarkReport report;
    report.config = config_;

    const std::vector<std::string> datasets = {"random", "nearly_sorted", "duplicates"};
    for (size_t d = 0; d < datasets.size(); ++d) {
        const std::string& dataset = datasets[d];
        for (int n : config_.sizes) {
            if (n <= 0) {
                continue;
            }

            // 数据集与查询样本各自用固定种子，保证整份报告可复现。
            std::mt19937 data_rng(config_.seed + 7919u * static_cast<unsigned>(d + 1) +
                                  static_cast<unsigned>(n));
            std::mt19937 query_rng(config_.seed + 104729u * static_cast<unsigned>(d + 1) +
                                   static_cast<unsigned>(n));
            const std::vector<int> keys = GenerateDataset(dataset, n, data_rng);
            const std::unordered_set<int> present(keys.begin(), keys.end());
            const std::vector<int> success =
                MakeSuccessQueries(keys, config_.success_queries, query_rng);
            const std::vector<int> fail =
                MakeFailQueries(keys, present, config_.fail_queries, query_rng);

            StaticBenchmarkRow row;
            row.dataset = dataset;
            row.n = n;

            // ---- 顺序查找：表就是原数组，建表 = 拷贝一份查找表 ----
            {
                const Clock::time_point b0 = Clock::now();
                const std::vector<int> table = keys;
                const Clock::time_point b1 = Clock::now();

                const QueryMeasure m = MeasureSearch(
                    success, fail,
                    [&table](int key) { return yatds::search::sequential::SequentialSearch(table, key); });
                row.structure = "sequential";
                row.block_size = 0;
                row.build_ms = ElapsedMs(b0, b1);
                row.avg_comparisons_success = m.avg_comparisons_success;
                row.avg_comparisons_fail = m.avg_comparisons_fail;
                row.avg_time_success_us = m.avg_time_success_us;
                row.avg_time_fail_us = m.avg_time_fail_us;
                row.queries_ok = m.ok;
                report.rows.push_back(row);
            }

            // ---- 哨兵顺序查找：同样直接查原数组，内部每次会拷贝一份放哨兵 ----
            {
                const Clock::time_point b0 = Clock::now();
                const std::vector<int> table = keys;
                const Clock::time_point b1 = Clock::now();

                const QueryMeasure m = MeasureSearch(
                    success, fail,
                    [&table](int key) {
                        return yatds::search::sequential::SentinelSequentialSearch(table, key);
                    });
                row.structure = "sentinel_sequential";
                row.block_size = 0;
                row.build_ms = ElapsedMs(b0, b1);
                row.avg_comparisons_success = m.avg_comparisons_success;
                row.avg_comparisons_fail = m.avg_comparisons_fail;
                row.avg_time_success_us = m.avg_time_success_us;
                row.avg_time_fail_us = m.avg_time_fail_us;
                row.queries_ok = m.ok;
                report.rows.push_back(row);
            }

            // ---- 有序表二分查找：建表 = 拷贝 + 排序 ----
            std::vector<int> sorted_keys = keys;
            double sort_ms = 0.0;
            {
                const Clock::time_point b0 = Clock::now();
                sorted_keys = keys;
                std::sort(sorted_keys.begin(), sorted_keys.end());
                const Clock::time_point b1 = Clock::now();
                sort_ms = ElapsedMs(b0, b1);

                const QueryMeasure m = MeasureSearch(
                    success, fail,
                    [&sorted_keys](int key) {
                        return yatds::search::ordered::BinarySearch(sorted_keys, key);
                    });
                row.structure = "binary_search";
                row.block_size = 0;
                row.build_ms = sort_ms;
                row.avg_comparisons_success = m.avg_comparisons_success;
                row.avg_comparisons_fail = m.avg_comparisons_fail;
                row.avg_time_success_us = m.avg_time_success_us;
                row.avg_time_fail_us = m.avg_time_fail_us;
                row.queries_ok = m.ok;
                report.rows.push_back(row);
            }

            // ---- 索引顺序表：块大小取 sqrt(n) 附近，建表 = 拷贝 + 排序 + 构造索引 ----
            {
                const size_t block_size =
                    std::max<size_t>(1, static_cast<size_t>(std::sqrt(static_cast<double>(n))));

                const Clock::time_point b0 = Clock::now();
                std::vector<int> table_data = keys;
                std::sort(table_data.begin(), table_data.end());
                const yatds::search::indexed::IndexedSequentialTable table(table_data, block_size);
                const Clock::time_point b1 = Clock::now();

                const QueryMeasure m = MeasureSearch(
                    success, fail, [&table](int key) { return table.Search(key); });
                row.structure = "indexed_sequential";
                row.block_size = static_cast<int>(block_size);
                row.build_ms = ElapsedMs(b0, b1);
                row.avg_comparisons_success = m.avg_comparisons_success;
                row.avg_comparisons_fail = m.avg_comparisons_fail;
                row.avg_time_success_us = m.avg_time_success_us;
                row.avg_time_fail_us = m.avg_time_fail_us;
                row.queries_ok = m.ok;
                report.rows.push_back(row);
            }
        }
    }

    return report;
}

FullBenchmarkReport Benchmark::RunFullBenchmark() const
{
    FullBenchmarkReport report;
    report.config = config_;

    // ---- 静态结构 ----
    const Clock::time_point s0 = Clock::now();
    report.static_report = RunStaticBenchmark();
    const Clock::time_point s1 = Clock::now();
    report.static_elapsed_ms = ElapsedMs(s0, s1);

    // ---- 动态结构（BST / AVL）：复用静态测评同一 (dataset, n) 的数据集与查询样本 ----
    const Clock::time_point d0 = Clock::now();
    const std::vector<std::string> datasets = {"random", "nearly_sorted", "duplicates"};
    for (size_t d = 0; d < datasets.size(); ++d) {
        const std::string& dataset = datasets[d];
        for (int n : DynamicSizeListFor(config_, dataset)) {
            if (n <= 0) {
                continue;
            }

            // 数据集 / 查询样本的种子与 RunStaticBenchmark 完全一致。
            std::mt19937 data_rng(config_.seed + 7919u * static_cast<unsigned>(d + 1) +
                                  static_cast<unsigned>(n));
            std::mt19937 query_rng(config_.seed + 104729u * static_cast<unsigned>(d + 1) +
                                   static_cast<unsigned>(n));
            const std::vector<int> keys = GenerateDataset(dataset, n, data_rng);
            const std::unordered_set<int> present(keys.begin(), keys.end());
            const std::vector<int> success =
                MakeSuccessQueries(keys, config_.success_queries, query_rng);
            const std::vector<int> fail =
                MakeFailQueries(keys, present, config_.fail_queries, query_rng);

            // 批量插入 / 删除的 key 样本：BST 与 AVL 用同一批 key、同一删除顺序。
            std::mt19937 op_rng(config_.seed + 15485863u * static_cast<unsigned>(d + 1) +
                                static_cast<unsigned>(n));
            const std::vector<int> insert_keys =
                MakeInsertBatch(n, present, config_.dynamic_batch_ops, op_rng);

            std::vector<int> distinct_sorted(keys.begin(), keys.end());
            std::sort(distinct_sorted.begin(), distinct_sorted.end());
            distinct_sorted.erase(std::unique(distinct_sorted.begin(), distinct_sorted.end()),
                                  distinct_sorted.end());
            std::vector<int> pool = distinct_sorted;
            pool.insert(pool.end(), insert_keys.begin(), insert_keys.end());
            std::shuffle(pool.begin(), pool.end(), op_rng);
            const size_t delete_count =
                std::min(static_cast<size_t>(std::max(0, config_.dynamic_batch_ops)), pool.size());
            const std::vector<int> delete_keys(pool.begin(),
                                               pool.begin() + static_cast<std::ptrdiff_t>(delete_count));

            report.dynamic_rows.push_back(RunTreeBenchmark<yatds::search::tree::BinarySearchTree>(
                dataset, n, "bst", keys, success, fail, insert_keys, delete_keys));
            report.dynamic_rows.push_back(RunTreeBenchmark<yatds::search::tree::AVLTree>(
                dataset, n, "avl", keys, success, fail, insert_keys, delete_keys));
        }
    }
    const Clock::time_point d1 = Clock::now();
    report.dynamic_elapsed_ms = ElapsedMs(d0, d1);

    // ---- 字符串结构（Trie）：带公共前缀的词表 + 随机词对照 ----
    const Clock::time_point t0 = Clock::now();
    const std::vector<std::string> trie_datasets = {"prefixed_words", "random_words"};
    for (size_t d = 0; d < trie_datasets.size(); ++d) {
        const std::string& dataset = trie_datasets[d];
        for (int n : config_.trie_sizes) {
            if (n <= 0) {
                continue;
            }
            std::mt19937 word_rng(config_.seed + 32452843u * static_cast<unsigned>(d + 1) +
                                  static_cast<unsigned>(n));
            std::mt19937 query_rng(config_.seed + 49979687u * static_cast<unsigned>(d + 1) +
                                   static_cast<unsigned>(n));
            const std::vector<std::string> words = dataset == "prefixed_words"
                                                       ? GeneratePrefixedWords(n, word_rng)
                                                       : GenerateRandomWords(n, word_rng);
            report.trie_rows.push_back(
                RunTrieBenchmark(dataset, words, config_.trie_queries, query_rng));
        }
    }
    const Clock::time_point t1 = Clock::now();
    report.trie_elapsed_ms = ElapsedMs(t0, t1);

    return report;
}

std::string FullBenchmarkCsv(const FullBenchmarkReport& report)
{
    // 静态 / 动态 / Trie 共用一张统一表头的明细表，用 kind 列区分三类行；
    // 不适用的列留空。每行按 24 个表头列拼成一个定长单元格数组，避免数逗号出错。
    const std::vector<std::string> header = {
        "kind",       "dataset",    "n",           "structure",
        "block_size", "build_ms",   "avg_comparisons_success",
        "avg_comparisons_fail",     "avg_time_success_us", "avg_time_fail_us",
        "height",     "nodes",      "rotations",   "insert_ops",
        "insert_ms",  "delete_ops", "delete_ms",   "words",
        "total_chars", "prefix_sharing", "exact_search_us", "prefix_search_us",
        "avg_prefix_matches", "queries_ok"};
    const size_t column_count = header.size();

    std::ostringstream out;
    for (size_t i = 0; i < column_count; ++i) {
        out << (i > 0 ? "," : "") << header[i];
    }
    out << '\n';

    const auto write_row = [&out, column_count](std::vector<std::string> cells) {
        cells.resize(column_count);  // 未填的列留空字符串
        for (size_t i = 0; i < column_count; ++i) {
            out << (i > 0 ? "," : "") << cells[i];
        }
        out << '\n';
    };

    for (const StaticBenchmarkRow& row : report.static_report.rows) {
        std::vector<std::string> cells(column_count);
        cells[0] = "static";
        cells[1] = row.dataset;
        cells[2] = std::to_string(row.n);
        cells[3] = row.structure;
        cells[4] = std::to_string(row.block_size);
        cells[5] = FormatFixed(row.build_ms, 4);
        cells[6] = FormatFixed(row.avg_comparisons_success, 2);
        cells[7] = FormatFixed(row.avg_comparisons_fail, 2);
        cells[8] = FormatFixed(row.avg_time_success_us, 4);
        cells[9] = FormatFixed(row.avg_time_fail_us, 4);
        cells[23] = row.queries_ok ? "true" : "false";
        write_row(cells);
    }

    for (const DynamicBenchmarkRow& row : report.dynamic_rows) {
        std::vector<std::string> cells(column_count);
        cells[0] = "dynamic";
        cells[1] = row.dataset;
        cells[2] = std::to_string(row.n);
        cells[3] = row.structure;
        cells[5] = FormatFixed(row.build_ms, 4);
        cells[6] = FormatFixed(row.avg_comparisons_success, 2);
        cells[7] = FormatFixed(row.avg_comparisons_fail, 2);
        cells[8] = FormatFixed(row.avg_time_success_us, 4);
        cells[9] = FormatFixed(row.avg_time_fail_us, 4);
        cells[10] = std::to_string(row.height);
        cells[11] = std::to_string(row.nodes);
        cells[12] = std::to_string(row.rotations);
        cells[13] = std::to_string(row.insert_ops);
        cells[14] = FormatFixed(row.insert_ms, 4);
        cells[15] = std::to_string(row.delete_ops);
        cells[16] = FormatFixed(row.delete_ms, 4);
        cells[23] = row.queries_ok ? "true" : "false";
        write_row(cells);
    }

    for (const TrieBenchmarkRow& row : report.trie_rows) {
        std::vector<std::string> cells(column_count);
        cells[0] = "trie";
        cells[1] = row.dataset;
        cells[2] = std::to_string(row.words);
        cells[3] = "trie";
        cells[5] = FormatFixed(row.build_ms, 4);
        cells[10] = std::to_string(row.height);
        cells[11] = std::to_string(row.nodes);
        cells[17] = std::to_string(row.words);
        cells[18] = std::to_string(row.total_chars);
        cells[19] = FormatFixed(row.prefix_sharing, 4);
        cells[20] = FormatFixed(row.exact_search_us, 4);
        cells[21] = FormatFixed(row.prefix_search_us, 4);
        cells[22] = FormatFixed(row.avg_prefix_matches, 2);
        cells[23] = row.queries_ok ? "true" : "false";
        write_row(cells);
    }
    return out.str();
}

std::string FullBenchmarkMarkdown(const FullBenchmarkReport& report)
{
    const BenchmarkConfig& config = report.config;
    std::ostringstream out;
    out << "# 查找结构性能测评报告\n\n";
    out << "> 本文件由程序自动生成（`--benchmark` 或主菜单 2 → 运行完整测评）。\n\n";

    out << "## 测评设置\n\n";
    out << "- 数据规模 n（三类数据集，静态结构）：";
    for (size_t i = 0; i < config.sizes.size(); ++i) {
        if (i > 0) {
            out << "、";
        }
        out << config.sizes[i];
    }
    out << "\n";
    out << "- 数据规模 n（动态结构，random / duplicates）：";
    for (size_t i = 0; i < config.sizes.size(); ++i) {
        if (i > 0) {
            out << "、";
        }
        out << config.sizes[i];
    }
    out << "；nearly_sorted：";
    for (size_t i = 0; i < config.sorted_sizes.size(); ++i) {
        if (i > 0) {
            out << "、";
        }
        out << config.sorted_sizes[i];
    }
    out << "（有序数据上 BST 建树为 O(n²)、查找为 O(n)，只测到能体现退化、AVL 稳定的规模）\n";
    out << "- 成功查询样本：" << config.success_queries
        << " 个，从已有 key 中随机抽取（固定随机种子 " << config.seed << "）\n";
    out << "- 失败查询样本：" << config.fail_queries
        << " 个，从不存在的 key 中随机抽取（固定随机种子 " << config.seed << "）\n";
    out << "- 动态结构批量操作：每棵树（BST / AVL）固定插入 " << config.dynamic_batch_ops
        << " 个新 key，再随机删除 " << config.dynamic_batch_ops
        << " 个 key；两者使用同一批 key 与同一顺序\n";
    out << "- 索引顺序表块大小：⌊√n⌋\n";
    out << "- Trie 词数：";
    for (size_t i = 0; i < config.trie_sizes.size(); ++i) {
        if (i > 0) {
            out << "、";
        }
        out << config.trie_sizes[i];
    }
    out << "；精确查找样本 " << config.trie_queries << " 个（一半命中一半未命中），前缀查找样本 "
        << std::max(1, config.trie_queries / 2) << " 个\n";
    out << "- 建表 / 建树时间：静态顺序查找为数据拷贝，二分查找为拷贝 + 排序，索引顺序表为拷贝 + "
           "排序 + 建索引；BST / AVL 为逐个 Insert 建树；Trie 为逐个 Insert\n";
    out << "- 比较次数 / 树高 / 节点数 / 旋转次数 / 前缀共享率是确定的（与种子、数据有关），"
           "耗时随机器负载略有波动\n\n";

    out << "## 数据集\n\n";
    out << "| 数据集 | 说明 |\n| --- | --- |\n";
    out << "| random | n 个互不相同的随机整数（取值 0..10n），随机顺序 |\n";
    out << "| nearly_sorted | 1..n 升序后做 max(1, n/50) 次相邻交换 |\n";
    out << "| duplicates | 仅 n/20 个不同关键字（1..n/20），随机重复 n 次 |\n";
    out << "| prefixed_words | 由 24 个 2 字符音节拼出的 5 字符词：首音节 + 中音节 + 1 位序列字符"
           "（共 20736 个组合里随机取 n 个），彼此共享音节前缀 |\n";
    out << "| random_words | n 个长度 8~12 的随机字母数字串，几乎无公共前缀（对照组） |\n\n";

    // ---- 一、静态查找结构 ----
    out << "## 一、静态查找结构\n\n";
    const std::vector<std::string> datasets = {"random", "nearly_sorted", "duplicates"};
    for (const std::string& dataset : datasets) {
        bool printed_title = false;
        for (const StaticBenchmarkRow& row : report.static_report.rows) {
            if (row.dataset != dataset) {
                continue;
            }
            if (!printed_title) {
                out << "### " << dataset << "\n\n";
                out << "| n | 结构 | 块大小 | 建表时间(ms) | 成功平均比较次数 | 失败平均比较次数 | "
                       "成功耗时(μs/次) | 失败耗时(μs/次) |\n";
                out << "|---:|---|---:|---:|---:|---:|---:|---:|\n";
                printed_title = true;
            }
            out << "| " << row.n << " | " << StructureLabel(row.structure) << " | ";
            if (row.block_size > 0) {
                out << row.block_size;
            } else {
                out << "-";
            }
            out << " | " << FormatFixed(row.build_ms, 4) << " | "
                << FormatFixed(row.avg_comparisons_success, 2) << " | "
                << FormatFixed(row.avg_comparisons_fail, 2) << " | "
                << FormatFixed(row.avg_time_success_us, 4) << " | "
                << FormatFixed(row.avg_time_fail_us, 4) << " |\n";
        }
        if (printed_title) {
            out << "\n";
        }
    }

    // ---- 二、动态查找结构 ----
    out << "## 二、动态查找结构（BST / AVL）\n\n";
    for (const std::string& dataset : datasets) {
        bool printed_title = false;
        for (const DynamicBenchmarkRow& row : report.dynamic_rows) {
            if (row.dataset != dataset) {
                continue;
            }
            if (!printed_title) {
                out << "### " << dataset << "\n\n";
                out << "| n | 结构 | 建树时间(ms) | 成功平均比较次数 | 失败平均比较次数 | "
                       "成功耗时(μs/次) | 失败耗时(μs/次) | 树高 | 节点数 | 旋转次数 | "
                       "批量插入(次) | 插入耗时(ms) | 批量删除(次) | 删除耗时(ms) |\n";
                out << "|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
                printed_title = true;
            }
            out << "| " << row.n << " | " << row.structure << " | " << FormatFixed(row.build_ms, 4)
                << " | " << FormatFixed(row.avg_comparisons_success, 2) << " | "
                << FormatFixed(row.avg_comparisons_fail, 2) << " | "
                << FormatFixed(row.avg_time_success_us, 4) << " | "
                << FormatFixed(row.avg_time_fail_us, 4) << " | " << row.height << " | " << row.nodes
                << " | " << row.rotations << " | " << row.insert_ops << " | "
                << FormatFixed(row.insert_ms, 4) << " | " << row.delete_ops << " | "
                << FormatFixed(row.delete_ms, 4) << " |\n";
        }
        if (printed_title) {
            out << "\n";
        }
    }

    // ---- 三、Trie ----
    out << "## 三、字符串结构（Trie）\n\n";
    out << "| 数据集 | 词数 | 建树时间(ms) | 节点数 | 树高(最长词长) | 总字符数 | 前缀共享率 | "
           "精确查找(μs/次) | 前缀查找(μs/次) | 平均前缀命中词数 |\n";
    out << "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    for (const TrieBenchmarkRow& row : report.trie_rows) {
        out << "| " << row.dataset << " | " << row.words << " | " << FormatFixed(row.build_ms, 4)
            << " | " << row.nodes << " | " << row.height << " | " << row.total_chars << " | "
            << FormatFixed(row.prefix_sharing, 4) << " | "
            << FormatFixed(row.exact_search_us, 4) << " | "
            << FormatFixed(row.prefix_search_us, 4) << " | "
            << FormatFixed(row.avg_prefix_matches, 2) << " |\n";
    }
    out << "\n";

    // ---- 测评耗时 ----
    out << "## 测评耗时\n\n";
    out << "| 部分 | 耗时(ms) |\n| --- | ---: |\n";
    out << "| 静态查找结构 | " << FormatFixed(report.static_elapsed_ms, 2) << " |\n";
    out << "| 动态查找结构（BST / AVL） | " << FormatFixed(report.dynamic_elapsed_ms, 2) << " |\n";
    out << "| 字符串结构（Trie） | " << FormatFixed(report.trie_elapsed_ms, 2) << " |\n";
    out << "| 合计 | "
        << FormatFixed(report.static_elapsed_ms + report.dynamic_elapsed_ms +
                           report.trie_elapsed_ms,
                       2)
        << " |\n\n";

    out << "## 读表提示\n\n";
    out << "- 顺序查找与哨兵顺序查找：成功平均约 (n+1)/2、失败约 n 次比较，随 n 线性增长。\n";
    out << "- 二分查找：成功 / 失败都在 ⌈log2(n+1)⌉ 量级，但要求先排序（建表含排序成本）。\n";
    out << "- 索引顺序表：块大小 ⌊√n⌋ 时平均约 √n 量级；建表同样要排序，适合分块存储 / 外存索引场景。\n";
    out << "- 哨兵顺序查找的每次查询都要拷贝一份数组放哨兵，所以「耗时」列比顺序查找高，"
           "但关键字比较次数只差常数。\n";
    out << "- BST / AVL 的比较次数、树高、节点数、旋转次数是确定的：random 数据上 BST 树高约 "
           "O(log n) 常数偏大，AVL 稳定在 1.44·log2(n+2) 以内；树高就是查找的「最坏比较次数」。\n";
    out << "- nearly_sorted 数据上 BST 退化成近似单链（树高≈n，查找 / 删除退化到 O(n)），"
           "AVL 靠旋转把树高压回对数级，旋转次数随规模线性增长（每次插入至多约 2 次单旋）。\n";
    out << "- duplicates 数据上重复 key 不入树（节点数 = 不同 key 个数），因此节点数、树高都远小于 n。\n";
    out << "- Trie 的「前缀共享率」= 1 − (节点数−1)/总字符数：把每个词独立存一份需要「总字符数」个"
           "字符位，Trie 实际只用「节点数−1」个非根节点，二者之差就是公共前缀省下来的比例；"
           "prefixed_words 共享音节前缀，共享率明显高于 random_words。\n";
    out << "- Trie 的树高等于最长词长度：精确查找只走一条路径 O(词长)，与词表大小 n 无关；"
           "前缀查找的时间取决于命中词数，命中词越多枚举越慢。\n";
    return out.str();
}

void PrintStaticSummary(const StaticBenchmarkReport& report, std::ostream& out)
{
    out << "== 静态查找结构测评摘要 ==\n";
    const std::vector<std::string> datasets = {"random", "nearly_sorted", "duplicates"};
    for (const std::string& dataset : datasets) {
        for (const StaticBenchmarkRow& row : report.rows) {
            if (row.dataset != dataset) {
                continue;
            }
            // 每个 (dataset, n) 组的第一行打印组标题和表头。
            const bool group_start = (&row == report.rows.data()) ||
                                     (row.dataset != (&row - 1)->dataset) ||
                                     (row.n != (&row - 1)->n);
            if (group_start) {
                out << "\n数据集 " << row.dataset << "，n = " << row.n << "\n";
                out << std::left << std::setw(22) << "structure" << std::setw(8) << "block"
                    << std::setw(12) << "build(ms)" << std::setw(12) << "ASL_ok"
                    << std::setw(12) << "ASL_fail" << std::setw(14) << "us_ok/query"
                    << std::setw(14) << "us_fail/query" << '\n';
            }
            out << std::left << std::setw(22) << row.structure << std::setw(8)
                << (row.block_size > 0 ? std::to_string(row.block_size) : "-") << std::setw(12)
                << FormatFixed(row.build_ms, 4) << std::setw(12)
                << FormatFixed(row.avg_comparisons_success, 2) << std::setw(12)
                << FormatFixed(row.avg_comparisons_fail, 2) << std::setw(14)
                << FormatFixed(row.avg_time_success_us, 4) << std::setw(14)
                << FormatFixed(row.avg_time_fail_us, 4) << (row.queries_ok ? "" : " FAIL")
                << '\n';
        }
    }
}

void PrintDynamicSummary(const FullBenchmarkReport& report, std::ostream& out)
{
    out << "== 动态查找结构（BST / AVL）测评摘要 ==\n";
    const std::vector<std::string> datasets = {"random", "nearly_sorted", "duplicates"};
    for (const std::string& dataset : datasets) {
        for (const DynamicBenchmarkRow& row : report.dynamic_rows) {
            if (row.dataset != dataset) {
                continue;
            }
            const bool group_start = (&row == report.dynamic_rows.data()) ||
                                     (row.dataset != (&row - 1)->dataset) ||
                                     (row.n != (&row - 1)->n);
            if (group_start) {
                out << "\n数据集 " << row.dataset << "，n = " << row.n << "\n";
                out << std::left << std::setw(8) << "struct" << std::setw(11) << "build(ms)"
                    << std::setw(10) << "ASL_ok" << std::setw(10) << "ASL_fail" << std::setw(8)
                    << "height" << std::setw(9) << "nodes" << std::setw(11) << "rotations"
                    << std::setw(13) << "us_ok/query" << std::setw(14) << "us_fail/query"
                    << std::setw(10) << "ins(ops)" << std::setw(11) << "ins(ms)" << std::setw(10)
                    << "del(ops)" << std::setw(11) << "del(ms)" << '\n';
            }
            out << std::left << std::setw(8) << row.structure << std::setw(11)
                << FormatFixed(row.build_ms, 4) << std::setw(10)
                << FormatFixed(row.avg_comparisons_success, 2) << std::setw(10)
                << FormatFixed(row.avg_comparisons_fail, 2) << std::setw(8) << row.height
                << std::setw(9) << row.nodes << std::setw(11) << row.rotations << std::setw(13)
                << FormatFixed(row.avg_time_success_us, 4) << std::setw(14)
                << FormatFixed(row.avg_time_fail_us, 4) << std::setw(10) << row.insert_ops
                << std::setw(11) << FormatFixed(row.insert_ms, 4) << std::setw(10)
                << row.delete_ops << std::setw(11) << FormatFixed(row.delete_ms, 4)
                << (row.queries_ok ? "" : " FAIL") << '\n';
        }
    }
}

void PrintTrieSummary(const FullBenchmarkReport& report, std::ostream& out)
{
    out << "== 字符串结构（Trie）测评摘要 ==\n";
    out << std::left << std::setw(16) << "dataset" << std::setw(8) << "words" << std::setw(11)
        << "build(ms)" << std::setw(9) << "nodes" << std::setw(8) << "height" << std::setw(10)
        << "chars" << std::setw(9) << "share" << std::setw(11) << "exact(us)" << std::setw(12)
        << "prefix(us)" << std::setw(10) << "avg_match" << '\n';
    for (const TrieBenchmarkRow& row : report.trie_rows) {
        out << std::left << std::setw(16) << row.dataset << std::setw(8) << row.words
            << std::setw(11) << FormatFixed(row.build_ms, 4) << std::setw(9) << row.nodes
            << std::setw(8) << row.height << std::setw(10) << row.total_chars << std::setw(9)
            << FormatFixed(row.prefix_sharing, 4) << std::setw(11)
            << FormatFixed(row.exact_search_us, 4) << std::setw(12)
            << FormatFixed(row.prefix_search_us, 4) << std::setw(10)
            << FormatFixed(row.avg_prefix_matches, 2) << (row.queries_ok ? "" : " FAIL") << '\n';
    }
}

bool Benchmark::WriteReport(const FullBenchmarkReport& report, const std::string& result_dir,
                            std::string& error) const
{
    std::error_code ec;
    std::filesystem::create_directories(result_dir, ec);
    if (ec) {
        error = "无法创建输出目录 " + result_dir + ": " + ec.message();
        return false;
    }

    const std::filesystem::path csv_path = std::filesystem::path(result_dir) / "benchmark.csv";
    const std::filesystem::path md_path = std::filesystem::path(result_dir) / "benchmark.md";

    {
        std::ofstream csv(csv_path, std::ios::binary);
        if (!csv) {
            error = "无法写入 " + csv_path.string();
            return false;
        }
        csv << FullBenchmarkCsv(report);
        if (!csv.good()) {
            error = "写入失败 " + csv_path.string();
            return false;
        }
    }
    {
        std::ofstream md(md_path, std::ios::binary);
        if (!md) {
            error = "无法写入 " + md_path.string();
            return false;
        }
        md << FullBenchmarkMarkdown(report);
        if (!md.good()) {
            error = "写入失败 " + md_path.string();
            return false;
        }
    }

    error.clear();
    return true;
}

}  // namespace yatds::search::project
