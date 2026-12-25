#ifndef YATDS_SEARCH_PROJECT_BENCHMARK_H_
#define YATDS_SEARCH_PROJECT_BENCHMARK_H_

#include <iosfwd>
#include <string>
#include <vector>

namespace yatds::search::project {

// 性能测评配置：数据规模、成功 / 失败查询样本数、随机种子、动态结构批量操作数等。
struct BenchmarkConfig {
    // 静态结构 + 动态结构（random / duplicates 数据集）的规模。
    std::vector<int> sizes{100, 1000, 10000, 100000};
    // nearly_sorted（近乎有序）数据集只测到能体现 BST 退化、AVL 稳定的规模：
    // 有序数据上 BST 建树是 O(n^2)，n = 100000 时耗时过长。
    std::vector<int> sorted_sizes{100, 1000, 10000};
    // Trie 字符串检索的词数（带公共前缀）。
    std::vector<int> trie_sizes{5000, 10000, 20000};
    int success_queries = 1000;   // 成功查询样本数（从已有 key 里抽）
    int fail_queries = 1000;      // 失败查询样本数（从不存在的 key 里抽）
    int dynamic_batch_ops = 1000; // 每棵 BST / AVL 树的批量插入 / 删除操作数（固定）
    int trie_queries = 2000;      // Trie 精确查找 / 前缀查找的样本数（各一半左右）
    unsigned seed = 20261225u;    // 固定随机种子，保证可复现
};

// 一行静态结构测评结果：某个数据集、某个规模下、某个结构的指标。
struct StaticBenchmarkRow {
    std::string dataset;      // random / nearly_sorted / duplicates
    int n = 0;                // 数据规模
    std::string structure;    // sequential / sentinel_sequential / binary_search / indexed_sequential
    int block_size = 0;       // 仅索引顺序表使用，其余为 0
    double build_ms = 0.0;    // 建表时间（毫秒）
    double avg_comparisons_success = 0.0;  // 查找成功平均比较次数（ASL）
    double avg_comparisons_fail = 0.0;     // 查找失败平均比较次数
    double avg_time_success_us = 0.0;      // 单次成功查询平均耗时（微秒）
    double avg_time_fail_us = 0.0;         // 单次失败查询平均耗时（微秒）
    bool queries_ok = false;  // 成功查询全部命中、失败查询全部未命中
};

// 一行动态结构测评结果：BST / AVL 在某个数字数据集、某个规模下的指标。
struct DynamicBenchmarkRow {
    std::string dataset;      // random / nearly_sorted / duplicates
    int n = 0;                // 数据规模（插入尝试次数）
    std::string structure;    // bst / avl
    double build_ms = 0.0;    // 建树时间（毫秒）
    double avg_comparisons_success = 0.0;  // 查找成功平均比较次数
    double avg_comparisons_fail = 0.0;     // 查找失败平均比较次数
    double avg_time_success_us = 0.0;      // 单次成功查询平均耗时（微秒）
    double avg_time_fail_us = 0.0;         // 单次失败查询平均耗时（微秒）
    int height = 0;           // 树高（空树 0，单节点 1）
    int nodes = 0;            // 节点数（重复 key 不入树）
    long long rotations = 0;  // 建树阶段 AVL 累计单次旋转次数（BST 恒为 0）
    int insert_ops = 0;       // 批量插入实际执行的次数
    double insert_ms = 0.0;   // 批量插入耗时（毫秒）
    int delete_ops = 0;       // 批量删除实际执行的次数
    double delete_ms = 0.0;   // 批量删除耗时（毫秒）
    bool queries_ok = false;  // 查找、批量插入与批量删除结果全部符合预期
};

// 一行 Trie 字符串检索测评结果。
struct TrieBenchmarkRow {
    std::string dataset;      // prefixed_words / random_words
    int words = 0;            // 词数
    double build_ms = 0.0;    // 建树时间（毫秒）
    int nodes = 0;            // Trie 节点数（含根节点）
    int height = 0;           // 树高 = 最长词长度
    long long total_chars = 0;    // 所有词的字符总数
    double prefix_sharing = 0.0;  // 前缀共享率 0..1：1 - (nodes-1) / total_chars
    double exact_search_us = 0.0;   // 精确查找单次平均耗时（微秒）
    double prefix_search_us = 0.0;  // 前缀查找（枚举全部匹配词）单次平均耗时（微秒）
    double avg_prefix_matches = 0.0;  // 每次前缀查找命中的词数平均值
    int exact_queries = 0;    // 精确查找样本数
    int prefix_queries = 0;   // 前缀查找样本数
    bool queries_ok = false;  // 命中 / 未命中判定全部符合预期
};

// 静态结构测评报告（保持独立，便于单独测试）。
struct StaticBenchmarkReport {
    std::vector<StaticBenchmarkRow> rows;
    BenchmarkConfig config;
};

// 完整测评报告：静态结构 + BST/AVL + Trie。
struct FullBenchmarkReport {
    BenchmarkConfig config;
    StaticBenchmarkReport static_report;
    std::vector<DynamicBenchmarkRow> dynamic_rows;
    std::vector<TrieBenchmarkRow> trie_rows;
    // 各部分的实际耗时（毫秒，仅用于展示测评开销，不参与结果对比）。
    double static_elapsed_ms = 0.0;
    double dynamic_elapsed_ms = 0.0;
    double trie_elapsed_ms = 0.0;
};

// 子项目二：多类查找结构性能横向对比。
//   - 静态结构：顺序查找、哨兵顺序查找、二分查找、索引顺序表；
//   - 动态结构：BST、AVL（建树 / 查找 / 批量插入删除 / 树高 / 旋转）；
//   - 字符串结构：Trie（建树 / 精确查找 / 前缀查找 / 节点数 / 高度 / 前缀共享率）。
class Benchmark {
 public:
    Benchmark() = default;
    explicit Benchmark(BenchmarkConfig config);

    const BenchmarkConfig& Config() const;

    // 只跑静态结构测评。
    StaticBenchmarkReport RunStaticBenchmark() const;

    // 跑完整测评：静态结构 + BST/AVL + Trie。
    // 动态结构复用静态测评同一 (dataset, n) 的数据集与查询样本，便于直接对比。
    // 查询样本与数据集都由固定种子生成，可复现；比较次数 / 树高 / 节点数 / 旋转次数确定，
    // 耗时随机器负载略有波动。
    FullBenchmarkReport RunFullBenchmark() const;

    // 把完整报告写成 result_dir/benchmark.csv 与 benchmark.md（目录不存在会自动创建）。
    // 静态 / 动态 / Trie 三部分共用一张统一表头的 CSV，用 kind 列区分。
    bool WriteReport(const FullBenchmarkReport& report, const std::string& result_dir,
                     std::string& error) const;

 private:
    BenchmarkConfig config_;
};

// 把报告渲染成 CSV / Markdown 文本（单独暴露出来，便于测试与复用）。
std::string FullBenchmarkCsv(const FullBenchmarkReport& report);
std::string FullBenchmarkMarkdown(const FullBenchmarkReport& report);

// 控制台摘要（ASCII 表头，避免中文字符宽度导致的列错位）。
void PrintStaticSummary(const StaticBenchmarkReport& report, std::ostream& out);
void PrintDynamicSummary(const FullBenchmarkReport& report, std::ostream& out);
void PrintTrieSummary(const FullBenchmarkReport& report, std::ostream& out);

}  // namespace yatds::search::project

#endif  // YATDS_SEARCH_PROJECT_BENCHMARK_H_
