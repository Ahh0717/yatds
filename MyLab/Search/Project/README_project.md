# 查找算法综合项目 —— 设计文档

> 对应题面：`src/Search/Project/README.md`。本文说明目录结构、数据结构设计、功能清单、
> 结构选型理由、编译运行与测试方法、性能测评的数据和结论，以及两个子项目之间的对应关系。
> 除特别注明外，所有数值均为程序实跑结果（`make bench`，机器与环境不同耗时会有波动；
> 比较次数、树高、节点数、旋转次数、前缀共享率是确定的）。

---

## 1. 目录结构

```text
MyLab/Search/Project/
├── Makefile                     构建 / 自测 / 测评目标
├── README_project.md            本文档
├── data/
│   └── records.csv              样例数据（26 条，竖线分隔，UTF-8）
├── code/
│   ├── static/                  三个复用的静态查找结构（只读，不改接口与实现）
│   │   ├── sequential/          search.h / search.cpp        顺序查找、哨兵顺序查找
│   │   ├── ordered/             ordered_search.h / .cpp     二分、插值、斐波那契查找
│   │   └── indexed/             indexed_sequential_search.h / .cpp   索引顺序表
│   ├── dynamic/                 动态结构（项目副本，实现了 .cpp 并追加只读统计接口）
│   │   ├── bst_avl.h / .cpp     BinarySearchTree、AVLTree
│   │   └── trie.h / .cpp        Trie
│   ├── record.h / .cpp          Record 结构体与 ValidateRecord 校验
│   ├── data_store.h / .cpp      DataStore：加载、保存、增删改、按 ID 查询
│   ├── retrieval.h / .cpp       子项目一：四种索引 + 查询 + 索引同步 + 统计
│   ├── benchmark.h / .cpp       子项目二：数据集生成、测评、CSV / Markdown 报告
│   ├── main.cpp                 统一菜单入口 + --dump-system / --benchmark
│   └── test.cpp                 C++ 自测程序（263 项检查）
├── result/
│   ├── benchmark.csv            测评明细（统一表头，kind 列区分 static/dynamic/trie，24 列）
│   └── benchmark.md             可读测评报告（三张表 + 读表提示）
└── build/                       编译产物（make 生成，make clean 删除）
```

生成后 `build/` 下会有 `search_project`（或 `search_project.exe`）与 `test`（或 `test.exe`）。
所有源文件不含绝对路径，数据 / 结果路径都相对项目根目录。

## 2. 数据结构设计

### 2.1 资料记录 `Record` 与数据文件

`code/record.h`：

```cpp
struct Record {
    int id = 0;
    std::string title;
    std::string category;
    std::vector<std::string> keywords;
    int heat = 0;
};
bool ValidateRecord(const Record& record, std::string& error);
```

条目存放在 `data/records.csv`，**竖线分隔**，第一行固定表头
`id|title|category|keywords|heat`，之后每行一条记录，关键词内部用分号 `;` 分隔：

```text
id|title|category|keywords|heat
1001|数据结构实验指导|课程资料|数据结构;实验;C++|95
1002|图书馆借阅规则|校园公告|图书馆;借阅|60
1003|查找算法复习提纲|课程资料|查找;Trie;AVL|88
```

为什么用竖线而不是逗号：中文标题里可能出现半角 / 全角逗号，竖线基本不会出现，
这样标题里可以放心写逗号，不用给字段加「不含逗号」的约束。

`ValidateRecord` 的规则（与 `DataStore::Add` / `Update` 共用，失败返回带中文提示）：

| 规则 | 错误信息 |
| --- | --- |
| `id > 0` | `ID 必须是正整数` |
| 标题非空、不含 `\|` 或换行 | `标题不能为空` / `标题不能包含竖线 '|' 或换行符` |
| 分类非空、不含 `\|` 或换行 | `分类不能为空` / `分类不能包含竖线 '|' 或换行符` |
| `heat >= 0` | `热度不能为负数` |
| 关键词非空、不含 `\|` `;` 或换行 | `关键词不能为空` / `关键词不能包含 '|'、';' 或换行符` |

样例数据 26 条：6 个分类（课程资料 10、校园公告 5、竞赛通知 3、社团活动 3、学术讲座 3、
图书资源 2），49 个不同关键词，平均热度约 74.81，包含题面给出的 1001 / 1002 / 1003 三条。

### 2.2 数据仓库 `DataStore`

`code/data_store.h` 维护 `std::vector<Record> records_`，`Load` / `Save` 用二进制流读写：

| 方法 | 说明 | 失败提示（`LastError()`） |
| --- | --- | --- |
| `Load(path)` | 读入并整体替换；逐行校验表头、字段数、整数格式、ID 唯一 | `无法打开数据文件: ...`、`第 N 行表头不正确，应为 ...`、`第 N 行: ...`、`数据文件为空: ...` |
| `Save(path)` | 写回 `id\|title\|category\|keywords\|heat` 与每条记录，统一 `\n` 行尾 | `无法写入数据文件: ...`、`写入数据文件失败: ...` |
| `Add(record)` | 校验后追加；ID 不允许与已有记录重复 | `新增失败: ...` / `新增失败: ID X 已存在` |
| `Update(old_id, record, replaced)` | 整体替换；ID 可以与旧 ID 不同但不能与别的记录冲突；可选输出旧记录 | `修改失败: ...` / `不存在 ID 为 X 的记录` / `ID X 已存在` |
| `Remove(id)` | 删除一条 | `删除失败: 不存在 ID 为 X 的记录` |
| `All()` / `Count()` / `FindById(id)` / `ContainsId(id)` | 只读访问 | — |

要点：

- **Load 容错**：兼容 UTF-8 BOM、CRLF 换行、空行、字段两侧空白，字段按 `|` 切分后
  `Trim`；关键词按 `;` 切分并丢弃空段；错误信息带行号，失败时**不覆盖**已加载的数据。
- **Load → Save 往返**：Save 统一写 `\n` 与分号拼接关键词，样例文件经 Load → Save 后与
  原文件**逐字节一致**（自测里有这一项）。
- **Save 失败路径**：路径不可写时返回 false 并给出原因，`last_error_` 声明为 `mutable`，
  以便 `const` 方法记录错误。

### 2.3 子项目一的四种索引 `Retrieval`

`code/retrieval.h` 以 `std::vector<Record> records_` 为记录本体，维护四种索引：

| # | 索引 | 结构 | 查询 |
| --- | --- | --- | --- |
| 1 | 按 ID | `AVLTree id_tree_`（只存 ID 作为关键字）+ `unordered_map<int, size_t> id_position_`（ID → 记录下标） | `SearchById` 精确查找、增删改时动态维护 |
| 2 | 按标题 | `Trie title_trie_` + `unordered_map<string, vector<int>> title_index_`（标题 → ID 列表） | `SearchByTitlePrefix` 前缀查找 |
| 3 | 按关键词 | `unordered_map<string, vector<int>> keyword_index_` | `SearchByKeyword` |
| 4 | 按分类 | `unordered_map<string, vector<int>> category_index_` | `FilterByCategory` |

另外构造期按 `heat` 降序（同热度按 ID 升序）维护一份 `std::vector<int> heat_order_`，
`TopK(k)` 直接取前 k 个 ID，不做关键字比较。

**索引 + 存储两层**：AVL 树里只存 ID，命中后通过 `id_position_` 取记录本体；这样树节点
小、比较的是整数，记录本体只存一份。`title_index_` / 关键词 / 分类倒排里存的也都是 ID
或记录下标，查询结果统一按 ID 升序返回，展示顺序稳定。

**查询结果 `RetrievalResult`** 每次都带上查询条件、所用结构、命中条数、比较次数与命中记录，
前缀查询额外填 `terms`（Trie 枚举出的匹配标题）：

```cpp
struct RetrievalResult {
    std::string condition;           // 如 "ID = 1001"
    std::string structure;           // 本次查询使用的查找结构
    bool found = false;
    size_t matched = 0;
    int comparisons = 0;             // 关键字/字符比较次数（倒排索引记一次哈希定位）
    std::vector<Record> records;
    std::vector<std::string> terms;  // 仅前缀查询填充
};
```

`RetrievalStats Stats()` 返回记录数、不同标题 / 关键词 / 分类数、AVL 树高 / 节点 / 旋转、
Trie 节点 / 高度、平均热度、各分类条数（按分类名升序）。

**动态同步**：`AddRecord` / `RemoveRecord` / `UpdateRecord` 接收 `DataStore&`，先改数据仓库，
成功后再同步四种索引与热门榜；`DataStore` 校验失败时两边都不变。几个容易错的点：

- `UpdateRecord` 改 ID 时先从 AVL 删除旧 ID，再插入新 ID，并更新 `id_position_` 与各倒排里
  的 ID；
- 同一标题可能被多条记录共用，只有 `title_index_` 里该标题的 ID 列表为空时才从 Trie
  删除这个词（否则只删 ID）；
- 同一条记录里重复出现的关键词在倒排中只记一次（`UniqueKeywords` 去重）；
- 倒排索引某关键词 / 分类 ID 列表空了就把这个键删掉，避免残留空桶。

### 2.4 六种查找结构

#### 2.4.1 三个复用的静态结构（`code/static/`，未改动）

它们都用 `std::vector<int>` 存关键字，返回 `SearchResult{found, index, comparisons}`，
命名空间分别是 `yatds::search::sequential` / `ordered` / `indexed`（三个 `SearchResult`
同名不同命名空间，项目代码用 `namespace seq/ord/idx` 别名 + 限定名访问，互不冲突）。

| 文件 | 接口 | 用途 |
| --- | --- | --- |
| `sequential/search.h` | `SequentialSearch`、`SentinelSequentialSearch` | 无序表顺序查找；哨兵版在表尾放 key 省去循环内边界判断 |
| `ordered/ordered_search.h` | `BinarySearch`、`InterpolationSearch`、`FibonacciSearch` | 有序表的二分 / 插值 / 斐波那契查找 |
| `indexed/indexed_sequential_search.h` | `class IndexedSequentialTable`（构造时传 `block_size`，`Search(key)`） | 索引顺序表：块间有序、块内无序，先查块索引再块内顺序查找 |

测评里用到的是其中的顺序查找、哨兵顺序查找、二分查找、索引顺序表四种（插值 / 斐波那契
在自测里验证了正确性，但不在测评表中）。

#### 2.4.2 二叉搜索树 `BinarySearchTree`（`code/dynamic/bst_avl.h/.cpp`）

- 节点 `Node{int key; std::unique_ptr<Node> left, right;}`，`Insert` / `Remove` / `Search` /
  `InOrder`；新增只读统计 `Height()`、`NodeCount()`。
- 重复 key 插入返回 false 不入树；删除分三种情况（叶子、单孩子、双孩子用中序后继顶替）。
- 树高按「空树 0、单节点 1」计，等于查找的最坏比较次数。
- 没有平衡机制，有序数据会退化成单链（第 6 节有实测）。

#### 2.4.3 AVL 树 `AVLTree`（`code/dynamic/bst_avl.h/.cpp`）

- 节点多存 `int height`；`BalanceFactor = 左高 - 右高`，高度更新后对每个节点回溯平衡。
- 四种旋转：LL（右旋）、RR（左旋）、LR、RL；双旋转计 2 次单旋。
- 插入、删除后都回溯平衡；删除双孩子节点用中序后继顶替后再平衡。
- 新增只读统计：`Height()`、`NodeCount()`、`RotationCount()`（自构造以来累计单旋次数，
  插入和删除导致的旋转都计入）。
- 最坏树高约 `1.44·log2(n+2)`，自测对随机增删 400 步的树做了中序有序、节点数、高度上界
  的不变量检查。

#### 2.4.4 Trie（`code/dynamic/trie.h/.cpp`）

- 根节点不代表字符；每个节点 `bool is_word` + `vector<pair<char, unique_ptr<Node>>> children`。
- 接口 `Insert` / `Search` / `StartsWith` / `Remove`，以及自测和检索用到的
  `WordsWithPrefix(prefix)`（枚举以 prefix 开头的全部词）；新增只读统计 `NodeCount()`
  （含根，空 Trie 为 1）、`Height()`（最长词长度，按边数计）。
- 删除只回收不再被共享的尾部节点；公共前缀保留；删除一个词的中间节点不影响共享该前缀
  的兄弟词；空字符串是合法词，落在根节点上。
- 检索系统按标题建 Trie，前缀查询先把标题枚举出来再经 `title_index_` 找记录。

## 3. 功能清单

### 3.1 子项目一：校园资料检索系统（主菜单 1）

| 菜单 | 功能 | 使用结构 | 展示内容 |
| --- | --- | --- | --- |
| 1 | 按 ID 精确查找 | AVL 树 | 条件、结构、命中记录、比较次数 |
| 2 | 按标题前缀查找 | Trie | 条件、Trie 枚举出的匹配标题、命中记录、字符比较次数 |
| 3 | 按关键词查找 | 关键词倒排索引 | 命中列表、哈希定位次数 |
| 4 | 按分类筛选 | 分类倒排索引 | 命中列表、命中条数 |
| 5 | 查看热门资料 Top K | `heat_order_` 有序表 | 按热度降序（同热度 ID 升序）前 k 条 |
| 6 | 新增记录 | DataStore + 四种索引同步 | 新记录 ID、索引条数变化 |
| 7 | 修改记录 | 同上（含改 ID） | 旧记录 → 新记录 |
| 8 | 删除记录 | 同上 | 被删记录 |
| 9 | 查询统计 | `Retrieval::Stats` | 总数、分类条数、关键词种类、平均热度、结构统计 |

非法输入（空标题、负热度、含竖线 / 分号、重复 ID、不存在 ID）都会给出中文提示且不改变
数据与索引。

### 3.2 子项目二：多类查找结构性能横向对比（主菜单 2）

| 菜单 | 功能 |
| --- | --- |
| 1 | 运行完整测评：静态结构（顺序 / 哨兵 / 二分 / 索引顺序）+ BST / AVL + Trie，写出 `result/benchmark.csv` 与 `benchmark.md` |
| 2 | 运行快速测评（n = 100..10000，Trie 2000/5000 词，较少查询样本，小种子） |
| 3 | 查看结果文件路径 |

### 3.3 命令行参数

```text
search_project                         交互菜单，默认读 data/records.csv
search_project <数据文件>              指定数据文件
search_project --dump-system           非交互跑固定查询 + 动态维护演示 + 非法输入演示（自动验收）
search_project --benchmark             非交互跑完整测评并写 result/benchmark.csv/.md
search_project --result-dir <目录>     指定测评结果输出目录（默认 result）
```

`--dump-benchmark` 是 `--benchmark` 的旧名，保留兼容。

### 3.4 `result/` 输出文件

- `benchmark.csv`：静态 + 动态 + Trie 三部分共用一张 **24 列**统一表头，用 `kind` 列
  （`static` / `dynamic` / `trie`）区分，便于用 Excel / Python 透视：

```text
kind,dataset,n,structure,block_size,build_ms,avg_comparisons_success,avg_comparisons_fail,
avg_time_success_us,avg_time_fail_us,height,nodes,rotations,insert_ops,insert_ms,
delete_ops,delete_ms,words,total_chars,prefix_sharing,exact_search_us,prefix_search_us,
avg_prefix_matches,queries_ok
```

- `benchmark.md`：测评设置、数据集说明、三张分节表、测评耗时、读表提示，人可直接读。

## 4. 各结构为什么选在对应场景

| 场景 | 选用结构 | 理由 |
| --- | --- | --- |
| 按 ID 精确查找 | AVL 树 | 关键字互异的整数 ID，需要 O(log n) 查找且随时增删改，AVL 树高稳定在 `1.44·log2(n+2)` 以内，最坏也是对数级；BST 在有序输入下会退化（实测 n=10000 近乎有序时树高 9805、查找 ASL 5015.47），所以不选 |
| 按标题前缀查找 | Trie | 前缀查询本质是「按字符路径走到底再枚举子树」；Trie 把标题的公共前缀只存一份（测评里 prefixed_words 的节点数只有总字符数的约 21%~24%），枚举 `WordsWithPrefix` 与词表大小无关，只与词长和命中数有关；有序表只能做区间查询，哈希无法做前缀 |
| 按关键词查找 | 关键词倒排索引 | 关键词 → ID 列表，一次哈希定位 O(1)，返回命中的全部记录；关键词会随时增加，`unordered_map` 无需维护有序性 |
| 按分类筛选 | 分类倒排索引 | 同关键词；分类种类少，一次哈希取 ID 列表再按 ID 取记录；与关键词索引结构一致、代码可复用 |
| 热门资料 Top K | 有序表（`heat_order_`） | 按 (heat 降序, ID 升序) 一次排好，TopK 直接切片、无需排序、0 次关键字比较；记录增删改时按同一规则插入 / 移除 |
| 标题与 ID 维护 | AVL + Trie 支持 Delete / Update | 四种索引都要能在新增、修改、删除后同步更新；AVL 和 Trie 都实现了删除（AVL 删除后回溯旋转、Trie 只回收不共享的尾部），半路改 ID / 标题时先把旧索引摘掉再挂新索引 |

**如果只能用一个结构**：记录少、改了不查用有序表二分；改得多用 AVL；做前缀自动补全用
Trie；做多条件等值过滤用倒排索引。本项目把它们按查询类型分工，并在每种查询结果里标出
「本次用了哪种结构、比较了几次」，方便观察。

## 5. 编译、运行与测试

环境：支持 C++17 的 `g++`（Windows 下可 `mingw32-make`，Makefile 自动加 `-static -s` 与
`.exe` 后缀）；Python 3 只用来建 / 删 `build/` 目录。

```bash
make                 # 编译主程序 build/search_project
make test            # 编译并运行 build/test（逐项 PASS/FAIL，全部通过返回 0，失败返回非零）
make bench           # 跑完整测评，写 result/benchmark.csv 与 result/benchmark.md
make clean           # 删除 build/
```

编译选项：`-std=c++17 -Wall -Wextra -Wpedantic -O2 -g`，六个结构相关源码全部零警告。

运行：

```bash
./build/search_project               # 交互菜单
./build/search_project --dump-system # 固定查询自动验收
./build/search_project --benchmark   # 完整测评（等价于 make bench）
```

### 自测程序 `code/test.cpp`

`make test` 编译并运行 16 组、共 **263 项**检查（当前全部 PASS）：

| 组 | 检查数 | 覆盖内容 |
| --- | ---: | --- |
| Record 校验 / DataStore 读写往返 | 37 | `ValidateRecord` 全部规则；样例 26 条加载；Load→Save 与 `data/records.csv` 逐字节一致；再 Load 字段一致；含逗号 / 空关键词 / BOM / CRLF / 空白文件；表头错误、字段数错误、id 非整数、重复 id、空文件、文件不存在六种失败场景不覆盖旧数据；Save 非法路径失败 |
| 顺序查找 | 12 | 命中、未命中、空表、单元素、重复元素、哨兵版边界 |
| 有序表查找 | 22 | 二分 / 插值 / 斐波那契的命中、未命中、空表、单元素、端点、全相等、重复元素 |
| 索引顺序表 | 11 | 块内无序、命中块内第一个 / 最后元素、大于所有块、小于块首、空表、block_size 0 / 大于 n、重复元素 |
| 比较次数对比 | 0 | 同一升序表打印六种结构的比较次数表（观察用） |
| BST / AVL 插入查找 | 22 | 空树、单节点、重复插入、乱序 / 升序 / 逆序、升序时 BST 高度 15 而 AVL ≤ 4、随机 100 个 key、AVL 随机增删 400 步不变量 |
| BST / AVL 删除 | 11 | 叶子 / 单孩子 / 双孩子（后继顶替）、删不存在、删除触发旋转、删除后再插入 |
| Trie | 27 | do/dog/cat/car 共享前缀、节点数与高度、重复插入、删除公共前缀保留 / 回收、删中间节点不影响兄弟词、空串、`WordsWithPrefix` |
| 四种索引检索 | 18 | 每个 ID 精确查找、不存在 ID、前缀「数据」「查找」与空前缀、关键词、分类、TopK 顺序、空 Retrieval |
| 数据仓库增删改 | 13 | Add / Update / Remove、重复 ID、空标题、负热度、含竖线 / 分号、ID 为 0、改 ID 冲突、`replaced` 输出 |
| 索引动态同步 | 28 | Add / Update（改标题、关键词、分类、热度）/ 改 ID / Remove 后四种索引与暴力对照一致；同名标题共用时只删一条不删 Trie 词；删完最后一条后 Trie 回收；冲突拒绝后索引不变 |
| 查询统计 | 6 | 与逐条计算对照、关键词种类 49、平均热度、分类计数排序、空数据 |
| 静态结构测评 | 10 | 24 行 = 3 数据集 × 2 规模 × 4 结构；`queries_ok`；ASL 量级；固定种子可复现 |
| 动态结构测评 | 24 | 14 行动态结果；树高 / 节点数 / 旋转；nearly_sorted 上 BST≥900（n=1000）、≥3500（n=4000）而 AVL ≤14 / ≤16；duplicates 节点数 50；可复现 |
| Trie 测评 | 13 | prefixed_words 高 5、总字符数 = 词数×5、共享率 > 0.3、random_words 共享率更低、样本数、平均前缀命中、可复现 |
| 报告渲染与写文件 | 9 | CSV 24 列 / 表头 / 三类行；Markdown 章节与表格行；写入 `build/test_result/` 成功；非法路径失败 |

测试用的临时文件都写在 `build/` 下（`build/test_result/`、`build/test_records_*.csv`），
`make clean` 会一并删掉。

## 6. 性能测评的数据与结论

配置（`BenchmarkConfig` 默认值）：

- 数据集：`random`（互异随机整数，0..10n）、`nearly_sorted`（1..n 后 max(1, n/50) 次相邻交换）、
  `duplicates`（只有 n/20 个不同关键字）、`prefixed_words`（24 个 2 字符音节拼出的 5 字符词，
  共享前缀）、`random_words`（8~12 位随机字母数字串，对照）；
- 规模：静态 / 动态 random、duplicates 为 100 / 1000 / 10000 / 100000；动态 nearly_sorted
  只到 10000（BST 建树 O(n²)）；Trie 为 5000 / 10000 / 20000 词；
- 样本：成功查询 1000 个（从已有 key 抽）、失败查询 1000 个（从不存在 key 抽）、
  动态结构每棵树固定批量插入 1000 + 删除 1000 个 key（BST 与 AVL 用同一批 key 同一顺序）、
  Trie 精确查找 2000 + 前缀查找 1000；
- 随机种子 20261225，比较次数 / 树高 / 节点数 / 旋转 / 前缀共享率完全可复现；耗时随机器
  负载波动。一次完整 `make bench` 总耗时约 1.2 秒（静态 590 ms、动态 409 ms、Trie 227 ms）。

### 6.1 静态结构：比较次数与建表时间（random，n=100000）

| 结构 | 块大小 | 建表时间(ms) | 成功 ASL | 失败 ASL | 成功耗时(μs/次) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 顺序查找 | - | 0.1454 | 50217.11 | 100000.00 | 30.7730 |
| 哨兵顺序查找 | - | 0.0103 | 49783.89 | 100000.00 | 31.1629 |
| 有序表二分查找 | - | 6.3066 | 15.70 | 16.68 | 0.1026 |
| 索引顺序表 | 316 | 6.5486 | 315.86 | 473.63 | 0.1777 |

小规模与扩展规律（random）：

| n | 顺序 ASL | 二分 ASL | 索引顺序表 ASL（块大小） |
| ---: | ---: | ---: | ---: |
| 100 | 50.01 | 5.82 | 10.95（10） |
| 1000 | 502.50 | 9.03 | 31.71（31） |
| 10000 | 4971.70 | 12.32 | 101.89（100） |
| 100000 | 50217.11 | 15.70 | 315.86（316） |

结论：

- 顺序 / 哨兵 ≈ (n+1)/2 成功、n 失败，随 n 线性增长；n 扩大 10 倍 ASL 扩大 10 倍。
  哨兵的比较次数只差常数，但每次查询要拷贝一份数组放哨兵，实测耗时反而略高。
- 二分成功 / 失败都在 `⌈log2(n+1)⌉` 附近，n=100000 时 15.70 / 16.68；代价是建表要排序
  （6.31 ms vs 顺序 0.15 ms）。
- 索引顺序表块大小 `⌊√n⌋` 时 ASL ≈ `√n`（315.86 @316），介于顺序与二分之间，建表同样
  要排序；适合分块存储 / 外存索引。
- duplicates 数据集上顺序查找成功 ASL 明显下降（n=100000 时 4964.69），因为大量重复值
  使随机抽取的成功 key 大概率在表的前段命中；失败 ASL 仍是 n（全表扫完）。
- nearly_sorted 对静态结构的影响可以忽略：二分 / 索引顺序表 ASL 与 random 基本相同。

### 6.2 动态结构：BST 与 AVL

**random 数据集：**

| n | 结构 | 建树(ms) | 成功 ASL | 失败 ASL | 树高 | 节点数 | 旋转次数 |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | bst | 0.0063 | 6.83 | 5.73 | 11 | 100 | 0 |
| 100 | avl | 0.0253 | 5.91 | 6.65 | 8 | 100 | 55 |
| 1000 | bst | 0.0746 | 13.28 | 13.04 | 26 | 1000 | 0 |
| 1000 | avl | 0.1541 | 9.09 | 10.07 | 12 | 1000 | 687 |
| 10000 | bst | 0.9236 | 15.95 | 16.80 | 30 | 10000 | 0 |
| 10000 | avl | 2.3904 | 12.56 | 13.57 | 16 | 10000 | 6992 |
| 100000 | bst | 16.7715 | 22.02 | 22.92 | 43 | 100000 | 0 |
| 100000 | avl | 35.7162 | 15.93 | 16.89 | 20 | 100000 | 69476 |

**nearly_sorted 数据集：**

| n | 结构 | 建树(ms) | 成功 ASL | 失败 ASL | 树高 | 节点数 | 旋转次数 |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | bst | 0.0223 | 50.27 | 50.47 | 98 | 100 | 0 |
| 100 | avl | 0.0104 | 5.76 | 7.00 | 7 | 100 | 95 |
| 1000 | bst | 1.8750 | 487.03 | 500.36 | 984 | 1000 | 0 |
| 1000 | avl | 0.1101 | 9.06 | 10.00 | 10 | 1000 | 994 |
| 10000 | bst | 185.5509 | 5015.47 | 4883.39 | 9805 | 10000 | 0 |
| 10000 | avl | 1.6689 | 12.35 | 13.50 | 14 | 10000 | 9984 |

**duplicates 数据集（不同 key 只有 n/20 个，重复 key 不入树）：**

| n | 结构 | 节点数 | 树高 | 旋转次数 |
| ---: | --- | ---: | ---: | ---: |
| 100 | bst / avl | 5 / 5 | 4 / 3 | 0 / 2 |
| 1000 | bst / avl | 50 / 50 | 11 / 7 | 0 / 31 |
| 10000 | bst / avl | 500 / 500 | 24 / 11 | 0 / 372 |
| 100000 | bst / avl | 5000 / 5000 | 30 / 15 | 0 / 3488 |

**批量插入 1000 + 删除 1000**（nearly_sorted n=10000）：BST 插入 37.10 ms、删除 9.22 ms；
AVL 插入 0.22 ms、删除 0.24 ms。nearly_sorted n=1000：BST 插入 3.78 ms、删除 0.95 ms，
AVL 0.18 ms / 0.19 ms。

结论：

- random 上两者都是对数级，但 AVL 树高稳定压在 `1.44·log2(n+2)` 以内：n=100000 时
  BST 树高 43、AVL 20，ASL 22.02 vs 15.93。代价是 AVL 建树多出旋转与高度维护，建树
  时间约为 BST 的 2 倍（35.72 ms vs 16.77 ms），批量插入 / 删除也慢约一倍。
- nearly_sorted 上 BST 退化成近似单链：n=10000 树高 9805、成功 ASL 5015.47、建树 185.55 ms
  （排序输入逐次插到链尾，O(n²)）；AVL 树高 14、ASL 12.35、建树 1.67 ms，旋转 9984 次
  （约每个节点 1 次）。此时 AVL 比 BST 快两个数量级。
- duplicates 上重复 key 不入树，节点数等于不同 key 数（n/20），两棵树都远小于 n；
  AVL 节点数少，旋转也少。
- 树高就是查找的最坏比较次数：BST 的缺点不是平均效率而是**最坏情况无保证**，AVL 用
  旋转把最坏情况锁在对数级。

### 6.3 Trie：节点数、高度、前缀共享率

| 数据集 | 词数 | 建树(ms) | 节点数 | 树高 | 总字符数 | 前缀共享率 | 精确查找(μs/次) | 前缀查找(μs/次) | 平均前缀命中数 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| prefixed_words | 5000 | 0.5316 | 5875 | 5 | 25000 | 0.7650 | 0.0837 | 1.3598 | 82.27 |
| prefixed_words | 10000 | 1.0769 | 10876 | 5 | 50000 | 0.7825 | 0.0932 | 2.3377 | 153.83 |
| prefixed_words | 20000 | 2.2846 | 20876 | 5 | 100000 | 0.7913 | 0.1000 | 4.5877 | 317.81 |
| random_words | 5000 | 1.6377 | 41210 | 12 | 50164 | 0.1785 | 0.1113 | 7.0052 | 51.68 |
| random_words | 10000 | 3.9675 | 80393 | 12 | 100158 | 0.1973 | 0.1285 | 13.9868 | 90.77 |
| random_words | 20000 | 8.2199 | 157852 | 12 | 200295 | 0.2119 | 0.1464 | 29.8384 | 186.41 |

（前缀共享率 = 1 − (节点数 − 1) / 总字符数：把每个词独立存需要「总字符数」个字符位，
Trie 实际只用「节点数 − 1」个非根节点。）

结论：

- prefixed_words 的 20000 个词总字符 100000，Trie 只用 20876 个节点，共享率 79.13%；
  节点数约为词数的 1.04 倍，几乎不随 n 膨胀（20 个词以内共享一个首音节/中音节）。
  random_words 共享率只有 17.85%~21.19%，节点数约为词数的 7.9 倍——说明 Trie 的空间
  优势完全来自公共前缀。
- 树高等于最长词长度：prefixed_words 恒为 5，random_words 为 8~12；精确查找只走一条
  路径，单次耗时 0.08~0.15 μs，与词表大小几乎无关（5000 → 20000 词仅从 0.084 涨到 0.100 μs）。
- 前缀查找耗时随平均命中词数增长：prefixed_words 20000 词时平均命中 317.81 个，耗时
  4.59 μs；random_words 平均命中 186.41 个，但因路径更长、节点孩子更多（`vector` 线性
  找孩子），耗时 29.84 μs。前缀查询的瓶颈在枚举子树，不在定位前缀。
- 建树时间与节点数成正比：prefixed_words 20876 节点 2.28 ms，random_words 157852 节点
  8.22 ms。

### 6.4 结论摘要（一句话版）

1. 无序表小数据用顺序查找足够；数据量上去后必须优先换成有序结构，二分 / 索引顺序表把
   ASL 从 O(n) 压到 O(log n) / O(√n)。
2. 动态维护是 BST 的短板：有序输入下树高 O(n)、建树 O(n²)；AVL 用旋转换来最坏 O(log n)，
   代价是约 2 倍的建树 / 更新开销，但几乎有序场景下反而快两个数量级。
3. Trie 的空间来自公共前缀（79% vs 18% 共享率），精确查找是 O(词长) 与词表大小无关，
   前缀查找是 Trie 独有的能力。
4. 不存在「最好的结构」，只有匹配查询类型与更新频率的结构——这也是子项目一按查询
   类型分工四种索引的原因。

## 7. 两个子项目的对应关系

两个子项目共享同一套动态结构实现（`code/dynamic/bst_avl.*`、`trie.*`）和同一份数据来源，
子项目二的测评对象就是子项目一实际使用的查找结构：

| 子项目一（检索系统） | 子项目二（性能测评） |
| --- | --- |
| 按 ID 精确查找 → `AVLTree id_tree_` | 动态结构测评的 `avl`（同一实现，`code/dynamic/bst_avl.cpp`） |
| （未直接使用 BST） | 动态结构测评的 `bst`：与 AVL 对照，验证「无序输入下 BST 的平均表现」与「有序输入下 BST 退化」 |
| 按标题前缀查找 → `Trie title_trie_` | 字符串结构测评的 `trie`（同一实现，`code/dynamic/trie.cpp`；检索里的 `title_trie_` 调用的 `WordsWithPrefix` 也是它） |
| 关键词 / 分类倒排索引 → `unordered_map` | 不在测评表内（哈希是 O(1) 期望，方向不同），但查询结果里记一次哈希定位作为 `comparisons` |
| 热门 Top K → `heat_order_` 有序表 | 静态结构测评的「有序表」思想的延伸：先排序再取前 k，0 次关键字比较 |
| 数据文件 26 条记录 | 测评数据集由 `Benchmark` 用固定种子现场生成（数字 / 字符串两类） |
| 四种索引的 `Build` → 构造索引代价 | 静态结构「建表时间」列；AVL / Trie「建树时间」列 |
| 增删改 → 索引同步维护 | 动态结构「批量插入 / 批量删除」列、Trie「建树时间」列 |
| 每次查询返回 `comparisons` | 测评的「成功 / 失败平均比较次数」列：同一套比较计数口径 |

具体说：`Retrieval` 里的 `id_tree_` 类型就是 `yatds::search::tree::AVLTree`，`title_trie_`
就是 `yatds::search::trie::Trie`，测评里的 `avl` 行和 `trie` 行测的是同一份代码；`bst` 行
是 AVL 的对照组，用来说明「为什么子项目一选 AVL 而不选 BST」——`nearly_sorted n=10000`
时 BST 树高 9805，而检索系统要随时支持新增 / 修改（可能按 ID 顺序录入数据），所以不能用
无平衡的 BST。静态结构测评的四种结构则是「如果能一次性拿到全部数据、不改数据」时的
基线；检索系统的 26 条样例数据量太小，四种静态结构都能应对，但为了支持动态维护和
前缀查询，仍然选了 AVL + Trie + 倒排。

## 附：关键文件索引

| 想看什么 | 看哪里 |
| --- | --- |
| 记录格式与校验 | `code/record.h/.cpp`、`data/records.csv` 表头 |
| 加载 / 保存 / 增删改 | `code/data_store.h/.cpp` |
| 四种索引、查询、统计、同步 | `code/retrieval.h/.cpp` |
| BST / AVL 旋转与删除 | `code/dynamic/bst_avl.h/.cpp` |
| Trie 的插入 / 前缀 / 删除回收 | `code/dynamic/trie.h/.cpp` |
| 测评数据集与指标 | `code/benchmark.h/.cpp`，`result/benchmark.md` 的「测评设置」「数据集」「读表提示」 |
| 固定查询演示 | `code/main.cpp` 的 `--dump-system` |
| 自测 | `code/test.cpp`，`make test` |
