// 自测程序：覆盖 Record / DataStore 读写往返、复用的静态查找结构、
// 动态查找结构（BST / AVL / Trie）、子项目一的四种索引与增删改同步、
// 子项目二的性能测评（小规模全流程）。
// 每项检查打印 [PASS] / [FAIL]，全部通过返回 0，有失败返回非零。

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "search.h"
#include "ordered_search.h"
#include "indexed_sequential_search.h"
#include "bst_avl.h"
#include "trie.h"
#include "data_store.h"
#include "retrieval.h"
#include "benchmark.h"

namespace seq = yatds::search::sequential;
namespace ord = yatds::search::ordered;
namespace idx = yatds::search::indexed;
namespace tree = yatds::search::tree;
namespace tr = yatds::search::trie;
namespace proj = yatds::search::project;

namespace {

int g_total = 0;
int g_failed = 0;

void Check(bool ok, const std::string& name)
{
    ++g_total;
    if (!ok) {
        ++g_failed;
    }
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << '\n';
}

// ---------------- Record / DataStore：校验与读写往返 ----------------

// 写一个临时文本文件（二进制模式，内容原样写入），供 DataStore::Load 测试用。
bool WriteTextFile(const std::string& path, const std::string& content)
{
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return false;
    }
    out << content;
    return out.good();
}

// 逐字节读文件内容；打不开返回空串。
std::string ReadFileBytes(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::string();
    }
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

void TestRecordAndStore()
{
    std::cout << "\n== Record 校验 / DataStore 读写往返 ==\n";

    // ---- ValidateRecord：合法与各类非法输入 ----
    std::string error;
    proj::Record good;
    good.id = 1;
    good.title = "标题";
    good.category = "分类";
    good.keywords = {"关键词1", "C++"};
    good.heat = 10;
    Check(proj::ValidateRecord(good, error) && error.empty(),
          "ValidateRecord：合法记录通过且 error 为空");

    proj::Record bad = good;
    bad.id = 0;
    Check(!proj::ValidateRecord(bad, error) && error.find("ID") != std::string::npos,
          "ValidateRecord：ID 为 0 被拒绝");
    bad = good;
    bad.title.clear();
    Check(!proj::ValidateRecord(bad, error) && error.find("标题") != std::string::npos,
          "ValidateRecord：空标题被拒绝");
    bad = good;
    bad.category.clear();
    Check(!proj::ValidateRecord(bad, error) && error.find("分类") != std::string::npos,
          "ValidateRecord：空分类被拒绝");
    bad = good;
    bad.heat = -1;
    Check(!proj::ValidateRecord(bad, error) && error.find("热度") != std::string::npos,
          "ValidateRecord：负热度被拒绝");
    bad = good;
    bad.keywords = {"a", ""};
    Check(!proj::ValidateRecord(bad, error) && error.find("关键词") != std::string::npos,
          "ValidateRecord：空关键词被拒绝");
    bad = good;
    bad.title = "带|竖线";
    Check(!proj::ValidateRecord(bad, error) && error.find("竖线") != std::string::npos,
          "ValidateRecord：标题含 | 被拒绝");
    bad = good;
    bad.category = "带\n换行";
    Check(!proj::ValidateRecord(bad, error), "ValidateRecord：分类含换行被拒绝");
    bad = good;
    bad.keywords = {"a;b"};
    Check(!proj::ValidateRecord(bad, error) && error.find("关键词") != std::string::npos,
          "ValidateRecord：关键词含 ; 被拒绝");
    bad = good;
    bad.heat = 0;
    Check(proj::ValidateRecord(bad, error), "ValidateRecord：热度 0 合法");
    bad = good;
    bad.keywords.clear();
    Check(proj::ValidateRecord(bad, error), "ValidateRecord：关键词为空列表合法");

    // ---- 样例文件加载：条数、表头、首条与末条内容 ----
    proj::DataStore store;
    Check(store.Load("data/records.csv") && store.Count() == 26 && store.LastError().empty(),
          "Load(\"data/records.csv\")：26 条记录、无错误");
    const proj::Record* first = store.FindById(1001);
    Check(first != nullptr && first->title == "数据结构实验指导" &&
              first->category == "课程资料" &&
              first->keywords == std::vector<std::string>({"数据结构", "实验", "C++"}) &&
              first->heat == 95,
          "样例首条 1001 字段完整：数据结构实验指导 / 课程资料 / 数据结构;实验;C++ / 95");
    const proj::Record* last = store.FindById(1026);
    Check(last != nullptr && last != store.FindById(1001) &&
              store.FindById(9999) == nullptr && !store.ContainsId(9999),
          "样例末条 1026 存在；不存在的 9999 返回 nullptr");
    Check(store.ContainsId(1001) && store.FindById(1001) == first,
          "ContainsId / FindById 行为一致");

    // ---- 读写往返：Load → Save → 字节级一致 → 再 Load 成同样的记录 ----
    const std::string original = ReadFileBytes("data/records.csv");
    const std::string saved_path = "build/test_records_saved.csv";
    Check(!original.empty() && store.Save(saved_path),
          "Save 写回 build/test_records_saved.csv 成功");
    const std::string saved = ReadFileBytes(saved_path);
    Check(!saved.empty() && saved == original,
          "Load → Save 往返：保存内容与原始 data/records.csv 逐字节一致");
    proj::DataStore reloaded;
    Check(reloaded.Load(saved_path) && reloaded.Count() == store.Count() &&
              reloaded.All().size() == store.All().size(),
          "再 Load 保存的文件：条数一致");
    bool same_records = reloaded.All().size() == store.All().size();
    for (size_t i = 0; same_records && i < store.All().size(); ++i) {
        const proj::Record& a = store.All()[i];
        const proj::Record& b = reloaded.All()[i];
        same_records = a.id == b.id && a.title == b.title && a.category == b.category &&
                       a.keywords == b.keywords && a.heat == b.heat;
    }
    Check(same_records, "再 Load 后每条记录的字段与原数据完全一致");

    // 含中文逗号、全角逗号、多关键词、空白与 0 热度的记录也能往返。
    const std::string custom_path = "build/test_records_custom.csv";
    Check(WriteTextFile(custom_path,
                        "id|title|category|keywords|heat\n"
                        "1|标题,带英文逗号|分类,带逗号|关键词A;关键词 B|0\n"
                        "2|第二个, 标题（全角，逗号）|分类|单个词|7\n"
                        "3|空关键词标题|分类||12\n"),
          "写入含逗号 / 空关键词的自定义数据文件");
    proj::DataStore custom;
    Check(custom.Load(custom_path) && custom.Count() == 3,
          "Load 含逗号和空关键词的文件：3 条记录");
    const proj::Record* c1 = custom.FindById(1);
    Check(c1 != nullptr && c1->title == "标题,带英文逗号" && c1->category == "分类,带逗号" &&
              c1->keywords == std::vector<std::string>({"关键词A", "关键词 B"}) &&
              c1->heat == 0,
          "逗号留在字段里，关键词按分号拆成两项，heat = 0 保留");
    const proj::Record* c2 = custom.FindById(2);
    Check(c2 != nullptr && c2->title == "第二个, 标题（全角，逗号）" &&
              c2->keywords == std::vector<std::string>({"单个词"}) && c2->heat == 7,
          "全角逗号、全角括号标题与单关键词正确");
    const proj::Record* c3 = custom.FindById(3);
    Check(c3 != nullptr && c3->keywords.empty() && c3->heat == 12,
          "空关键词列解析为空列表（不产生空串关键词）");
    const std::string custom_saved_path = "build/test_records_custom_saved.csv";
    Check(custom.Save(custom_saved_path) && custom.Load(custom_saved_path) &&
              custom.Count() == 3 && custom.FindById(1) != nullptr &&
              custom.FindById(1)->keywords == std::vector<std::string>({"关键词A", "关键词 B"}),
          "自定义数据 Save → Load 往返字段保持不变");

    // ---- 兼容空白、CRLF、UTF-8 BOM、空行 ----
    const std::string tricky_path = "build/test_records_tricky.csv";
    Check(WriteTextFile(tricky_path,
                        "\xEF\xBB\xBFid|title|category|keywords|heat\r\n"
                        "\r\n"
                        "  10 | 带空白的标题 | 分类 | 词1 ; 词2 | 5  \r\n"
                        "\r\n"
                        "11|第二条|分类2|词3|8\r\n"),
          "写入带 BOM / CRLF / 空行 / 字段两侧空白的文件");
    proj::DataStore tricky;
    Check(tricky.Load(tricky_path) && tricky.Count() == 2,
          "Load 兼容 UTF-8 BOM、CRLF 换行和空行（2 条）");
    const proj::Record* t10 = tricky.FindById(10);
    Check(t10 != nullptr && t10->title == "带空白的标题" && t10->category == "分类" &&
              t10->keywords == std::vector<std::string>({"词1", "词2"}) && t10->heat == 5,
          "字段两侧空白被去掉，关键词 \"词1 ; 词2\" 拆成 词1 / 词2");
    Check(tricky.FindById(11) != nullptr && tricky.FindById(11)->title == "第二条",
          "CRLF 文件第二行正常解析");

    // ---- 非法数据文件：失败不覆盖已有数据、错误信息带行号 ----
    proj::DataStore kept;
    kept.Load("data/records.csv");
    const size_t kept_count = kept.Count();
    const std::string bad_header_path = "build/test_records_bad_header.csv";
    WriteTextFile(bad_header_path, "id,title,category,keywords,heat\n1|a|b|c|1\n");
    Check(!kept.Load(bad_header_path) && kept.Count() == kept_count &&
              kept.LastError().find("表头") != std::string::npos,
          "表头错误（逗号分隔）：加载失败、原数据保留、错误说明表头");
    const std::string bad_field_path = "build/test_records_bad_field.csv";
    WriteTextFile(bad_field_path, "id|title|category|keywords|heat\n1|a|b|c\n");
    Check(!kept.Load(bad_field_path) && kept.Count() == kept_count &&
              kept.LastError().find("第 2 行") != std::string::npos,
          "字段数不是 5：失败且错误信息带行号 2");
    const std::string bad_int_path = "build/test_records_bad_int.csv";
    WriteTextFile(bad_int_path, "id|title|category|keywords|heat\nx|a|b|c|1\n");
    Check(!kept.Load(bad_int_path) && kept.Count() == kept_count &&
              kept.LastError().find("id") != std::string::npos,
          "id 非整数：失败且错误信息指出 id");
    const std::string dup_id_path = "build/test_records_dup_id.csv";
    WriteTextFile(dup_id_path,
                  "id|title|category|keywords|heat\n"
                  "1|a|b|c|1\n"
                  "1|d|e|f|2\n");
    Check(!kept.Load(dup_id_path) && kept.Count() == kept_count &&
              kept.LastError().find("重复") != std::string::npos,
          "文件内重复 id：失败且错误信息指出重复");
    const std::string empty_path = "build/test_records_empty.csv";
    WriteTextFile(empty_path, "");
    Check(!kept.Load(empty_path) && kept.Count() == kept_count &&
              kept.LastError().find("空") != std::string::npos,
          "空文件：加载失败且错误信息说明文件为空");
    Check(!kept.Load("build/test_no_such_file.csv") &&
              kept.LastError().find("无法打开") != std::string::npos,
          "不存在的数据文件：加载失败并说明无法打开");
    Check(kept.FindById(1001) != nullptr && kept.Count() == kept_count,
          "多次加载失败后，原有 26 条数据仍然完整");

    // 写不进去的路径：Save 返回 false 并给出原因。
    Check(!store.Save("build/test_records_saved.csv/sub/file.csv") &&
              !store.LastError().empty(),
          "Save 到非法路径返回 false 并给出原因");
}

// ---------------- 顺序查找与哨兵顺序查找 ----------------

void TestSequential()
{
    std::cout << "\n== 顺序查找 ==\n";

    // 基础数组 [3, 7, 1, 9, 5]（无序，重复元素时两种实现命中位置不同）。
    const std::vector<int> data = {3, 7, 1, 9, 5};

    seq::SearchResult r = seq::SequentialSearch(data, 7);
    Check(r.found && r.index == 1 && r.comparisons == 2,
          "SequentialSearch([3,7,1,9,5], 7) 命中下标 1，比较 2 次");

    r = seq::SequentialSearch(data, 4);
    Check(!r.found && r.comparisons == 5,
          "SequentialSearch([3,7,1,9,5], 4) 未命中，比较 5 次");

    r = seq::SequentialSearch(data, 3);
    Check(r.found && r.index == 0 && r.comparisons == 1,
          "SequentialSearch([3,7,1,9,5], 3) 命中下标 0，比较 1 次");

    const std::vector<int> empty;
    r = seq::SequentialSearch(empty, 1);
    Check(!r.found && r.comparisons == 0,
          "SequentialSearch(空表, 1) 未命中，0 次比较");

    const std::vector<int> single = {42};
    r = seq::SequentialSearch(single, 42);
    Check(r.found && r.index == 0 && r.comparisons == 1,
          "SequentialSearch([42], 42) 命中，比较 1 次");
    r = seq::SequentialSearch(single, 41);
    Check(!r.found && r.comparisons == 1,
          "SequentialSearch([42], 41) 未命中，比较 1 次");

    // 重复元素：基础版命中第一个，哨兵版从表尾扫描命中最后一个。
    const std::vector<int> dup = {5, 3, 5};
    r = seq::SequentialSearch(dup, 5);
    Check(r.found && r.index == 0 && r.comparisons == 1,
          "SequentialSearch([5,3,5], 5) 命中首个下标 0，比较 1 次");
    r = seq::SentinelSequentialSearch(dup, 5);
    Check(r.found && r.index == 2 && r.comparisons == 1,
          "SentinelSequentialSearch([5,3,5], 5) 命中末尾下标 2，比较 1 次");

    // 哨兵版：命中、未命中、空表、首元素恰好是 key。
    r = seq::SentinelSequentialSearch(data, 9);
    Check(r.found && r.index == 3 && r.comparisons == 2,
          "SentinelSequentialSearch([3,7,1,9,5], 9) 命中，比较 2 次");
    r = seq::SentinelSequentialSearch(data, 4);
    Check(!r.found && r.comparisons == 5,
          "SentinelSequentialSearch([3,7,1,9,5], 4) 未命中，比较 5 次（含哨兵）");
    r = seq::SentinelSequentialSearch(empty, 1);
    Check(!r.found && r.comparisons == 0,
          "SentinelSequentialSearch(空表, 1) 未命中，0 次比较");

    const std::vector<int> first_key = {7, 1, 9};
    r = seq::SentinelSequentialSearch(first_key, 7);
    Check(r.found && r.index == 0 && r.comparisons == 3,
          "SentinelSequentialSearch([7,1,9], 7) 原 0 号命中，比较 3 次");
}

// ---------------- 有序表查找 ----------------

void TestOrdered()
{
    std::cout << "\n== 有序表查找 ==\n";

    const std::vector<int> data = {1, 3, 5, 7, 9};

    // 二分查找。
    ord::SearchResult r = ord::BinarySearch(data, 5);
    Check(r.found && r.index == 2 && r.comparisons == 1,
          "BinarySearch([1,3,5,7,9], 5) 命中下标 2，比较 1 次");

    r = ord::BinarySearch(data, 1);
    Check(r.found && r.index == 0 && r.comparisons == 2,
          "BinarySearch([1,3,5,7,9], 1) 命中下标 0，比较 2 次");

    r = ord::BinarySearch(data, 9);
    Check(r.found && r.index == 4 && r.comparisons == 3,
          "BinarySearch([1,3,5,7,9], 9) 命中下标 4，比较 3 次");

    r = ord::BinarySearch(data, 4);
    Check(!r.found && r.comparisons == 3,
          "BinarySearch([1,3,5,7,9], 4) 未命中，比较 3 次");

    r = ord::BinarySearch(data, 0);
    Check(!r.found && r.comparisons == 2,
          "BinarySearch([1,3,5,7,9], 0) 未命中，比较 2 次");

    const std::vector<int> empty;
    r = ord::BinarySearch(empty, 1);
    Check(!r.found && r.comparisons == 0,
          "BinarySearch(空表, 1) 未命中，0 次比较");

    const std::vector<int> single = {42};
    r = ord::BinarySearch(single, 42);
    Check(r.found && r.index == 0 && r.comparisons == 1,
          "BinarySearch([42], 42) 命中，比较 1 次");
    r = ord::BinarySearch(single, 41);
    Check(!r.found && r.comparisons == 1,
          "BinarySearch([42], 41) 未命中，比较 1 次");

    // 重复元素：只要命中且 data[index] == key 即视为正确。
    const std::vector<int> dup = {2, 4, 4, 4, 6};
    r = ord::BinarySearch(dup, 4);
    Check(r.found && dup[r.index] == 4,
          "BinarySearch([2,4,4,4,6], 4) 命中重复元素");
    r = ord::InterpolationSearch(dup, 4);
    Check(r.found && dup[r.index] == 4,
          "InterpolationSearch([2,4,4,4,6], 4) 命中重复元素");
    r = ord::FibonacciSearch(dup, 4);
    Check(r.found && dup[r.index] == 4,
          "FibonacciSearch([2,4,4,4,6], 4) 命中重复元素");

    // 插值查找：命中、未命中、越界（0 次比较）、端点全相等。
    r = ord::InterpolationSearch(data, 7);
    Check(r.found && r.index == 3,
          "InterpolationSearch([1,3,5,7,9], 7) 命中下标 3");
    r = ord::InterpolationSearch(data, 4);
    Check(!r.found, "InterpolationSearch([1,3,5,7,9], 4) 未命中");
    r = ord::InterpolationSearch(data, 0);
    Check(!r.found && r.comparisons == 0,
          "InterpolationSearch([1,3,5,7,9], 0) 小于最小值，0 次比较");
    r = ord::InterpolationSearch(empty, 1);
    Check(!r.found && r.comparisons == 0,
          "InterpolationSearch(空表, 1) 未命中，0 次比较");
    r = ord::InterpolationSearch(single, 42);
    Check(r.found && r.index == 0,
          "InterpolationSearch([42], 42) 命中");
    const std::vector<int> same = {5, 5, 5};
    r = ord::InterpolationSearch(same, 5);
    Check(r.found && same[r.index] == 5,
          "InterpolationSearch([5,5,5], 5) 端点相等不除零，命中");

    // 斐波那契查找：命中、未命中、空表、单元素、末尾元素。
    r = ord::FibonacciSearch(data, 5);
    Check(r.found && r.index == 2,
          "FibonacciSearch([1,3,5,7,9], 5) 命中下标 2");
    r = ord::FibonacciSearch(data, 9);
    Check(r.found && r.index == 4,
          "FibonacciSearch([1,3,5,7,9], 9) 命中末尾下标 4");
    r = ord::FibonacciSearch(data, 4);
    Check(!r.found, "FibonacciSearch([1,3,5,7,9], 4) 未命中");
    r = ord::FibonacciSearch(empty, 1);
    Check(!r.found && r.comparisons == 0,
          "FibonacciSearch(空表, 1) 未命中，0 次比较");
    r = ord::FibonacciSearch(single, 42);
    Check(r.found && r.index == 0,
          "FibonacciSearch([42], 42) 命中");
}

// ---------------- 索引顺序表 ----------------

void TestIndexed()
{
    std::cout << "\n== 索引顺序表 ==\n";

    // 块内可以无序：[3,7] | [1,9] | [5]
    const std::vector<int> data = {3, 7, 1, 9, 5};
    const idx::IndexedSequentialTable table(data, 2);

    idx::SearchResult r = table.Search(7);
    Check(r.found && r.index == 1 && r.comparisons == 3,
          "IndexedSequentialTable([3,7,1,9,5], 块 2).Search(7) 命中下标 1，比较 3 次");

    r = table.Search(9);
    Check(r.found && r.index == 3 && r.comparisons == 4,
          "IndexedSequentialTable([3,7,1,9,5], 块 2).Search(9) 命中下标 3，比较 4 次");

    r = table.Search(4);
    Check(!r.found && r.comparisons == 3,
          "IndexedSequentialTable([3,7,1,9,5], 块 2).Search(4) 未命中，比较 3 次");

    r = table.Search(99);
    Check(!r.found && r.comparisons == 3,
          "IndexedSequentialTable([3,7,1,9,5], 块 2).Search(99) 大于所有块，比较 3 次");

    r = table.Search(0);
    Check(!r.found && r.comparisons == 3,
          "IndexedSequentialTable([3,7,1,9,5], 块 2).Search(0) 小于块首，未命中");

    const std::vector<int> empty;
    const idx::IndexedSequentialTable empty_table(empty, 2);
    r = empty_table.Search(1);
    Check(!r.found && r.comparisons == 0,
          "IndexedSequentialTable(空表, 块 2).Search(1) 未命中，0 次比较");

    const std::vector<int> single = {42};
    const idx::IndexedSequentialTable single_table(single, 4);
    r = single_table.Search(42);
    Check(r.found && r.index == 0 && r.comparisons == 2,
          "IndexedSequentialTable([42], 块 4).Search(42) 命中，比较 2 次");
    r = single_table.Search(41);
    Check(!r.found && r.comparisons == 2,
          "IndexedSequentialTable([42], 4).Search(41) 未命中，比较 2 次");

    // block_size == 0 视作整表一块；block_size > n 自然只有一块。
    const std::vector<int> small = {1, 2, 3};
    const idx::IndexedSequentialTable whole(small, 0);
    r = whole.Search(3);
    Check(r.found && r.index == 2 && r.comparisons == 4,
          "IndexedSequentialTable([1,2,3], 块 0).Search(3) 整表一块，命中下标 2");
    const idx::IndexedSequentialTable big_block(small, 10);
    r = big_block.Search(2);
    Check(r.found && r.index == 1,
          "IndexedSequentialTable([1,2,3], 块 10).Search(2) 命中");

    // 重复元素：[5,3] | [5]，块内顺序扫描返回最左匹配。
    const std::vector<int> dup = {5, 3, 5};
    const idx::IndexedSequentialTable dup_table(dup, 2);
    r = dup_table.Search(5);
    Check(r.found && r.index == 0 && r.comparisons == 2,
          "IndexedSequentialTable([5,3,5], 块 2).Search(5) 命中块内最左下标 0");
}

// ---------------- 比较次数横向对比（同一组数据与关键字） ----------------

void CompareComparisons()
{
    std::cout << "\n== 比较次数对比（升序表 n=10，索引块大小 4） ==\n";

    const std::vector<int> data = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    const idx::IndexedSequentialTable table(data, 4);

    std::cout << std::left << std::setw(6) << "key"
              << std::setw(6) << "seq"
              << std::setw(6) << "sent"
              << std::setw(6) << "bin"
              << std::setw(7) << "interp"
              << std::setw(5) << "fib"
              << std::setw(8) << "indexed"
              << "result (found@idx)\n";

    const std::vector<int> keys = {10, 55, 100, 5, 200};
    for (int key : keys) {
        const seq::SearchResult sq = seq::SequentialSearch(data, key);
        const seq::SearchResult si = seq::SentinelSequentialSearch(data, key);
        const ord::SearchResult bi = ord::BinarySearch(data, key);
        const ord::SearchResult ip = ord::InterpolationSearch(data, key);
        const ord::SearchResult fb = ord::FibonacciSearch(data, key);
        const idx::SearchResult ix = table.Search(key);

        std::cout << std::left << std::setw(6) << key
                  << std::setw(6) << sq.comparisons
                  << std::setw(6) << si.comparisons
                  << std::setw(6) << bi.comparisons
                  << std::setw(7) << ip.comparisons
                  << std::setw(5) << fb.comparisons
                  << std::setw(8) << ix.comparisons
                  << (sq.found ? "found@" + std::to_string(sq.index) : "miss")
                  << '\n';
    }
}

// ---------------- 二叉搜索树与 AVL 树 ----------------

bool IsSortedStrict(const std::vector<int>& values)
{
    for (size_t i = 1; i < values.size(); ++i) {
        if (values[i - 1] >= values[i]) {
            return false;
        }
    }
    return true;
}

std::vector<int> MakeRange(int n, bool ascending)
{
    std::vector<int> keys(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        keys[static_cast<size_t>(i)] = ascending ? (i + 1) : (n - i);
    }
    return keys;
}

// 通用：把一组 key 插入 BST 与 AVL，检查中序有序、节点数、查找命中。
void TestTreeInsertion(const std::string& label, const std::vector<int>& keys)
{
    tree::BinarySearchTree bst;
    tree::AVLTree avl;
    bool all_inserted_bst = true;
    bool all_inserted_avl = true;
    for (int key : keys) {
        all_inserted_bst = bst.Insert(key) && all_inserted_bst;
        all_inserted_avl = avl.Insert(key) && all_inserted_avl;
    }

    std::vector<int> expected = keys;
    std::sort(expected.begin(), expected.end());

    Check(all_inserted_bst && bst.InOrder() == expected &&
              static_cast<int>(bst.InOrder().size()) == bst.NodeCount(),
          "BST " + label + " 插入后中序有序且节点数一致");
    Check(all_inserted_avl && avl.InOrder() == expected &&
              static_cast<int>(avl.InOrder().size()) == avl.NodeCount(),
          "AVL " + label + " 插入后中序有序且节点数一致");

    bool bst_found = true;
    bool avl_found = true;
    for (int key : keys) {
        const tree::SearchResult rb = bst.Search(key);
        const tree::SearchResult ra = avl.Search(key);
        bst_found = bst_found && rb.found && rb.comparisons > 0;
        avl_found = avl_found && ra.found && ra.comparisons > 0;
    }
    // 相邻 key 之间若有空隙，挑一个不存在的值验证未命中。
    const int missing = keys.empty() ? 0 : *std::max_element(keys.begin(), keys.end()) + 1000;
    const tree::SearchResult mb = bst.Search(missing);
    const tree::SearchResult ma = avl.Search(missing);
    Check(bst_found && !mb.found, "BST " + label + " 查找全部命中，不存在的 key 未命中");
    Check(avl_found && !ma.found, "AVL " + label + " 查找全部命中，不存在的 key 未命中");
}

void TestBSTAVLBasic()
{
    std::cout << "\n== 二叉搜索树与 AVL 树：插入 / 查找 / 删除 ==\n";

    // 空树。
    tree::BinarySearchTree empty_bst;
    tree::AVLTree empty_avl;
    Check(empty_bst.Height() == 0 && empty_bst.NodeCount() == 0 &&
              empty_bst.InOrder().empty() && !empty_bst.Search(1).found &&
              !empty_bst.Remove(1),
          "空 BST：高度 0、节点 0、查找/删除未命中");
    Check(empty_avl.Height() == 0 && empty_avl.NodeCount() == 0 &&
              empty_avl.InOrder().empty() && !empty_avl.Search(1).found &&
              !empty_avl.Remove(1) && empty_avl.RotationCount() == 0,
          "空 AVL：高度 0、节点 0、查找/删除未命中、旋转 0 次");

    // 单节点与重复插入。
    tree::BinarySearchTree bst;
    tree::AVLTree avl;
    Check(bst.Insert(5) && !bst.Insert(5) && bst.Height() == 1 && bst.NodeCount() == 1,
          "BST 单节点：插入成功、重复插入返回 false、高度 1");
    Check(avl.Insert(5) && !avl.Insert(5) && avl.Height() == 1 && avl.NodeCount() == 1,
          "AVL 单节点：插入成功、重复插入返回 false、高度 1");

    // 三组数据：乱序、升序、逆序。
    const std::vector<int> shuffled = {50, 30, 70, 20, 40, 60, 80, 35, 45, 65};
    TestTreeInsertion("乱序", shuffled);
    TestTreeInsertion("升序", MakeRange(15, true));
    TestTreeInsertion("逆序", MakeRange(15, false));

    // 升序插入：BST 退化成链，AVL 保持对数高度。
    std::cout << "\n-- 升序插入 1..15 后的树高 --\n";
    tree::BinarySearchTree asc_bst;
    tree::AVLTree asc_avl;
    for (int i = 1; i <= 15; ++i) {
        asc_bst.Insert(i);
        asc_avl.Insert(i);
    }
    std::cout << "  BST 高度 = " << asc_bst.Height() << "，AVL 高度 = " << asc_avl.Height()
              << "，AVL 旋转次数 = " << asc_avl.RotationCount() << '\n';
    Check(asc_bst.Height() == 15, "升序 15 个 key：BST 退化为链，高度 15");
    Check(asc_avl.Height() <= 4, "升序 15 个 key：AVL 高度不超过 4（ceil(log2(16))=4）");

    // 逆序插入同理。
    tree::BinarySearchTree desc_bst;
    tree::AVLTree desc_avl;
    for (int i = 15; i >= 1; --i) {
        desc_bst.Insert(i);
        desc_avl.Insert(i);
    }
    std::cout << "  BST 高度 = " << desc_bst.Height() << "，AVL 高度 = " << desc_avl.Height()
              << "，AVL 旋转次数 = " << desc_avl.RotationCount() << '\n';
    Check(desc_bst.Height() == 15 && desc_avl.Height() <= 4,
          "逆序 15 个 key：BST 高度 15，AVL 保持对数高度");

    // 乱序插入 100 个 key：AVL 高度应满足 AVL 最坏高度下界。
    std::vector<int> shuffled100 = MakeRange(100, true);
    std::mt19937 rng(20261225);
    std::shuffle(shuffled100.begin(), shuffled100.end(), rng);
    tree::BinarySearchTree rand_bst;
    tree::AVLTree rand_avl;
    for (int key : shuffled100) {
        rand_bst.Insert(key);
        rand_avl.Insert(key);
    }
    std::cout << "  乱序插入 100 个 key：BST 高度 = " << rand_bst.Height()
              << "，AVL 高度 = " << rand_avl.Height()
              << "，AVL 旋转次数 = " << rand_avl.RotationCount() << '\n';
    Check(rand_avl.NodeCount() == 100 && rand_avl.Height() <= 8 && rand_bst.Height() >= rand_avl.Height(),
          "乱序 100 个 key：AVL 节点 100、高度 <= 8 且不高于 BST");

    // AVL 平衡性不变量：随机增删 400 步后，每个节点左右子树高度差 <= 1，
    // 且 Height() 与中序遍历节点数自洽（用 Search 的路径长度上界间接验证平衡）。
    tree::AVLTree fuzz;
    std::mt19937 frng(20261225);
    std::uniform_int_distribution<int> key_dist(0, 99);
    bool fuzz_ok = true;
    for (int step = 0; step < 400; ++step) {
        const int key = key_dist(frng);
        if (step % 2 == 0) {
            fuzz.Insert(key);
        } else {
            fuzz.Remove(key);
        }
        // 每 50 步检查：中序严格有序、节点数一致，高度不超过 AVL 高度上界。
        if (step % 50 == 49) {
            const std::vector<int> in_order = fuzz.InOrder();
            const int nodes = fuzz.NodeCount();
            int bound = 0;
            {
                // 高度上界：log_phi(n+2) - 1，用保守的 1.44 * log2(n+2) 向上取整。
                double n_plus_2 = static_cast<double>(nodes) + 2.0;
                bound = 2;
                while (std::pow(1.618, bound - 1) - 1 < n_plus_2 && bound < 64) {
                    ++bound;
                }
            }
            if (!IsSortedStrict(in_order) || static_cast<int>(in_order.size()) != nodes ||
                fuzz.Height() > bound) {
                fuzz_ok = false;
            }
        }
    }
    std::cout << "  随机增删 400 步后：节点 " << fuzz.NodeCount() << "，高度 " << fuzz.Height()
              << "，旋转 " << fuzz.RotationCount() << '\n';
    Check(fuzz_ok, "AVL 随机增删 400 步：中序严格有序、节点数一致、高度不超过 AVL 上界");
    Check(fuzz.RotationCount() > 0, "AVL 随机增删过程中发生过旋转");
}

// 删除测试：三种情况 + 删除后中序有序 + 删除导致旋转。
void TestTreeDeletion()
{
    std::cout << "\n== 二叉搜索树与 AVL 树：删除 ==\n";

    // 三种删除情况：叶子 / 只有一边孩子 / 两个孩子。
    const std::vector<int> keys = {50, 30, 70, 20, 40, 60, 80, 35, 45};

    tree::BinarySearchTree bst;
    tree::AVLTree avl;
    for (int key : keys) {
        bst.Insert(key);
        avl.Insert(key);
    }

    std::vector<int> expect = keys;
    std::sort(expect.begin(), expect.end());

    // 叶子 20。
    expect.erase(std::find(expect.begin(), expect.end(), 20));
    Check(bst.Remove(20) && bst.InOrder() == expect && !bst.Search(20).found &&
              bst.NodeCount() == 8,
          "BST 删除叶子 20，中序仍有序、查找未命中");
    Check(avl.Remove(20) && avl.InOrder() == expect && !avl.Search(20).found &&
              avl.NodeCount() == 8,
          "AVL 删除叶子 20，中序仍有序、查找未命中");

    // 只有一个孩子 60（其下挂比它大的节点才能出现单孩子，这里先给 60 添右孩子 65）。
    bst.Insert(65);
    avl.Insert(65);
    expect.insert(std::upper_bound(expect.begin(), expect.end(), 65), 65);
    expect.erase(std::find(expect.begin(), expect.end(), 60));
    Check(bst.Remove(60) && bst.InOrder() == expect && !bst.Search(60).found,
          "BST 删除单孩子节点 60（孩子 65 顶替），中序仍有序");
    Check(avl.Remove(60) && avl.InOrder() == expect && !avl.Search(60).found,
          "AVL 删除单孩子节点 60（孩子 65 顶替），中序仍有序");

    // 两个孩子 30：后继 35 顶替。
    expect.erase(std::find(expect.begin(), expect.end(), 30));
    Check(bst.Remove(30) && bst.InOrder() == expect && !bst.Search(30).found &&
              bst.Search(35).found,
          "BST 删除双孩子节点 30，后继 35 接替、中序仍有序");
    Check(avl.Remove(30) && avl.InOrder() == expect && !avl.Search(30).found &&
              avl.Search(35).found,
          "AVL 删除双孩子节点 30，后继 35 接替、中序仍有序");

    // 删除不存在的 key。
    Check(!bst.Remove(999) && !avl.Remove(999), "删除不存在的 key 返回 false");

    // 删除导致 AVL 旋转：按 1..N 升序建树（AVL 完美平衡），删除最左叶子会触发不平衡。
    // 先插入 1..7 -> AVL 根 4，左右子树 2/6。删 1 后节点 2 左高 0 右高 0 仍平衡；
    // 删 1、2、3 后右侧偏重，触发 RR/LR 调整，产生旋转。
    std::cout << "\n-- 删除触发 AVL 旋转 --\n";
    tree::AVLTree rot_avl;
    for (int i = 1; i <= 7; ++i) {
        rot_avl.Insert(i);
    }
    const long long rot_before = rot_avl.RotationCount();
    for (int i = 1; i <= 3; ++i) {
        rot_avl.Remove(i);
    }
    const long long rot_after = rot_avl.RotationCount();
    std::cout << "  插入 1..7 后旋转 = " << rot_before
              << "，删除 1,2,3 后旋转 = " << rot_after
              << "，删除后高度 = " << rot_avl.Height() << '\n';
    Check(rot_after > rot_before, "AVL 删除叶子 1,2,3 后发生旋转");
    Check(IsSortedStrict(rot_avl.InOrder()) && rot_avl.NodeCount() == 4,
          "AVL 删除后中序仍有序、节点数 4");

    // 更系统的删除旋转测试：升序 1..15，删除左边若干节点，校验中序/节点数/平衡。
    tree::AVLTree del_avl;
    for (int i = 1; i <= 15; ++i) {
        del_avl.Insert(i);
    }
    const long long rot_before2 = del_avl.RotationCount();
    std::vector<int> remain;
    for (int i = 1; i <= 15; ++i) {
        remain.push_back(i);
    }
    for (int i = 1; i <= 8; ++i) {
        del_avl.Remove(i);
        remain.erase(std::find(remain.begin(), remain.end(), i));
    }
    const long long rot_after2 = del_avl.RotationCount();
    std::cout << "  插入 1..15 后旋转 = " << rot_before2
              << "，删除 1..8 后旋转 = " << rot_after2
              << "，删除后高度 = " << del_avl.Height() << '\n';
    Check(rot_after2 > rot_before2 && del_avl.InOrder() == remain &&
              del_avl.NodeCount() == 7 && del_avl.Height() <= 4,
          "AVL 升序 15 个 key 删除 1..8：中序正确、高度 <= 4、产生旋转");

    // 删除后再插入，仍保持有序。
    del_avl.Insert(100);
    remain.push_back(100);
    Check(del_avl.InOrder() == remain && del_avl.Search(100).found,
          "AVL 删除后再插入 100，中序正确、查找命中");
}

// ---------------- Trie（前缀树） ----------------

void TestTrie()
{
    std::cout << "\n== Trie ==\n";

    // 空 Trie 只有根节点，高度 0。
    tr::Trie empty_trie;
    Check(empty_trie.NodeCount() == 1 && empty_trie.Height() == 0 &&
              !empty_trie.Search("a") && !empty_trie.StartsWith("a") &&
              !empty_trie.Remove("a"),
          "空 Trie：NodeCount=1、Height=0、Search/StartsWith/Remove 均 false");

    // 插入共享前缀的四个词：do / dog / cat / car。
    tr::Trie trie;
    trie.Insert("do");
    trie.Insert("dog");
    trie.Insert("cat");
    trie.Insert("car");

    // 节点数：root + d,o,g + c,a,t,r = 8；高度 = 最长词长 3。
    // 总字符数 2+3+3+3=11，实际新增节点 7，共享 4 条前缀边（d-o 被 do/dog 共享，c-a 被 cat/car 共享）。
    Check(trie.NodeCount() == 8, "插入 do/dog/cat/car 后 NodeCount=8（前缀共享）");
    Check(trie.Height() == 3, "插入 do/dog/cat/car 后 Height=3");

    Check(trie.Search("do") && trie.Search("dog") && trie.Search("cat") && trie.Search("car"),
          "Search：do / dog / cat / car 均命中");
    Check(!trie.Search("d") && !trie.Search("ca") && !trie.Search("dogs") && !trie.Search("cow"),
          "Search：仅前缀的 d / ca 及不存在的 dogs / cow 均未命中");

    Check(trie.StartsWith("d") && trie.StartsWith("do") && trie.StartsWith("dog") &&
              trie.StartsWith("c") && trie.StartsWith("ca") && trie.StartsWith("cat"),
          "StartsWith：d / do / dog / c / ca / cat 均 true");
    Check(!trie.StartsWith("dogs") && !trie.StartsWith("x") && !trie.StartsWith("cb"),
          "StartsWith：dogs / x / cb 均 false");
    Check(trie.StartsWith(""), "StartsWith 空前缀为 true");

    // 重复插入同一个词不新增节点。
    trie.Insert("dog");
    trie.Insert("do");
    Check(trie.NodeCount() == 8 && trie.Height() == 3 && trie.Search("dog"),
          "重复插入 dog / do 后节点数、高度不变，Search 仍命中");

    // 删除 dog：g 节点被回收，但 d、o 是 do 的路径且 o 仍是词尾，必须保留。
    Check(trie.Remove("dog"), "Remove(\"dog\") 返回 true");
    Check(!trie.Search("dog") && !trie.StartsWith("dog"),
          "删除 dog 后 Search / StartsWith(\"dog\") 均 false");
    Check(trie.Search("do") && trie.StartsWith("do") && trie.NodeCount() == 7 &&
              trie.Height() == 3,
          "删除 dog 后 do 仍命中，公共前缀保留（NodeCount=7，Height 仍为 3，因 cat/car 长度为 3）");
    Check(trie.Search("cat") && trie.Search("car"),
          "删除 dog 不影响 cat / car");
    Check(!trie.Remove("dog") && !trie.Remove("bird"),
          "删除不存在的 dog（已删）/ bird 返回 false");

    // 删除 do：o 不再被共享且不再是词尾，o、d 一起回收。
    Check(trie.Remove("do") && !trie.Search("do") && !trie.StartsWith("do") &&
              trie.NodeCount() == 5 && trie.Height() == 3,
          "删除 do 后回收 d-o 路径，NodeCount=5，cat / car 仍在");
    Check(trie.Search("cat") && trie.Search("car"), "删除 do 后 cat / car 仍命中");

    // 删除一个词的中间节点不影响共享前缀的兄弟词：删除 cat，c-a 仍被 car 共享。
    Check(trie.Remove("cat") && !trie.Search("cat") && !trie.StartsWith("cat") &&
              trie.Search("car") && trie.StartsWith("ca") && trie.NodeCount() == 4,
          "删除 cat 后不影响 car，公共前缀 ca 保留，NodeCount=4");
    Check(trie.Search("c") == false && trie.StartsWith("c") && trie.StartsWith("ca"),
          "删除 cat 后 c / ca 只是前缀，Search 未命中但 StartsWith 命中");

    // 删除后被回收的路径可以重新插入。
    Check(trie.Remove("car") && trie.NodeCount() == 1 && trie.Height() == 0,
          "删除最后一个词 car 后只剩根节点，NodeCount=1、Height=0");
    trie.Insert("car");
    Check(trie.Search("car") && trie.NodeCount() == 4 && trie.Height() == 3,
          "重新插入 car 后恢复命中，NodeCount=4、Height=3");

    // 空字符串：作为合法词落在根节点上。
    tr::Trie empty_word;
    empty_word.Insert("");
    Check(empty_word.Search("") && empty_word.StartsWith("") &&
              empty_word.NodeCount() == 1 && empty_word.Height() == 0,
          "插入空串：Search(\"\")=true，仅根节点");
    empty_word.Insert("a");
    Check(empty_word.Search("") && empty_word.Search("a") && empty_word.NodeCount() == 2,
          "空串与普通词共存");
    Check(empty_word.Remove("") && !empty_word.Search("") && empty_word.Search("a") &&
              empty_word.NodeCount() == 2,
          "删除空串只清根节点词尾标记，不影响 a");

    // WordsWithPrefix：枚举以某前缀开头的全部词。
    tr::Trie prefix_trie;
    for (const char* word : {"do", "dog", "doge", "cat", "car", "carbon"}) {
        prefix_trie.Insert(word);
    }
    std::vector<std::string> found = prefix_trie.WordsWithPrefix("do");
    std::sort(found.begin(), found.end());
    Check(found == std::vector<std::string>({"do", "dog", "doge"}),
          "WordsWithPrefix(\"do\")：返回 do / dog / doge（排序后对比）");
    found = prefix_trie.WordsWithPrefix("ca");
    std::sort(found.begin(), found.end());
    Check(found == std::vector<std::string>({"car", "carbon", "cat"}),
          "WordsWithPrefix(\"ca\")：返回 car / carbon / cat");
    Check(prefix_trie.WordsWithPrefix("z").empty() &&
              prefix_trie.WordsWithPrefix("dogs").empty(),
          "WordsWithPrefix：不存在的路径返回空列表");
    found = prefix_trie.WordsWithPrefix("");
    Check(found.size() == 6, "WordsWithPrefix(\"\")：枚举全部 6 个词");
}

// ---------------- 子项目一：四种索引的检索核心 ----------------

std::vector<int> IdsOf(const std::vector<proj::Record>& records)
{
    std::vector<int> ids;
    ids.reserve(records.size());
    for (const proj::Record& r : records) {
        ids.push_back(r.id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

bool StartsWithText(const std::string& text, const std::string& prefix)
{
    return text.compare(0, prefix.size(), prefix) == 0;
}

bool HasKeyword(const proj::Record& rec, const std::string& keyword)
{
    return std::find(rec.keywords.begin(), rec.keywords.end(), keyword) != rec.keywords.end();
}

void TestRetrieval()
{
    std::cout << "\n== 子项目一：四种索引检索 ==\n";

    proj::DataStore store;
    Check(store.Load("data/records.csv"), "加载 data/records.csv 成功");

    proj::Retrieval ret(store.All());
    Check(ret.Count() == store.Count(), "Retrieval 记录数与数据源一致");

    // 统计信息。
    const proj::RetrievalStats stats = ret.Stats();
    std::cout << "  索引统计：记录 " << stats.records
              << "，标题 " << stats.distinct_titles
              << "，关键词 " << stats.distinct_keywords
              << "，分类 " << stats.distinct_categories
              << "，AVL 高度 " << stats.id_tree_height
              << "（节点 " << stats.id_tree_nodes << "，旋转 " << stats.id_tree_rotations << "）"
              << "，Trie 节点 " << stats.title_trie_nodes
              << "（高度 " << stats.title_trie_height << "）\n";
    Check(stats.records == store.Count() && stats.id_tree_nodes == static_cast<int>(store.Count()) &&
              stats.id_tree_height <= 6 && stats.title_trie_nodes > 1,
          "Stats：AVL 节点数等于记录数、高度对数级；Trie 非空");

    // 1. 按 ID 精确查找：样例数据里每个 ID 都能查到，且记录内容一致。
    bool all_ids_found = true;
    int min_comparisons = 1000;
    int max_comparisons = 0;
    for (const proj::Record& rec : store.All()) {
        const proj::RetrievalResult r = ret.SearchById(rec.id);
        const bool same = r.found && r.matched == 1 && r.records.size() == 1 &&
                          r.records[0].id == rec.id && r.records[0].title == rec.title &&
                          r.records[0].category == rec.category &&
                          r.records[0].keywords == rec.keywords && r.records[0].heat == rec.heat;
        all_ids_found = all_ids_found && same && r.comparisons > 0;
        min_comparisons = std::min(min_comparisons, r.comparisons);
        max_comparisons = std::max(max_comparisons, r.comparisons);
    }
    std::cout << "  按 ID 查找（AVL）比较次数范围：" << min_comparisons << " ~ "
              << max_comparisons << '\n';
    Check(all_ids_found, "按 ID 精确查找：全部记录命中，字段一致，比较次数 > 0");

    const proj::RetrievalResult miss_id = ret.SearchById(9999);
    Check(!miss_id.found && miss_id.matched == 0 && miss_id.records.empty() &&
              miss_id.comparisons > 0,
          "按 ID 查 9999：未命中，返回空列表");

    // 2. 按标题前缀查找（Trie）。
    const proj::RetrievalResult prefix_data = ret.SearchByTitlePrefix("数据");
    std::vector<int> expect_data;
    for (const proj::Record& rec : store.All()) {
        if (StartsWithText(rec.title, "数据")) {
            expect_data.push_back(rec.id);
        }
    }
    std::sort(expect_data.begin(), expect_data.end());
    std::cout << "  前缀 \"数据\" 命中 " << prefix_data.matched << " 条：";
    for (const proj::Record& rec : prefix_data.records) {
        std::cout << rec.id << ' ';
    }
    std::cout << '\n';
    Check(prefix_data.matched == expect_data.size() && IdsOf(prefix_data.records) == expect_data &&
              !prefix_data.terms.empty(),
          "按标题前缀 \"数据\"：命中数与逐条比较结果一致，Trie 给出匹配标题");

    const proj::RetrievalResult prefix_find = ret.SearchByTitlePrefix("查找");
    Check(prefix_find.matched == 1 && prefix_find.records.size() == 1 &&
              prefix_find.records[0].id == 1003,
          "按标题前缀 \"查找\"：命中 1003");
    const proj::RetrievalResult prefix_none = ret.SearchByTitlePrefix("不存在的标题");
    Check(!prefix_none.found && prefix_none.matched == 0 && prefix_none.terms.empty(),
          "按标题前缀 \"不存在的标题\"：无命中、无匹配标题");
    const proj::RetrievalResult prefix_all = ret.SearchByTitlePrefix("");
    Check(prefix_all.matched == store.Count(),
          "按标题前缀 \"\"：命中全部记录");

    // 3. 按关键词查找（关键词倒排索引）。
    const proj::RetrievalResult kw_struct = ret.SearchByKeyword("数据结构");
    std::vector<int> expect_kw;
    for (const proj::Record& rec : store.All()) {
        if (HasKeyword(rec, "数据结构")) {
            expect_kw.push_back(rec.id);
        }
    }
    std::sort(expect_kw.begin(), expect_kw.end());
    std::cout << "  关键词 \"数据结构\" 命中 " << kw_struct.matched << " 条：";
    for (const proj::Record& rec : kw_struct.records) {
        std::cout << rec.id << ' ';
    }
    std::cout << '\n';
    Check(kw_struct.matched == expect_kw.size() && IdsOf(kw_struct.records) == expect_kw,
          "按关键词 \"数据结构\"：与逐条比较结果一致");

    const proj::RetrievalResult kw_cpp = ret.SearchByKeyword("C++");
    Check(kw_cpp.matched == 2 && IdsOf(kw_cpp.records) == std::vector<int>({1001, 1015}),
          "按关键词 \"C++\"：命中 1001、1015");
    const proj::RetrievalResult kw_none = ret.SearchByKeyword("不存在的关键词");
    Check(!kw_none.found && kw_none.matched == 0, "按关键词 \"不存在的关键词\"：无命中");

    // 4. 按分类筛选（分类倒排索引）。
    const proj::RetrievalResult cat_course = ret.FilterByCategory("课程资料");
    std::vector<int> expect_cat;
    for (const proj::Record& rec : store.All()) {
        if (rec.category == "课程资料") {
            expect_cat.push_back(rec.id);
        }
    }
    std::sort(expect_cat.begin(), expect_cat.end());
    std::cout << "  分类 \"课程资料\" 命中 " << cat_course.matched << " 条\n";
    Check(cat_course.matched == expect_cat.size() && IdsOf(cat_course.records) == expect_cat,
          "按分类 \"课程资料\"：与逐条比较结果一致");
    const proj::RetrievalResult cat_none = ret.FilterByCategory("不存在的分类");
    Check(!cat_none.found && cat_none.matched == 0, "按分类 \"不存在的分类\"：无命中");

    // 5. 热门资料 Top K（按 heat 降序，同热度按 ID 升序）。
    const proj::RetrievalResult top5 = ret.TopK(5);
    std::vector<int> expect_top;
    {
        std::vector<proj::Record> sorted = store.All();
        std::stable_sort(sorted.begin(), sorted.end(), [](const proj::Record& a, const proj::Record& b) {
            if (a.heat != b.heat) {
                return a.heat > b.heat;
            }
            return a.id < b.id;
        });
        for (int i = 0; i < 5 && i < static_cast<int>(sorted.size()); ++i) {
            expect_top.push_back(sorted[static_cast<size_t>(i)].id);
        }
    }
    std::cout << "  Top 5 热门：";
    for (const proj::Record& rec : top5.records) {
        std::cout << rec.id << '(' << rec.heat << ") ";
    }
    std::cout << '\n';
    // TopK 的结果顺序有含义（heat 降序），不能排序后比较，这里按原顺序取 ID。
    std::vector<int> top5_ids;
    for (const proj::Record& rec : top5.records) {
        top5_ids.push_back(rec.id);
    }
    Check(top5.matched == 5 && top5_ids == expect_top &&
              top5.records[0].heat >= top5.records[1].heat &&
              top5.records[1].heat >= top5.records[2].heat &&
              top5.records[2].heat >= top5.records[3].heat &&
              top5.records[3].heat >= top5.records[4].heat,
          "Top 5：命中 5 条、heat 降序且与排序结果一致");
    Check(ret.TopK(0).matched == 0 && ret.TopK(-3).matched == 0,
          "TopK(0) / TopK(-3)：无命中");
    Check(ret.TopK(1000).matched == store.Count(),
          "TopK(1000)：返回全部记录");

    // 空数据构建应安全。
    proj::Retrieval empty_ret;
    Check(empty_ret.Empty() && empty_ret.Count() == 0 &&
              !empty_ret.SearchById(1).found && empty_ret.TopK(5).matched == 0 &&
              empty_ret.SearchByTitlePrefix("数据").matched == 0 &&
              empty_ret.SearchByKeyword("C++").matched == 0 &&
              empty_ret.FilterByCategory("课程资料").matched == 0,
          "空 Retrieval：所有查询安全返回无命中");
}

// ---------------- 数据仓库增删改 & 索引同步 ----------------

// 用「暴力重建」校验索引与记录集合一致：对所有查询对比逐条扫描结果。
bool IndexesMatchRecords(const proj::Retrieval& ret)
{
    const std::vector<proj::Record>& records = ret.Records();
    if (records.size() != ret.Count()) {
        return false;
    }
    // 每个 ID 都能查到且内容一致。
    for (const proj::Record& rec : records) {
        const proj::RetrievalResult r = ret.SearchById(rec.id);
        if (!r.found || r.records.size() != 1 || r.records[0].title != rec.title ||
            r.records[0].category != rec.category || r.records[0].keywords != rec.keywords ||
            r.records[0].heat != rec.heat) {
            return false;
        }
    }
    // 记录里不存在的 ID 查不到。
    const int missing = 99999;
    if (ret.SearchById(missing).found) {
        return false;
    }
    // 按分类暴力对照。
    std::unordered_map<std::string, std::vector<int>> categories;
    for (const proj::Record& rec : records) {
        categories[rec.category].push_back(rec.id);
    }
    for (const auto& entry : categories) {
        const proj::RetrievalResult r = ret.FilterByCategory(entry.first);
        std::vector<int> expected = entry.second;
        std::sort(expected.begin(), expected.end());
        if (IdsOf(r.records) != expected || r.matched != expected.size()) {
            return false;
        }
    }
    if (ret.FilterByCategory("__no_such_category__").matched != 0) {
        return false;
    }
    // 按关键词暴力对照。
    std::unordered_map<std::string, std::vector<int>> keywords;
    for (const proj::Record& rec : records) {
        for (const std::string& kw : rec.keywords) {
            keywords[kw].push_back(rec.id);
        }
    }
    for (const auto& entry : keywords) {
        const proj::RetrievalResult r = ret.SearchByKeyword(entry.first);
        std::vector<int> expected = entry.second;
        std::sort(expected.begin(), expected.end());
        expected.erase(std::unique(expected.begin(), expected.end()), expected.end());
        if (IdsOf(r.records) != expected || r.matched != expected.size()) {
            return false;
        }
    }
    if (ret.SearchByKeyword("__no_such_keyword__").matched != 0) {
        return false;
    }
    // 按标题前缀暴力对照：用每个标题的前 2 个字节（UTF-8 下恰为 1 个汉字）做前缀。
    std::unordered_set<std::string> prefixes;
    for (const proj::Record& rec : records) {
        const size_t len = std::min<size_t>(2, rec.title.size());
        prefixes.insert(rec.title.substr(0, len));
    }
    for (const std::string& prefix : prefixes) {
        const proj::RetrievalResult r = ret.SearchByTitlePrefix(prefix);
        std::vector<int> expected;
        for (const proj::Record& rec : records) {
            if (StartsWithText(rec.title, prefix)) {
                expected.push_back(rec.id);
            }
        }
        std::sort(expected.begin(), expected.end());
        if (IdsOf(r.records) != expected || r.matched != expected.size()) {
            return false;
        }
    }
    // 热门 TopK：与排序后的列表前缀一致。
    std::vector<proj::Record> sorted = records;
    std::stable_sort(sorted.begin(), sorted.end(), [](const proj::Record& a, const proj::Record& b) {
        if (a.heat != b.heat) {
            return a.heat > b.heat;
        }
        return a.id < b.id;
    });
    const size_t k = std::min<size_t>(5, sorted.size());
    const proj::RetrievalResult top = ret.TopK(static_cast<int>(k));
    if (top.records.size() != k) {
        return false;
    }
    for (size_t i = 0; i < k; ++i) {
        if (top.records[i].id != sorted[i].id) {
            return false;
        }
    }
    // AVL 节点数 = 记录数；Trie 节点数 >= 1 且 >= 记录数。
    const proj::RetrievalStats stats = ret.Stats();
    if (stats.id_tree_nodes != static_cast<int>(records.size()) ||
        stats.title_trie_nodes < 1) {
        return false;
    }
    return true;
}

proj::Record MakeRecord(int id, const std::string& title, const std::string& category,
                        std::vector<std::string> keywords, int heat)
{
    proj::Record rec;
    rec.id = id;
    rec.title = title;
    rec.category = category;
    rec.keywords = std::move(keywords);
    rec.heat = heat;
    return rec;
}

void TestStoreMutation()
{
    std::cout << "\n== 数据仓库增删改 & 非法输入 ==\n";

    proj::DataStore store;
    Check(store.Load("data/records.csv"), "加载样例数据");
    const size_t base_count = store.Count();

    // 正常新增。
    const proj::Record added = MakeRecord(2001, "算法可视化演示", "课程资料", {"算法", "演示"}, 88);
    Check(store.Add(added) && store.Count() == base_count + 1 && store.ContainsId(2001) &&
              store.FindById(2001) != nullptr && store.FindById(2001)->title == "算法可视化演示",
          "DataStore::Add 成功，Count+1、可按 ID 找到");

    // 重复 ID 拒绝。
    const proj::Record duplicate = MakeRecord(2001, "重复 ID", "课程资料", {"测试"}, 50);
    Check(!store.Add(duplicate) && store.Count() == base_count + 1 &&
              store.LastError().find("已存在") != std::string::npos,
          "DataStore::Add 重复 ID 拒绝，带提示、记录数不变");

    // 非法输入（空标题 / 负热度 / 含竖线 / 空关键词 / 非正 ID）。
    const proj::Record empty_title = MakeRecord(3001, "", "课程资料", {"a"}, 10);
    Check(!store.Add(empty_title) && store.LastError().find("标题") != std::string::npos,
          "非法输入：空标题被拒绝");
    const proj::Record negative_heat = MakeRecord(3002, "负热度", "课程资料", {"a"}, -1);
    Check(!store.Add(negative_heat) && store.LastError().find("热度") != std::string::npos,
          "非法输入：负热度被拒绝");
    const proj::Record pipe_title = MakeRecord(3003, "带|竖线", "课程资料", {"a"}, 10);
    Check(!store.Add(pipe_title) && store.LastError().find("竖线") != std::string::npos,
          "非法输入：标题含 | 被拒绝");
    const proj::Record bad_keyword = MakeRecord(3004, "坏关键词", "课程资料", {"a;b"}, 10);
    Check(!store.Add(bad_keyword) && store.LastError().find("关键词") != std::string::npos,
          "非法输入：关键词含 ; 被拒绝");
    const proj::Record zero_id = MakeRecord(0, "零 ID", "课程资料", {"a"}, 10);
    Check(!store.Add(zero_id) && store.LastError().find("ID") != std::string::npos,
          "非法输入：ID 为 0 被拒绝");

    // 修改：不存在 / 重复 ID / 正常。
    const proj::Record modified = MakeRecord(2001, "算法可视化演示（修订版）", "竞赛通知", {"算法", "演示", "新词"}, 40);
    Check(!store.Update(8888, modified) && store.LastError().find("不存在") != std::string::npos,
          "Update 不存在的旧 ID 被拒绝");
    const proj::Record conflict = MakeRecord(1001, "冲突 ID", "课程资料", {"a"}, 10);
    Check(!store.Update(2001, conflict) && store.LastError().find("已存在") != std::string::npos,
          "Update 新 ID 与其他记录冲突被拒绝");
    proj::Record replaced;
    Check(store.Update(2001, modified, &replaced) &&
              store.FindById(2001)->title == "算法可视化演示（修订版）" &&
              store.FindById(2001)->category == "竞赛通知" && store.FindById(2001)->heat == 40 &&
              store.Count() == base_count + 1 && replaced.title == "算法可视化演示",
          "Update 成功替换记录，Count 不变，replaced 输出旧记录");

    // 删除：正常 / 不存在。
    Check(store.Remove(2001) && !store.ContainsId(2001) && store.Count() == base_count,
          "Remove 成功，记录消失、Count 恢复");
    Check(!store.Remove(2001) && store.LastError().find("不存在") != std::string::npos,
          "Remove 不存在 ID 被拒绝");
}

void TestRetrievalSync()
{
    std::cout << "\n== 索引动态同步（Add / Update / Remove） ==\n";

    proj::DataStore store;
    store.Load("data/records.csv");
    proj::Retrieval ret(store.All());
    const size_t base_count = ret.Count();

    // ---- 新增 ----
    std::string error;
    const proj::Record added =
        MakeRecord(2001, "算法可视化演示", "课程资料", {"算法", "演示", "Trie"}, 88);
    Check(ret.AddRecord(store, added, error) && ret.Count() == base_count + 1 &&
              store.ContainsId(2001),
          "AddRecord 成功：DataStore 与 Retrieval 同步 +1");
    Check(ret.SearchById(2001).found && ret.SearchById(2001).comparisons > 0,
          "新增后 ID 2001 经 AVL 树命中");
    const proj::RetrievalResult new_prefix = ret.SearchByTitlePrefix("算法");
    Check(new_prefix.matched == 2, "新增后前缀 \"算法\" 命中 2 条（1008 + 2001）");
    Check(ret.SearchByKeyword("演示").matched == 1 && ret.SearchByKeyword("Trie").matched == 2,
          "新增后关键词 \"演示\"/\"Trie\" 倒排已更新");
    Check(ret.FilterByCategory("课程资料").matched == 11,
          "新增后分类 \"课程资料\" 倒排已更新（10 -> 11）");
    // 2001 热度 88，与 1003 同热度，按 ID 升序排在 1003 之后（第 6 位）。
    const proj::RetrievalResult top6 = ret.TopK(6);
    Check(ret.TopK(1).records[0].id == 1001 && top6.records.size() == 6 &&
              top6.records[4].id == 1003 && top6.records[5].id == 2001,
          "新增后热门榜有序（2001 热度 88 排第 6，同热度按 ID 升序）");
    Check(IndexesMatchRecords(ret), "新增后所有索引与记录集合一致");

    // 新增重复 ID。
    Check(!ret.AddRecord(store, added, error) && error.find("已存在") != std::string::npos &&
              ret.Count() == base_count + 1,
          "AddRecord 重复 ID 拒绝：索引与数据都不变");

    // ---- 修改：改标题、关键词、分类、热度（同 ID） ----
    // 新标题故意不再以「算法」开头，用来验证旧标题确实从 Trie 里移除。
    const proj::Record modified =
        MakeRecord(2001, "可视化演示修订版", "竞赛通知", {"演示"}, 40);
    Check(ret.UpdateRecord(store, 2001, modified, error) && store.FindById(2001)->heat == 40,
          "UpdateRecord 成功（同 ID 改标题/关键词/分类/热度）");
    Check(ret.SearchById(2001).found && ret.SearchById(2001).records[0].title == "可视化演示修订版",
          "修改后 ID 2001 可取到新标题");
    Check(ret.SearchByTitlePrefix("算法").matched == 1 &&
              ret.SearchByTitlePrefix("算法").records[0].id == 1008 &&
              ret.SearchByTitlePrefix("可视化").matched == 1 &&
              ret.SearchByTitlePrefix("可视化").records[0].id == 2001,
          "修改后旧标题从 Trie 移除、新标题可前缀检索（前缀 \"算法\" 只剩 1008）");
    Check(ret.SearchByKeyword("Trie").matched == 1 && ret.SearchByKeyword("演示").matched == 1 &&
              ret.SearchByKeyword("算法").matched == 2,
          "修改后旧关键词从倒排移除（\"算法\" 只余 1008/1019），新关键词 \"演示\" 命中 2001");
    Check(ret.FilterByCategory("课程资料").matched == 10 && ret.FilterByCategory("竞赛通知").matched == 4,
          "修改后分类倒排：课程资料 11->10，竞赛通知 3->4");
    Check(ret.TopK(5).matched == 5 && ret.TopK(5).records[4].id != 2001,
          "修改后热度 40 的 2001 不再进入 Top 5");
    Check(IndexesMatchRecords(ret), "修改后所有索引与记录集合一致");
    Check(ret.Stats().records == base_count + 1 &&
              ret.Stats().id_tree_nodes == static_cast<int>(base_count + 1),
          "修改后 Stats 一致");

    // ---- 修改：同时改 ID ----
    const proj::Record reid =
        MakeRecord(2002, "可视化演示修订版", "竞赛通知", {"演示"}, 40);
    Check(ret.UpdateRecord(store, 2001, reid, error) && !store.ContainsId(2001) &&
              store.ContainsId(2002),
          "UpdateRecord 改 ID 成功：旧 ID 消失、新 ID 出现");
    Check(!ret.SearchById(2001).found && ret.SearchById(2002).found &&
              ret.SearchByKeyword("演示").matched == 1 &&
              ret.SearchByKeyword("演示").records[0].id == 2002,
          "改 ID 后旧 ID 查不到、新 ID 与倒排已同步");
    Check(IndexesMatchRecords(ret), "改 ID 后所有索引与记录集合一致");

    // 修改成已存在的 ID 拒绝。
    const proj::Record conflict = MakeRecord(1001, "冲突", "课程资料", {"x"}, 10);
    Check(!ret.UpdateRecord(store, 2002, conflict, error) &&
              ret.SearchById(2002).found && ret.SearchById(1001).records[0].title == "数据结构实验指导",
          "UpdateRecord 新 ID 冲突被拒绝，索引不变");

    // ---- 删除 ----
    Check(ret.RemoveRecord(store, 2002, error) && !store.ContainsId(2002) &&
              ret.Count() == base_count,
          "RemoveRecord 成功：DataStore 与 Retrieval 同步 -1");
    Check(!ret.SearchById(2002).found && ret.SearchByKeyword("演示").matched == 0 &&
              ret.SearchByTitlePrefix("算法可视化").matched == 0,
          "删除后 ID / 关键词 / 标题前缀查询均不见 2002");
    Check(ret.FilterByCategory("竞赛通知").matched == 3 && ret.Stats().records == base_count,
          "删除后分类倒排与统计恢复");
    Check(IndexesMatchRecords(ret), "删除后所有索引与记录集合一致");

    // 删除不存在的 ID。
    Check(!ret.RemoveRecord(store, 2002, error) && error.find("不存在") != std::string::npos &&
              ret.Count() == base_count,
          "RemoveRecord 不存在 ID 被拒绝");

    // 同名标题与重复关键词：多条记录共享同标题时，删其中一条不能把 Trie 里的标题删掉。
    proj::Retrieval dup_ret;
    proj::DataStore dup_store;
    dup_store.Add(MakeRecord(1, "同名标题", "甲", {"共享词", "共享词"}, 10));
    dup_store.Add(MakeRecord(2, "同名标题", "乙", {"共享词"}, 20));
    dup_ret.Build(dup_store.All());
    Check(dup_ret.SearchByTitlePrefix("同名").matched == 2 &&
              dup_ret.SearchByKeyword("共享词").matched == 2,
          "同名标题 / 重复关键词：建索引后均命中 2 条");
    Check(dup_ret.RemoveRecord(dup_store, 1, error) &&
              dup_ret.SearchByTitlePrefix("同名").matched == 1 &&
              dup_ret.SearchByTitlePrefix("同名").records[0].id == 2 &&
              dup_ret.SearchByKeyword("共享词").matched == 1,
          "删掉同名记录之一后，另一条的标题/关键词仍可查到");
    Check(dup_ret.RemoveRecord(dup_store, 2, error) &&
              dup_ret.SearchByTitlePrefix("同名").matched == 0 &&
              dup_ret.SearchByKeyword("共享词").matched == 0 &&
              dup_ret.Stats().title_trie_nodes == 1,
          "删掉最后一条同名记录后，Trie 中该标题被回收（只剩根节点）");
}

void TestStats()
{
    std::cout << "\n== 查询统计 ==\n";

    proj::DataStore store;
    store.Load("data/records.csv");
    proj::Retrieval ret(store.All());
    const proj::RetrievalStats stats = ret.Stats();

    // 与逐条计算对比。
    size_t heat_sum = 0;
    std::unordered_map<std::string, size_t> cat_counts;
    for (const proj::Record& rec : store.All()) {
        heat_sum += static_cast<size_t>(rec.heat);
        cat_counts[rec.category]++;
    }
    Check(stats.records == store.Count(), "Stats.records = 总记录数");
    Check(stats.distinct_keywords == 49, "Stats.distinct_keywords = 49（样例数据关键词种类数）");

    const double expect_avg = static_cast<double>(heat_sum) / static_cast<double>(store.Count());
    Check(stats.average_heat > expect_avg - 1e-9 && stats.average_heat < expect_avg + 1e-9,
          "Stats.average_heat 与逐条求平均一致");

    bool cat_ok = stats.category_counts.size() == cat_counts.size();
    for (const auto& entry : stats.category_counts) {
        const auto it = cat_counts.find(entry.first);
        if (it == cat_counts.end() || it->second != entry.second) {
            cat_ok = false;
        }
    }
    Check(cat_ok, "Stats.category_counts 与逐条统计的分类条数一致");
    bool sorted_cat = true;
    for (size_t i = 1; i < stats.category_counts.size(); ++i) {
        if (stats.category_counts[i - 1].first >= stats.category_counts[i].first) {
            sorted_cat = false;
        }
    }
    Check(sorted_cat, "Stats.category_counts 按分类名升序");

    // 空检测。
    proj::Retrieval empty_ret;
    const proj::RetrievalStats empty_stats = empty_ret.Stats();
    Check(empty_stats.records == 0 && empty_stats.average_heat == 0.0 &&
              empty_stats.category_counts.empty() && empty_stats.id_tree_height == 0 &&
              empty_stats.title_trie_nodes == 1,
          "空数据集 Stats 安全（平均热度 0、分类为空、AVL 高度 0）");
}

// ---------------- 子项目二：静态结构性能测评 ----------------

// 按 (dataset, n, structure) 找静态结构测评行。
const proj::StaticBenchmarkRow* FindStaticRow(const proj::StaticBenchmarkReport& report,
                                              const std::string& dataset, int n,
                                              const std::string& structure)
{
    for (const proj::StaticBenchmarkRow& row : report.rows) {
        if (row.dataset == dataset && row.n == n && row.structure == structure) {
            return &row;
        }
    }
    return nullptr;
}

// 按 (dataset, n, structure) 找动态结构测评行。
const proj::DynamicBenchmarkRow* FindDynamicRow(const std::vector<proj::DynamicBenchmarkRow>& rows,
                                               const std::string& dataset, int n,
                                               const std::string& structure)
{
    for (const proj::DynamicBenchmarkRow& row : rows) {
        if (row.dataset == dataset && row.n == n && row.structure == structure) {
            return &row;
        }
    }
    return nullptr;
}

// 按 dataset 找第一个规模为 n 的 Trie 测评行。
const proj::TrieBenchmarkRow* FindTrieRow(const std::vector<proj::TrieBenchmarkRow>& rows,
                                         const std::string& dataset, int n)
{
    for (const proj::TrieBenchmarkRow& row : rows) {
        if (row.dataset == dataset && row.words == n) {
            return &row;
        }
    }
    return nullptr;
}

void TestBenchmark()
{
    std::cout << "\n== 子项目二：静态结构测评 ==\n";

    proj::BenchmarkConfig config;
    config.sizes = {100, 1000};
    config.sorted_sizes = {100, 1000};
    config.success_queries = 100;
    config.fail_queries = 100;
    config.seed = 20261225u;

    proj::Benchmark benchmark(config);
    const proj::StaticBenchmarkReport report = benchmark.RunStaticBenchmark();

    // 3 类数据集 × 2 个规模 × 4 个结构 = 24 行。
    Check(report.rows.size() == 24, "测评结果共 24 行（3 数据集 × 2 规模 × 4 结构）");

    bool all_ok = true;
    for (const proj::StaticBenchmarkRow& row : report.rows) {
        all_ok = all_ok && row.queries_ok;
    }
    Check(all_ok, "所有结构成功查询全部命中、失败查询全部未命中");

    // 比较次数量级检查（随机数据集，n=100 / 1000）。
    const auto* seq100 = FindStaticRow(report, "random", 100, "sequential");
    const auto* bin100 = FindStaticRow(report, "random", 100, "binary_search");
    const auto* idx100 = FindStaticRow(report, "random", 100, "indexed_sequential");
    Check(seq100 != nullptr && bin100 != nullptr && idx100 != nullptr,
          "三类结构行都能找到");
    if (seq100 != nullptr && bin100 != nullptr && idx100 != nullptr) {
        // 顺序查找 n=100：成功约 50，失败 100；二分约 6-7；索引顺序表块 10，约 10-20。
        Check(seq100->avg_comparisons_success > 40 && seq100->avg_comparisons_success < 60 &&
                  seq100->avg_comparisons_fail == 100.0,
              "顺序查找 n=100：成功 ASL 约 50、失败 ASL = 100");
        Check(bin100->avg_comparisons_success < 8 && bin100->avg_comparisons_fail < 8,
              "二分查找 n=100：成功 / 失败 ASL 均为 O(log n)（< 8）");
        Check(idx100->block_size == 10 && idx100->avg_comparisons_success < 20,
              "索引顺序表 n=100：块大小 10，成功 ASL 为 √n 量级");
    }

    const auto* seq1000 = FindStaticRow(report, "random", 1000, "sequential");
    const auto* bin1000 = FindStaticRow(report, "random", 1000, "binary_search");
    Check(seq1000 != nullptr && bin1000 != nullptr &&
              seq1000->avg_comparisons_success > 450 &&
              seq1000->avg_comparisons_success < 550 &&
              bin1000->avg_comparisons_success < 12,
          "n 扩大 10 倍：顺序查找 ASL 线性放大（约 500），二分仅对数增长（< 12）");

    // 大量重复关键字：成功查询多在重复值附近，ASL 明显低于随机数据集同规模。
    const auto* dup1000 = FindStaticRow(report, "duplicates", 1000, "sequential");
    Check(dup1000 != nullptr && dup1000->avg_comparisons_success < 200,
          "重复关键字数据集：成功 ASL 明显低于随机数据集（命中概率被重复提高）");

    // 近乎有序：二分 ASL 仍是 O(log n)。
    const auto* near1000 = FindStaticRow(report, "nearly_sorted", 1000, "binary_search");
    Check(near1000 != nullptr && near1000->avg_comparisons_success < 12,
          "近乎有序数据集：二分 ASL 仍为 O(log n)");

    // 可复现：同种子跑两次，比较次数必须完全一致。
    const proj::StaticBenchmarkReport report2 = proj::Benchmark(config).RunStaticBenchmark();
    bool reproducible = report2.rows.size() == report.rows.size();
    for (size_t i = 0; reproducible && i < report.rows.size(); ++i) {
        reproducible = report.rows[i].dataset == report2.rows[i].dataset &&
                       report.rows[i].n == report2.rows[i].n &&
                       report.rows[i].structure == report2.rows[i].structure &&
                       report.rows[i].avg_comparisons_success ==
                           report2.rows[i].avg_comparisons_success &&
                       report.rows[i].avg_comparisons_fail == report2.rows[i].avg_comparisons_fail;
    }
    Check(reproducible, "固定随机种子：两次测评的比较次数完全一致（可复现）");
}

void TestDynamicBenchmark()
{
    std::cout << "\n== 子项目二：动态结构（BST / AVL）测评 ==\n";

    proj::BenchmarkConfig config;
    config.sizes = {100, 1000};
    config.sorted_sizes = {100, 1000, 4000};
    config.trie_sizes = {200};
    config.success_queries = 100;
    config.fail_queries = 100;
    config.dynamic_batch_ops = 50;
    config.trie_queries = 100;
    config.seed = 20261225u;

    proj::Benchmark benchmark(config);
    const proj::FullBenchmarkReport report = benchmark.RunFullBenchmark();

    // 静态部分：3 数据集 × 2 规模 × 4 结构 = 24 行（静态结构不设有序数据规模上限）。
    Check(report.static_report.rows.size() == 24,
          "完整报告内静态部分 24 行（3 数据集 × 2 规模 × 4 结构）");
    // 动态部分：同样的 7 个 (dataset, n) × {bst, avl} = 14 行。
    Check(report.dynamic_rows.size() == 14, "动态部分共 14 行（7 组数据集规模 × 2 结构）");
    Check(report.trie_rows.size() == 2, "Trie 部分共 2 行（prefixed_words 与 random_words 对照）");

    bool all_ok = true;
    for (const proj::StaticBenchmarkRow& row : report.static_report.rows) {
        all_ok = all_ok && row.queries_ok;
    }
    for (const proj::DynamicBenchmarkRow& row : report.dynamic_rows) {
        all_ok = all_ok && row.queries_ok;
    }
    for (const proj::TrieBenchmarkRow& row : report.trie_rows) {
        all_ok = all_ok && row.queries_ok;
    }
    Check(all_ok, "完整报告中所有行的 queries_ok 都为 true");

    // ---- 随机数据集：BST 与 AVL 的树高都是对数级，AVL 旋转 > 0、BST 旋转 = 0 ----
    const auto* bst_rand100 = FindDynamicRow(report.dynamic_rows, "random", 100, "bst");
    const auto* avl_rand100 = FindDynamicRow(report.dynamic_rows, "random", 100, "avl");
    Check(bst_rand100 != nullptr && avl_rand100 != nullptr, "随机数据集 BST / AVL 行都能找到");
    if (bst_rand100 != nullptr && avl_rand100 != nullptr) {
        Check(bst_rand100->nodes == 100 && avl_rand100->nodes == 100,
              "random n=100：BST / AVL 节点数 = 100（key 互异）");
        Check(bst_rand100->rotations == 0, "BST 没有旋转（旋转次数恒为 0）");
        Check(avl_rand100->rotations > 0, "AVL 建树过程中发生旋转（旋转次数 > 0）");
        Check(bst_rand100->height >= 5 && bst_rand100->height <= 100,
              "random n=100：BST 树高在 5..100 之间");
        Check(avl_rand100->height >= 6 && avl_rand100->height <= 10,
              "random n=100：AVL 树高不超过 AVL 理论上界（≤10）");
        Check(avl_rand100->avg_comparisons_success < 12 &&
                  avl_rand100->avg_comparisons_fail < 12,
              "random n=100：AVL 成功 / 失败查找 ASL 都是 O(log n)");
        Check(bst_rand100->insert_ops == 50 && bst_rand100->delete_ops == 50 &&
                  avl_rand100->insert_ops == 50 && avl_rand100->delete_ops == 50,
              "批量插入 / 删除的操作数固定为 dynamic_batch_ops");
        Check(bst_rand100->avg_comparisons_success > 0 &&
                  bst_rand100->avg_time_success_us >= 0 && avl_rand100->build_ms >= 0,
              "比较次数与耗时字段已填充（非负）");
    }

    // 规模扩大：AVL 树高按 log 增长（100 → 1000 只涨约 3）；节点数等于 n。
    const auto* avl_rand1000 = FindDynamicRow(report.dynamic_rows, "random", 1000, "avl");
    Check(avl_rand1000 != nullptr && avl_rand1000->nodes == 1000 &&
              avl_rand1000->height >= 10 && avl_rand1000->height <= 14,
          "random n=1000：AVL 节点 1000、树高 10..14（约 1.44·log2(n+2) 以内）");
    if (avl_rand100 != nullptr && avl_rand1000 != nullptr) {
        Check(avl_rand1000->height - avl_rand100->height <= 4 &&
                  avl_rand1000->rotations > avl_rand100->rotations,
              "n 扩大 10 倍：AVL 树高仅小幅增长，旋转次数随规模增长");
    }

    // ---- 近乎有序：BST 退化成近似单链，AVL 保持对数高度 ----
    const auto* bst_near1000 = FindDynamicRow(report.dynamic_rows, "nearly_sorted", 1000, "bst");
    const auto* avl_near1000 = FindDynamicRow(report.dynamic_rows, "nearly_sorted", 1000, "avl");
    Check(bst_near1000 != nullptr && avl_near1000 != nullptr,
          "nearly_sorted n=1000：BST / AVL 行都能找到");
    if (bst_near1000 != nullptr && avl_near1000 != nullptr) {
        Check(bst_near1000->height >= 900,
              "nearly_sorted n=1000：BST 高度 ≥ 900（退化成近似单链）");
        Check(avl_near1000->height <= 14,
              "nearly_sorted n=1000：AVL 高度仍为对数级（≤14）");
        Check(avl_near1000->avg_comparisons_success <= 12 &&
                  bst_near1000->avg_comparisons_success > 400,
              "nearly_sorted n=1000：BST 查找 ASL 退化到 O(n)，AVL 仍是 O(log n)");
        Check(avl_near1000->rotations > avl_near1000->height,
              "nearly_sorted n=1000：AVL 靠大量旋转维持平衡");
    }
    // n 从 1000 到 4000：BST 高度大约是 4 倍（4 倍线性），AVL 几乎不变。
    const auto* bst_near4000 = FindDynamicRow(report.dynamic_rows, "nearly_sorted", 4000, "bst");
    const auto* avl_near4000 = FindDynamicRow(report.dynamic_rows, "nearly_sorted", 4000, "avl");
    Check(bst_near4000 != nullptr && avl_near4000 != nullptr &&
              bst_near4000->height >= 3500 && avl_near4000->height <= 16,
          "nearly_sorted n=4000：BST 高度线性增长到 ≥3500，AVL 高度仍 ≤16");

    // ---- 重复关键字：重复 key 不入树，节点数 = 不同 key 个数（n/20） ----
    const auto* bst_dup1000 = FindDynamicRow(report.dynamic_rows, "duplicates", 1000, "bst");
    const auto* avl_dup1000 = FindDynamicRow(report.dynamic_rows, "duplicates", 1000, "avl");
    Check(bst_dup1000 != nullptr && avl_dup1000 != nullptr &&
              bst_dup1000->nodes == 50 && avl_dup1000->nodes == 50,
          "duplicates n=1000：节点数 = 50（n/20 个不同 key，重复不入树）");
    Check(bst_dup1000 != nullptr && bst_dup1000->height <= 50 &&
              avl_dup1000 != nullptr && avl_dup1000->height <= 8,
          "duplicates n=1000：BST / AVL 树高都不超过节点数，AVL 仍平衡");

    // ---- 可复现：同种子再跑一次，确定性字段完全一致 ----
    const proj::FullBenchmarkReport again = proj::Benchmark(config).RunFullBenchmark();
    bool reproducible = again.dynamic_rows.size() == report.dynamic_rows.size();
    for (size_t i = 0; reproducible && i < report.dynamic_rows.size(); ++i) {
        const proj::DynamicBenchmarkRow& a = report.dynamic_rows[i];
        const proj::DynamicBenchmarkRow& b = again.dynamic_rows[i];
        reproducible = a.dataset == b.dataset && a.n == b.n && a.structure == b.structure &&
                       a.height == b.height && a.nodes == b.nodes && a.rotations == b.rotations &&
                       a.avg_comparisons_success == b.avg_comparisons_success &&
                       a.avg_comparisons_fail == b.avg_comparisons_fail &&
                       a.insert_ops == b.insert_ops && a.delete_ops == b.delete_ops;
    }
    Check(reproducible, "固定随机种子：动态结构两次测评的树高 / 节点数 / 旋转 / 比较次数一致");
}

void TestTrieBenchmark()
{
    std::cout << "\n== 子项目二：Trie 字符串测评 ==\n";

    proj::BenchmarkConfig config;
    config.sizes = {100};
    config.sorted_sizes = {100};
    config.trie_sizes = {200, 500};
    config.success_queries = 20;
    config.fail_queries = 20;
    config.dynamic_batch_ops = 10;
    config.trie_queries = 100;
    config.seed = 20261225u;

    proj::Benchmark benchmark(config);
    const proj::FullBenchmarkReport report = benchmark.RunFullBenchmark();

    Check(report.trie_rows.size() == 4, "Trie 部分共 4 行（2 个词数 × 2 种数据集）");
    const auto* prefixed200 = FindTrieRow(report.trie_rows, "prefixed_words", 200);
    const auto* random200 = FindTrieRow(report.trie_rows, "random_words", 200);
    Check(prefixed200 != nullptr && random200 != nullptr, "prefixed_words / random_words 行都能找到");
    if (prefixed200 != nullptr && random200 != nullptr) {
        Check(prefixed200->height == 5 && prefixed200->words == 200,
              "prefixed_words：词长固定为 5，树高 = 5");
        Check(prefixed200->total_chars == 200 * 5, "prefixed_words：总字符数 = 词数 × 5");
        Check(prefixed200->nodes > 1 && prefixed200->nodes < prefixed200->total_chars,
              "prefixed_words：节点数介于 1 与总字符数之间（公共前缀被共享）");
        Check(prefixed200->prefix_sharing > 0.3 && prefixed200->prefix_sharing < 1.0,
              "prefixed_words：前缀共享率明显 > 0（音节前缀共享）");
        Check(random200->height >= 8 && random200->height <= 12,
              "random_words：树高 8..12（最长随机词的长度）");
        Check(random200->prefix_sharing < prefixed200->prefix_sharing,
              "random_words 的前缀共享率明显低于 prefixed_words（对照组）");
        Check(prefixed200->queries_ok && random200->queries_ok,
              "Trie 精确查找 / 前缀查找 / 校验全部符合预期");
        Check(prefixed200->exact_queries == 100 && prefixed200->prefix_queries == 50,
              "精确查找样本 100 个、前缀查找样本 50 个（与配置一致）");
        Check(prefixed200->avg_prefix_matches >= 1.0,
              "前缀查找至少命中源词本身（平均命中词数 ≥ 1）");
    }

    // 词数扩大：节点数 / 总字符数按比例增长，前缀共享率保持稳定。
    const auto* prefixed500 = FindTrieRow(report.trie_rows, "prefixed_words", 500);
    Check(prefixed500 != nullptr && prefixed500->total_chars == 500 * 5 &&
              prefixed500->nodes > 0 && prefixed500->prefix_sharing > 0.3,
          "prefixed_words n=500：词数 / 总字符数 / 共享率保持一致");

    // 同一份报告两次运行：节点数 / 树高 / 前缀共享率 / 查询样本数完全一致。
    const proj::FullBenchmarkReport again = proj::Benchmark(config).RunFullBenchmark();
    bool reproducible = again.trie_rows.size() == report.trie_rows.size();
    for (size_t i = 0; reproducible && i < report.trie_rows.size(); ++i) {
        const proj::TrieBenchmarkRow& a = report.trie_rows[i];
        const proj::TrieBenchmarkRow& b = again.trie_rows[i];
        reproducible = a.dataset == b.dataset && a.words == b.words && a.nodes == b.nodes &&
                       a.height == b.height && a.total_chars == b.total_chars &&
                       a.prefix_sharing == b.prefix_sharing &&
                       a.exact_queries == b.exact_queries && a.prefix_queries == b.prefix_queries &&
                       a.avg_prefix_matches == b.avg_prefix_matches;
    }
    Check(reproducible, "固定随机种子：Trie 两次测评的节点数 / 树高 / 共享率一致");
}

void TestBenchmarkReport()
{
    std::cout << "\n== 子项目二：完整报告渲染与写文件 ==\n";

    proj::BenchmarkConfig config;
    config.sizes = {100};
    config.sorted_sizes = {100};
    config.trie_sizes = {120};
    config.success_queries = 30;
    config.fail_queries = 30;
    config.dynamic_batch_ops = 10;
    config.trie_queries = 40;
    config.seed = 20261225u;

    proj::Benchmark benchmark(config);
    const proj::FullBenchmarkReport report = benchmark.RunFullBenchmark();

    // ---- CSV：统一表头 + kind 区分三类行，每行 24 列 ----
    const std::string csv = proj::FullBenchmarkCsv(report);
    Check(csv.find("kind,dataset,n,structure,block_size,build_ms,avg_comparisons_success,") == 0 &&
              csv.find("height,nodes,rotations,") != std::string::npos &&
              csv.find("words,total_chars,prefix_sharing,") != std::string::npos &&
              csv.find("exact_search_us,prefix_search_us,avg_prefix_matches,queries_ok") !=
                  std::string::npos,
          "CSV 统一表头包含静态 / 动态 / Trie 三类列");

    // 每行分割出的单元格数必须等于表头列数（24）。
    const auto count_columns = [](const std::string& line) {
        size_t commas = 0;
        for (char ch : line) {
            if (ch == ',') {
                ++commas;
            }
        }
        return commas + 1;
    };
    std::istringstream csv_in(csv);
    std::string line;
    size_t column_count = 0;
    bool csv_columns_ok = true;
    while (std::getline(csv_in, line)) {
        const size_t cols = count_columns(line);
        if (column_count == 0) {
            column_count = cols;
        }
        csv_columns_ok = csv_columns_ok && cols == column_count;
    }
    Check(csv_columns_ok && column_count == 24, "CSV 每行都有 24 列（含表头）");

    Check(csv.find("\nstatic,random,100,sequential,0,") != std::string::npos &&
              csv.find("\ndynamic,random,100,bst,") != std::string::npos &&
              csv.find("\ndynamic,random,100,avl,") != std::string::npos &&
              csv.find("\ntrie,prefixed_words,120,trie,") != std::string::npos &&
              csv.find("\ntrie,random_words,120,trie,") != std::string::npos,
          "CSV 含 static / dynamic(bst, avl) / trie 三类行");

    // ---- Markdown：三部分标题、三张表、测评耗时、读表提示 ----
    const std::string md = proj::FullBenchmarkMarkdown(report);
    Check(md.find("# 查找结构性能测评报告") != std::string::npos &&
              md.find("## 一、静态查找结构") != std::string::npos &&
              md.find("## 二、动态查找结构（BST / AVL）") != std::string::npos &&
              md.find("## 三、字符串结构（Trie）") != std::string::npos &&
              md.find("## 测评耗时") != std::string::npos &&
              md.find("## 读表提示") != std::string::npos,
          "Markdown 含报告标题与四大章节");
    Check(md.find("| 100 | 顺序查找 | - |") != std::string::npos &&
              md.find("| 100 | bst |") != std::string::npos &&
              md.find("| 100 | avl |") != std::string::npos &&
              md.find("| prefixed_words | 120 |") != std::string::npos &&
              md.find("| random_words | 120 |") != std::string::npos,
          "Markdown 三张表都含关键数据行");
    Check(md.find("前缀共享率") != std::string::npos && md.find("旋转次数") != std::string::npos &&
              md.find("近似单链") != std::string::npos,
          "Markdown 读表提示解释旋转、前缀共享率与 BST 退化");

    // ---- 写文件 ----
    std::string error;
    const std::string dir = "build/test_result";
    Check(benchmark.WriteReport(report, dir, error) && error.empty(),
          "WriteReport 写入 build/test_result（自动建目录）");
    {
        std::ifstream csv_file(dir + "/benchmark.csv");
        std::ifstream md_file(dir + "/benchmark.md");
        std::string first_line;
        std::getline(csv_file, first_line);
        Check(csv_file.good() && md_file.good() && first_line ==
                  "kind,dataset,n,structure,block_size,build_ms,avg_comparisons_success,"
                  "avg_comparisons_fail,avg_time_success_us,avg_time_fail_us,height,nodes,"
                  "rotations,insert_ops,insert_ms,delete_ops,delete_ms,words,total_chars,"
                  "prefix_sharing,exact_search_us,prefix_search_us,avg_prefix_matches,queries_ok",
              "benchmark.csv 与 benchmark.md 均已生成且 CSV 表头完整");
    }
    const bool bad = benchmark.WriteReport(report, "build/test_result/benchmark.csv/sub", error);
    Check(!bad && !error.empty(), "非法输出路径返回失败并给出原因");
}

}  // namespace

int main()
{
    TestRecordAndStore();
    TestSequential();
    TestOrdered();
    TestIndexed();
    CompareComparisons();
    TestBSTAVLBasic();
    TestTreeDeletion();
    TestTrie();
    TestRetrieval();
    TestStoreMutation();
    TestRetrievalSync();
    TestStats();
    TestBenchmark();
    TestDynamicBenchmark();
    TestTrieBenchmark();
    TestBenchmarkReport();

    std::cout << '\n';
    if (g_failed == 0) {
        std::cout << "ALL PASS (" << g_total << " checks)\n";
        return 0;
    }
    std::cout << g_failed << " of " << g_total << " checks FAILED\n";
    return 1;
}
