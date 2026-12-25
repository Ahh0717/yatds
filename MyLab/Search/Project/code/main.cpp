// 统一菜单入口：子项目一「校园资料检索系统」+ 子项目二「多类查找结构性能横向对比」。
//
// 用法：
//   ./build/search_project                    交互菜单，默认读取 data/records.csv
//   ./build/search_project <数据文件>         指定数据文件
//   ./build/search_project --dump-system      非交互跑几组固定查询并打印结果（自动验收用）
//   ./build/search_project --dump-system <文件>
//   ./build/search_project --benchmark        非交互跑完整测评（静态 + BST/AVL + Trie），
//                                             写出 result/benchmark.csv/.md（--dump-benchmark 同义）
//   ./build/search_project --result-dir <目录>  指定测评结果输出目录（默认 result）

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "benchmark.h"
#include "data_store.h"
#include "record.h"
#include "retrieval.h"

namespace proj = yatds::search::project;

namespace {

const char* const kDefaultDataPath = "data/records.csv";

// 去掉首尾空白。
std::string Trim(const std::string& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return text.substr(begin, end - begin);
}

// 读一行并去掉首尾空白；EOF 返回 false。
bool ReadLine(std::string& line)
{
    if (!std::getline(std::cin, line)) {
        return false;
    }
    line = Trim(line);
    return true;
}

// 解析十进制整数（允许前导负号）；整段必须是数字。失败返回 false。
bool ParseInt(const std::string& text, int& value)
{
    const std::string trimmed = Trim(text);
    if (trimmed.empty()) {
        return false;
    }
    size_t i = 0;
    bool negative = false;
    if (trimmed[0] == '-' || trimmed[0] == '+') {
        negative = (trimmed[0] == '-');
        i = 1;
    }
    if (i >= trimmed.size()) {
        return false;
    }
    long long acc = 0;
    for (; i < trimmed.size(); ++i) {
        if (trimmed[i] < '0' || trimmed[i] > '9') {
            return false;
        }
        acc = acc * 10 + (trimmed[i] - '0');
        if (acc > 2147483648LL) {
            return false;
        }
    }
    if (negative) {
        acc = -acc;
    }
    if (acc < -2147483648LL || acc > 2147483647LL) {
        return false;
    }
    value = static_cast<int>(acc);
    return true;
}

// 提示并读取一个整数；非法输入给出提示并重试。EOF 返回 false。
bool PromptInt(const std::string& prompt, int& value)
{
    for (;;) {
        std::cout << prompt;
        std::string line;
        if (!ReadLine(line)) {
            return false;
        }
        if (ParseInt(line, value)) {
            return true;
        }
        std::cout << "  输入无效：「" << line << "」不是整数，请重新输入。\n";
    }
}

// 把「a;b；c」这类输入拆成关键词列表（兼容半角 ; 和全角 ；），去空白和空项、去重。
std::vector<std::string> SplitKeywords(const std::string& text)
{
    std::vector<std::string> keywords;
    std::string current;
    auto flush = [&keywords, &current]() {
        const std::string item = Trim(current);
        current.clear();
        if (!item.empty() &&
            std::find(keywords.begin(), keywords.end(), item) == keywords.end()) {
            keywords.push_back(item);
        }
    };
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch == ';') {
            flush();
            continue;
        }
        // 全角分号 "；" 在 UTF-8 下是 EF BC 9B。
        if (ch == 0xEF && i + 2 < text.size() &&
            static_cast<unsigned char>(text[i + 1]) == 0xBC &&
            static_cast<unsigned char>(text[i + 2]) == 0x9B) {
            flush();
            i += 2;
            continue;
        }
        current.push_back(text[i]);
    }
    flush();
    return keywords;
}

// 关键词列表拼回一列文本（展示用）。
std::string JoinKeywords(const std::vector<std::string>& keywords)
{
    std::string out;
    for (size_t i = 0; i < keywords.size(); ++i) {
        if (i > 0) {
            out += "; ";
        }
        out += keywords[i];
    }
    return out;
}

void PrintRecord(const proj::Record& record)
{
    std::cout << "  " << record.id << " | " << record.title << " | " << record.category
              << " | " << JoinKeywords(record.keywords) << " | 热度 " << record.heat << '\n';
}

// 打印一次查询的完整结果：查询条件、使用结构、命中条数、比较次数、命中记录。
void PrintResult(const proj::RetrievalResult& result)
{
    std::cout << "[查询] 条件：" << result.condition << " ｜ 结构：" << result.structure
              << " ｜ 命中：" << result.matched << " 条 ｜ 比较次数：" << result.comparisons
              << '\n';
    if (!result.terms.empty()) {
        std::cout << "  Trie 匹配到的标题：";
        for (size_t i = 0; i < result.terms.size(); ++i) {
            if (i > 0) {
                std::cout << " / ";
            }
            std::cout << result.terms[i];
        }
        std::cout << '\n';
    }
    if (result.records.empty()) {
        std::cout << "  （无匹配记录）\n";
        return;
    }
    for (const proj::Record& record : result.records) {
        PrintRecord(record);
    }
}

void PrintStats(const proj::RetrievalStats& stats)
{
    std::cout << "---- 查询统计 ----\n";
    std::cout << "  总记录数：" << stats.records << '\n';
    std::cout << "  各分类条数：\n";
    if (stats.category_counts.empty()) {
        std::cout << "    （无）\n";
    }
    for (const auto& entry : stats.category_counts) {
        std::cout << "    " << entry.first << "：" << entry.second << " 条\n";
    }
    std::cout << "  关键词种类数：" << stats.distinct_keywords << '\n';
    std::cout << "  标题种类数：" << stats.distinct_titles << '\n';
    std::cout << "  平均热度：" << std::fixed << std::setprecision(2) << stats.average_heat
              << std::defaultfloat << std::setprecision(6) << '\n';
    std::cout << "  ID 索引（AVL 树）：节点 " << stats.id_tree_nodes << "，高度 "
              << stats.id_tree_height << "，累计旋转 " << stats.id_tree_rotations << '\n';
    std::cout << "  标题索引（Trie）：节点 " << stats.title_trie_nodes << "，高度 "
              << stats.title_trie_height << '\n';
}

// 改动后写回数据文件，打印保存结果（失败不算致命错误，但要提示）。
bool SaveAfterChange(const proj::DataStore& store, const std::string& path)
{
    if (store.Save(path)) {
        std::cout << "  （已保存到 " << path << "）\n";
        return true;
    }
    std::cout << "  （保存失败：" << store.LastError() << "；改动只保留在内存中）\n";
    return false;
}

// ---- 交互式录入一条记录的各字段 ----
// defaults 非空时作为默认值（回车保留原值），用于修改流程。
bool ReadNewRecord(proj::Record& record, const proj::Record* defaults)
{
    int id = 0;
    const std::string id_prompt = defaults != nullptr
                                      ? "  新 ID（直接回车保持 " + std::to_string(defaults->id) + "）："
                                      : "  请输入 ID（正整数）：";
    if (!PromptInt(id_prompt, id)) {
        return false;
    }
    record.id = id;

    const auto readText = [defaults](const std::string& label, const std::string& old_value,
                                     std::string& out) -> bool {
        std::cout << label;
        if (defaults != nullptr) {
            std::cout << "（直接回车保持「" << old_value << "」）";
        }
        std::cout << "：";
        std::string line;
        if (!ReadLine(line)) {
            return false;
        }
        out = (line.empty() && defaults != nullptr) ? old_value : line;
        return true;
    };

    if (!readText("  标题", defaults != nullptr ? defaults->title : "", record.title)) {
        return false;
    }
    if (!readText("  分类", defaults != nullptr ? defaults->category : "", record.category)) {
        return false;
    }

    std::cout << "  关键词（多个用分号分隔）";
    if (defaults != nullptr) {
        std::cout << "（直接回车保持「" << JoinKeywords(defaults->keywords) << "」）";
    }
    std::cout << "：";
    std::string keyword_line;
    if (!ReadLine(keyword_line)) {
        return false;
    }
    if (keyword_line.empty() && defaults != nullptr) {
        record.keywords = defaults->keywords;
    } else {
        record.keywords = SplitKeywords(keyword_line);
    }

    int heat = 0;
    const std::string heat_prompt = defaults != nullptr
                                        ? "  热度（非负整数，直接回车保持 " +
                                              std::to_string(defaults->heat) + "）："
                                        : "  热度（非负整数）：";
    while (true) {
        std::cout << heat_prompt;
        std::string line;
        if (!ReadLine(line)) {
            return false;
        }
        if (line.empty() && defaults != nullptr) {
            heat = defaults->heat;
            break;
        }
        if (ParseInt(line, heat)) {
            break;
        }
        std::cout << "  输入无效：「" << line << "」不是整数，请重新输入。\n";
    }
    record.heat = heat;
    return true;
}

// ---- 子菜单：校园资料检索系统 ----

void SystemMenu(proj::DataStore& store, proj::Retrieval& retrieval, const std::string& save_path)
{
    for (;;) {
        std::cout << "\n========== 校园资料检索系统 ==========\n"
                  << "  1. 按 ID 精确查找（AVL 树）\n"
                  << "  2. 按标题前缀查找（Trie）\n"
                  << "  3. 按关键词查找（关键词倒排索引）\n"
                  << "  4. 按分类筛选（分类倒排索引）\n"
                  << "  5. 查看热门资料 Top K（热度有序表）\n"
                  << "  6. 新增记录\n"
                  << "  7. 修改记录\n"
                  << "  8. 删除记录\n"
                  << "  9. 查询统计\n"
                  << "  0. 返回主菜单\n"
                  << "请选择：";
        std::string choice;
        if (!ReadLine(choice)) {
            return;
        }

        if (choice == "0") {
            return;
        } else if (choice == "1") {
            int id = 0;
            if (!PromptInt("请输入要查找的 ID：", id)) {
                return;
            }
            PrintResult(retrieval.SearchById(id));
        } else if (choice == "2") {
            std::cout << "请输入标题前缀：";
            std::string prefix;
            if (!ReadLine(prefix)) {
                return;
            }
            PrintResult(retrieval.SearchByTitlePrefix(prefix));
        } else if (choice == "3") {
            std::cout << "请输入关键词：";
            std::string keyword;
            if (!ReadLine(keyword)) {
                return;
            }
            PrintResult(retrieval.SearchByKeyword(keyword));
        } else if (choice == "4") {
            std::cout << "请输入分类：";
            std::string category;
            if (!ReadLine(category)) {
                return;
            }
            PrintResult(retrieval.FilterByCategory(category));
        } else if (choice == "5") {
            int k = 0;
            if (!PromptInt("请输入要查看的热门条数 K：", k)) {
                return;
            }
            PrintResult(retrieval.TopK(k));
        } else if (choice == "6") {
            std::cout << "---- 新增记录 ----\n";
            proj::Record record;
            if (!ReadNewRecord(record, nullptr)) {
                return;
            }
            std::string error;
            if (retrieval.AddRecord(store, record, error)) {
                std::cout << "  新增成功：\n";
                PrintRecord(record);
                SaveAfterChange(store, save_path);
            } else {
                std::cout << "  " << error << '\n';
            }
        } else if (choice == "7") {
            std::cout << "---- 修改记录 ----\n";
            int old_id = 0;
            if (!PromptInt("请输入要修改的记录 ID：", old_id)) {
                return;
            }
            const proj::Record* existing = store.FindById(old_id);
            if (existing == nullptr) {
                std::cout << "  不存在 ID 为 " << old_id << " 的记录。\n";
                continue;
            }
            std::cout << "当前记录：\n";
            PrintRecord(*existing);
            const proj::Record defaults = *existing;  // 拷贝一份，避免修改期间指针失效
            proj::Record record;
            if (!ReadNewRecord(record, &defaults)) {
                return;
            }
            std::string error;
            if (retrieval.UpdateRecord(store, old_id, record, error)) {
                std::cout << "  修改成功，修改后记录：\n";
                PrintRecord(record);
                SaveAfterChange(store, save_path);
            } else {
                std::cout << "  " << error << '\n';
            }
        } else if (choice == "8") {
            std::cout << "---- 删除记录 ----\n";
            int id = 0;
            if (!PromptInt("请输入要删除的记录 ID：", id)) {
                return;
            }
            const proj::Record* existing = store.FindById(id);
            if (existing == nullptr) {
                std::cout << "  不存在 ID 为 " << id << " 的记录。\n";
                continue;
            }
            std::cout << "待删除记录：\n";
            PrintRecord(*existing);
            std::cout << "确认删除？(y/n)：";
            std::string confirm;
            if (!ReadLine(confirm)) {
                return;
            }
            if (confirm != "y" && confirm != "Y") {
                std::cout << "  已取消。\n";
                continue;
            }
            std::string error;
            if (retrieval.RemoveRecord(store, id, error)) {
                std::cout << "  已删除 ID " << id << "。\n";
                SaveAfterChange(store, save_path);
            } else {
                std::cout << "  " << error << '\n';
            }
        } else if (choice == "9") {
            PrintStats(retrieval.Stats());
        } else {
            std::cout << "  无效选项：「" << choice << "」，请输入 0-9。\n";
        }
    }
}

// ---- --dump-system：固定查询，非交互自动验收 ----

int RunDumpSystem(proj::DataStore& store, proj::Retrieval& retrieval)
{
    std::cout << "===== 校园资料检索系统 --dump-system =====\n";
    std::cout << "[加载] 共 " << store.Count() << " 条记录\n\n";

    // 1. 静态索引的固定查询。
    std::cout << "---- 固定查询 ----\n";
    PrintResult(retrieval.SearchById(1001));
    PrintResult(retrieval.SearchById(9999));
    PrintResult(retrieval.SearchByTitlePrefix("数据"));
    PrintResult(retrieval.SearchByTitlePrefix("查找"));
    PrintResult(retrieval.SearchByKeyword("数据结构"));
    PrintResult(retrieval.FilterByCategory("课程资料"));
    PrintResult(retrieval.TopK(5));

    // 2. 查询统计。
    std::cout << '\n';
    PrintStats(retrieval.Stats());

    // 3. 动态维护演示（只改内存，不写回文件）。
    std::cout << "\n---- 动态维护演示 ----\n";
    proj::Record added;
    added.id = 2001;
    added.title = "算法可视化演示";
    added.category = "课程资料";
    added.keywords = {"算法", "演示", "Trie"};
    added.heat = 88;
    std::string error;
    const bool added_ok = retrieval.AddRecord(store, added, error);
    std::cout << "[新增] " << (added_ok ? "成功" : error) << "：ID 2001 算法可视化演示\n";
    if (added_ok) {
        PrintResult(retrieval.SearchById(2001));
        PrintResult(retrieval.SearchByTitlePrefix("算法"));
        PrintResult(retrieval.SearchByKeyword("Trie"));
        std::cout << "  当前记录数：" << retrieval.Count() << '\n';
    }

    proj::Record updated = added;
    updated.title = "算法可视化演示（修订版）";
    updated.keywords = {"算法", "演示"};
    updated.heat = 40;
    const bool updated_ok = retrieval.UpdateRecord(store, 2001, updated, error);
    std::cout << "[修改] " << (updated_ok ? "成功" : error)
              << "：ID 2001 标题、关键词、热度变更\n";
    if (updated_ok) {
        PrintResult(retrieval.SearchById(2001));
        PrintResult(retrieval.SearchByKeyword("Trie"));  // 旧关键词应查不到
        PrintResult(retrieval.SearchByKeyword("演示"));
    }

    const bool removed_ok = retrieval.RemoveRecord(store, 2001, error);
    std::cout << "[删除] " << (removed_ok ? "成功" : error) << "：ID 2001\n";
    if (removed_ok) {
        PrintResult(retrieval.SearchById(2001));
        PrintResult(retrieval.SearchByTitlePrefix("算法"));
        PrintResult(retrieval.SearchByKeyword("演示"));
        std::cout << "  恢复后记录数：" << retrieval.Count() << '\n';
    }

    // 4. 非法输入演示：ID 重复的新增、删除不存在的 ID。
    std::cout << "\n---- 非法输入演示 ----\n";
    proj::Record duplicate;
    duplicate.id = 1001;
    duplicate.title = "重复 ID 的记录";
    duplicate.category = "课程资料";
    duplicate.keywords = {"测试"};
    duplicate.heat = 50;
    std::cout << "[新增重复 ID] "
              << (retrieval.AddRecord(store, duplicate, error) ? "意外成功" : error) << '\n';
    std::cout << "[删除不存在 ID] "
              << (retrieval.RemoveRecord(store, 9999, error) ? "意外成功" : error) << '\n';
    std::cout << "  最终记录数：" << retrieval.Count() << '\n';

    return 0;
}

// ---- 子项目二：多类查找结构性能横向对比 ----

// 运行完整测评（静态结构 + BST/AVL + Trie），控制台打印三部分摘要并写出
// result_dir/benchmark.csv 与 result_dir/benchmark.md，最后报告测评总耗时。
void RunFullBenchmark(const std::string& result_dir, const proj::BenchmarkConfig& config)
{
    using Clock = std::chrono::steady_clock;
    const Clock::time_point begin = Clock::now();

    const proj::Benchmark benchmark(config);
    const proj::FullBenchmarkReport report = benchmark.RunFullBenchmark();

    std::cout << '\n';
    proj::PrintStaticSummary(report.static_report, std::cout);
    std::cout << '\n';
    proj::PrintDynamicSummary(report, std::cout);
    std::cout << '\n';
    proj::PrintTrieSummary(report, std::cout);

    std::string error;
    const bool written = benchmark.WriteReport(report, result_dir, error);
    const Clock::time_point end = Clock::now();
    const double total_ms = std::chrono::duration<double, std::milli>(end - begin).count();

    std::cout << '\n' << std::fixed << std::setprecision(2) << "测评耗时：静态 "
              << report.static_elapsed_ms << " ms，动态（BST/AVL）" << report.dynamic_elapsed_ms
              << " ms，Trie " << report.trie_elapsed_ms << " ms，合计 " << total_ms << " ms\n"
              << std::defaultfloat << std::setprecision(6);
    if (written) {
        std::cout << "结果已写入 " << result_dir << "/benchmark.csv 与 " << result_dir
                  << "/benchmark.md\n";
    } else {
        std::cout << "写入结果失败：" << error << '\n';
    }
}

void BenchmarkMenu(const std::string& result_dir)
{
    for (;;) {
        std::cout << "\n========== 多类查找结构性能横向对比 ==========\n"
                  << "  1. 运行完整测评（顺序 / 哨兵 / 二分 / 索引顺序 + BST / AVL + Trie）\n"
                  << "  2. 运行快速测评（n=100..10000，Trie 2000/5000 词，少量查询样本）\n"
                  << "  3. 查看上一次的结果文件路径\n"
                  << "  0. 返回主菜单\n"
                  << "请选择：";
        std::string choice;
        if (!ReadLine(choice)) {
            return;
        }
        if (choice == "0") {
            return;
        } else if (choice == "1") {
            RunFullBenchmark(result_dir, proj::BenchmarkConfig{});
        } else if (choice == "2") {
            proj::BenchmarkConfig quick;
            quick.sizes = {100, 1000, 10000};
            quick.sorted_sizes = {100, 1000, 10000};
            quick.trie_sizes = {2000, 5000};
            quick.success_queries = 200;
            quick.fail_queries = 200;
            quick.dynamic_batch_ops = 200;
            quick.trie_queries = 400;
            quick.seed = 7u;
            RunFullBenchmark(result_dir, quick);
        } else if (choice == "3") {
            std::cout << "  结果文件：" << result_dir << "/benchmark.csv（明细）与 " << result_dir
                      << "/benchmark.md（可读表格）\n";
        } else {
            std::cout << "  无效选项：「" << choice << "」，请输入 0-3。\n";
        }
    }
}

}  // namespace

int main(int argc, char** argv)
{
    bool dump_system = false;
    bool run_benchmark = false;
    std::string data_path = kDefaultDataPath;
    std::string result_dir = "result";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--dump-system") {
            dump_system = true;
        } else if (arg == "--benchmark" || arg == "--dump-benchmark") {
            run_benchmark = true;  // --dump-benchmark 是 --benchmark 的旧名，保留兼容
        } else if (arg == "--result-dir" && i + 1 < argc) {
            result_dir = argv[++i];
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "未知参数: " << arg << '\n'
                      << "用法: search_project [--dump-system | --benchmark] "
                         "[--result-dir <目录>] [数据文件路径]\n";
            return 2;
        } else {
            data_path = arg;
        }
    }

    if (run_benchmark) {
        RunFullBenchmark(result_dir, proj::BenchmarkConfig{});
        return 0;
    }

    proj::DataStore store;
    if (!store.Load(data_path)) {
        std::cerr << "加载失败: " << store.LastError() << '\n';
        return 1;
    }
    proj::Retrieval retrieval(store.All());

    if (dump_system) {
        return RunDumpSystem(store, retrieval);
    }

    std::cout << "已加载记录 " << store.Count() << " 条（" << data_path << "）。\n";
    for (;;) {
        std::cout << "\n========== 查找算法综合项目 ==========\n"
                  << "  1. 校园资料检索系统\n"
                  << "  2. 多类查找结构性能横向对比\n"
                  << "  0. 退出\n"
                  << "请选择：";
        std::string choice;
        if (!ReadLine(choice)) {
            break;
        }
        if (choice == "0") {
            break;
        } else if (choice == "1") {
            SystemMenu(store, retrieval, data_path);
        } else if (choice == "2") {
            BenchmarkMenu(result_dir);
        } else {
            std::cout << "  无效选项：「" << choice << "」，请输入 0-2。\n";
        }
    }
    std::cout << "再见。\n";
    return 0;
}
