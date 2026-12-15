# three_baseline 工作日志（AI 协作记录）

> 用途：记录每一轮 prompt、AI 做的事情、遇到的问题、向用户提出的问题，供之后写实验报告参考。
> 三个相互独立的小任务：QuickSort、MergeSort、OrderedSearch，均放在 `MyLab/three_baseline/` 下，各一个 `Makefile` + `code/`。
> 规则：一次只发一段，做完一段再发下一段；有疑问先问，不自己猜。

---

## 阶段 0：需求说明与澄清

### 用户 prompt（首轮）

要做三个相互独立的小任务：快速排序、归并排序、有序表查找。一次只给一段，做完一段再给下一段，有疑问先问。三个任务分三个文件夹，都在 `MyLab/three_baseline` 下，文件夹名用题面名字：`QuickSort`、`MergeSort`、`OrderedSearch`。每个文件夹是 `Makefile` + `code` 目录，`code` 里放头文件、实现、测试。题面：排序在 `src/Sort/Baseline/src`，查找在 `src/Search/Baseline/src`。

评分要求（后面每段都要满足）：
1. 编译零警告。
2. `make clean` 删干净 `build`；连跑两次 `make`，第二次不重新编译。
3. 除题面样例外补边界测试：空数组、单元素、有序、逆序、重复元素、大数组、随机数组等。
4. 每个任务除基础实现外还要做一个扩展，扩展要有测试、讲得清用途。
5. 测试期望值不要用被测程序自己生成：小数组手写期望，大数组用 `std::sort` 或手写参考实现算。
6. 命令集中在 Makefile 里，一条 `make test` 跑完。
7. 编译约定：C++17，参数 `-std=c++17 -Wall -Wextra -Wpedantic -O2 -g`，零警告。
8. 目标名带 `$(EXEEXT)`，Windows 分支加 `-static -s`，`PYTHON` 用 `python`（即 Windows 下 `python`，非 Windows 下 `python3`）。
9. 每条 recipe 只写一条命令，不用 shell 循环和 `&&`。
10. 建目录用 Python 的 `os.makedirs`，删目录用 `shutil.rmtree`。
11. 所有文件不写绝对路径。

### AI 做的事情

1. 先读仓库结构、题面、已有工程约定（Graph/Tree/String 的 Makefile、Python 测试脚本、`code/` 目录布局）。
   - 遇到的**问题**：最初尝试用子智能体（Explore）并行读题面和约定，但子智能体因 API Key 不支持其模型（`claude-opus-5`）而全部失败（403）。于是改为自己直接读文件。
2. 读了三份题面：
   - `src/Sort/Baseline/src/SwapSort/QuickSort/{README.md,QuickSort.h}`
   - `src/Sort/Baseline/src/MergeSort/{README.md,MergeSort.h}`
   - `src/Search/Baseline/src/StaticSearch/OrderedSearch/{README.md,ordered_search.h}`
3. 检查工具链：`g++ 15.2.0`、`GNU Make 4.4.1`、`python3 3.14.4`，**本机没有 `python`（只有 `python3`）**，所以按 OS 分支处理。
4. 依据仓库现有风格确定了 Makefile 模板与测试组织方式。

### 发现的冲突与向用户提出的问题（AskUserQuestion）

- **冲突 1**：OrderedSearch 的 README 要求 6 个返回 `int` 下标的函数（二分、左边界、右边界、插入点、插值、斐波那契）；而提供的 `ordered_search.h` 是 `SearchResult` 结构体 + `namespace yatds::search::ordered` 的 3 个函数（二分/插值/斐波那契），没有左右边界和插入点。
- **冲突 2**：扩展范围——查找题面里"扩展"其实有两块（插值、斐波那契）；排序两个任务的扩展是题面任务 2（三数取中 / 迭代链表归并）。

### 用户的回答（锁定方案）

- **OrderedSearch 接口**：以提供的 `ordered_search.h` 为主。`namespace yatds::search::ordered`、`SearchResult` 结构、`BinarySearch`/`InterpolationSearch`/`FibonacciSearch` 三个原签名都不改。README 里的左边界、右边界、插入点**作为额外函数补进同一个头文件**，返回 `int` 下标：左/右边界找不到返回 -1，插入点返回第一个 `>= target` 的位置（0 到 n）。原接口不破坏，题面功能也做全，测试覆盖六个函数。
- **查找扩展**：插值和斐波那契都做。测试专门覆盖 `A[hi] == A[lo]` 的除零保护、空数组、补数组到 `F(k)` 大小的边界、`target` 在两端和不存在的情况；比较次数照常累计，方便后面做性能对比。
- **排序扩展**：按题面任务 2 做。QuickSort 做三数取中（`medianThree` 辅助函数，在 `Partition` 里用）；MergeSort 做迭代链表归并（`ListNode` 结构，`ListNode* mergeSortList`，自底向上只改指针，O(1) 空间）。
- **测试组织**：C++ 自测程序 + `std::sort` 预言机。`code/` 下写 `test_xxx.cpp`，小数组手写期望，大数组用 `std::sort` 算期望再比对；`make test` 跑这个测试程序，逐项打印 PASS/FAIL，全过返回 0，失败打印是哪一项并返回非零。OrderedSearch 的比较次数测试也打印出来。

---

## 阶段 1：QuickSort 基础版

### 用户 prompt

读 `src/Sort/Baseline/src/SwapSort/QuickSort` 下的 `README.md` 和 `QuickSort.h`，理解哨兵划分和递归思路。`QuickSort.h` 接口是 `int` 数组的，照抄接口，在 `code` 里写 `QuickSort.cpp` 实现两个函数：
- `Partition(a, left, right)`：哨兵划分，选基准，把小于基准的放左边、大于的放右边，返回基准最终落到的位置。
- `QuickSort(a, left, right)`：递归调用 `Partition` 把左右两个子数组排好。

基础版先按 README 选最左端元素当基准，跑通就行。写完告诉：`Partition` 和 `QuickSort` 各怎么写的，用一个小数组手推一遍划分过程。

### AI 做的事情

- 创建 `MyLab/three_baseline/QuickSort/code/QuickSort.h`，**原样照抄接口**：
  ```cpp
  int Partition(int a[], int left, int right);
  void QuickSort(int a[], int left, int right);
  ```
- 写 `QuickSort.cpp`：
  - `Partition`：基准取 `a[left]`；左右双指针 `i=left`、`j=right`。`while(i<j)` 内**右指针先走**（跳过 `>= pivot`，停第一个 `< pivot`），**左指针再走**（跳过 `<= pivot`，停第一个 `> pivot`），`i<j` 时交换。相遇后 `swap(a[left], a[j])`，返回 `j`。
  - `QuickSort`：`left>=right` 返回；否则 `Partition` 得 `p`，递归左右。用 `std::swap`。
- 编译检查零警告。
- 手推样例 `[4,2,7,1,5,3]`，基准 4 → 最终 `[1,2,3,4,5,7]`，基准落位下标 3，验证正确。

### 结果
基础版跑通，零警告。

---

## 阶段 2：QuickSort 三数取中扩展 + 测试 + Makefile

### 用户 prompt

基础版跑通后，给 `QuickSort.cpp` 加三数取中扩展：选首、尾、中间三个位置元素取中位数当基准，避免有序/逆序退化成 O(n²)。可加 `medianThree` 辅助函数在 `Partition` 里用。然后写 `test.cpp`：
- 第一类**正确性**：覆盖空数组、单元素、有序、逆序、重复元素、随机数组、大数组；小数组手写期望，大数组用 `std::sort` 算。
- 第二类**对比**：基础版和三数取中版在有序、逆序、随机数组上各跑一遍，统计比较次数，说明优化前后差别。

另外写好 Makefile，提供 `make`、`make test`、`make clean`。写完告诉：三数取中怎么集成进 `Partition`、测试覆盖哪些边界、有序逆序下优化前后比较次数差多少、编译零警告。

### AI 做的事情

- 扩展 `QuickSort.h`：
  - 新增 `extern long long CompareCount;`（全局元素比较计数器，测试统计用）。
  - 新增 `int MedianThree(int a[], int left, int mid, int right);`、`int PartitionMedian(...)`、`void QuickSortMedian(...)`。
  - **保留基础版** `Partition`/`QuickSort` 不动，两版对照才公平。
- 扩展 `QuickSort.cpp`：
  - 抽出内部函数 `PartitionPivotAtLeft`（以 `a[left]` 为基准的哨兵划分），基础版与三数取中版共用；每做一次元素比较 `++CompareCount`。
  - `MedianThree`：三次比较构成排序网络，把 `a[left] ≤ a[mid] ≤ a[right]` 排好，`a[mid]` 即中位数，返回 `mid`（三次比较都计入 `CompareCount`）。
  - `PartitionMedian`：`mid = left+(right-left)/2` → `MedianThree` → `swap(a[left], a[mid])` 把中位数挪到最左当基准 → 复用 `PartitionPivotAtLeft`。
  - `QuickSortMedian`：同基础版递归结构。
- 写 `test.cpp`：
  - `Check()` 统一打印 PASS/FAIL 并计数。
  - 小数组 `CheckCase`：同一输入基础版与三数取中版各跑一次，比对**手写期望**。
  - 大数组 `CheckLarge`：用 `std::sort` 生成期望再比对。
  - `RunComparison`：在有序/逆序/随机（n=2000）上分别统计比较次数并打印比值。
- 写 `Makefile`：`all`/`test`/`clean`，`build/` 用 order-only 依赖 + `os.makedirs`，`clean` 用 `shutil.rmtree`，目标带 `$(EXEEXT)`，Windows `-static -s`、`PYTHON := python`。

### 遇到的问题
- 第一次编译有 **1 个 warning**：`ToVector` 函数定义但未使用（`-Wunused-function`）。删掉该无用函数后零警告。

### 测试结果
- 正确性 22/22 全 PASS：空、单、双（升/降）、有序、逆序、重复、全相等、含负零、random-small(n=50)、large-random(n=100000)。
- 比较次数对比（n=2000）：

  | 输入 | 基础版 | 三数取中 | 倍数 |
  | --- | --- | --- | --- |
  | 有序 | 1,999,000 | 22,009 | 约 90.8× |
  | 逆序 | 2,000,000 | 24,005 | 约 83.3× |
  | 随机 | 35,280 | 33,426 | 约 1.06× |

  结论：基础版在有序/逆序退化到约 n²/2（O(n²)）；三数取中约 2.2 万次，接近 n log n，差 80–90 倍；随机输入两版相当，优化不牺牲平均性能。
- 验证：二次 `make` 输出 `Nothing to be done`（不重编）；`make clean` 删干净 `build`；零警告。

### QuickSort 最终文件结构
```
MyLab/three_baseline/QuickSort/
├── Makefile
└── code/
    ├── QuickSort.h
    ├── QuickSort.cpp
    └── test.cpp
```

---

## 阶段 3：MergeSort 基础版

### 用户 prompt

读 `src/Sort/Baseline/src/MergeSort` 下的 `README.md` 和 `MergeSort.h`，理解划分和合并两段。`MergeSort.h` 接口是 `vector` 的，照抄接口，写 `MergeSort.cpp` 实现两个函数：
- `Merge(Array, front, mid, end)`：把已有序的两个子区间 `[front, mid]` 和 `[mid+1, end]` 合并成一个有序区间，用辅助数组。
- `MergeSort(Array, front, end)`：递归划分，再调 `Merge` 合并。

写完告诉：`Merge` 和 `MergeSort` 各怎么写的，用一个小数组手推一遍合并过程。

### AI 做的事情

- 创建 `MergeSort/code/MergeSort.h`，**原样照抄接口**：
  ```cpp
  void Merge(vector<int> &Array, int front, int mid, int end);
  void MergeSort(vector<int> &Array, int front, int end);
  ```
  （头文件里有 `#include <vector>` 和 `using namespace std;`，沿用题面。）
- 写 `MergeSort.cpp`：
  - `Merge`：把 `[front,end]` 整体拷进辅助数组 `tmp`；双指针 `i=0`（左段起点）、`j=mid-front+1`（右段起点）、`k=front`（写回位置）。两段都未取完时取较小者写回，**相等取左半段保证稳定**；剩余段依次写回。
  - `MergeSort`：`front>=end` 返回；`mid = front+(end-front)/2`（避免加法溢出），递归左右，再 `Merge`。
- 编译检查零警告。
- 手推 `Merge`（`[2,5,8|1,3,9]` → `[1,2,3,5,8,9]`）和完整递归排序 `[4,1,3,2]` → `[1,2,3,4]`，均正确。

### 结果
基础版跑通，零警告。

---

## 阶段 4：MergeSort 链表归并扩展 + 测试 + Makefile

### 用户 prompt

给 `MergeSort.cpp` 加扩展：链表归并排序。定义 `ListNode` 结构（值 + `next`），实现迭代版 `mergeSortList(head)`，自底向上按长度 1、2、4 两两合并，全程只改指针、不用递归栈、空间 O(1)。然后写 `test.cpp`：
- 正确性覆盖空、单、有序、逆序、重复、随机、大数组，**专门验证稳定性**（相等元素排序后相对顺序不变）。
- 链表版单独测，验证结果和数组版一致，对比数组版 O(n) 辅助空间与链表版 O(1) 的差别。
- 写好 Makefile（`make`、`make test`、`make clean`）。

写完告诉：链表归并为什么空间 O(1)、稳定性怎么验证、链表版和数组版结果对不对得上、编译零警告。

### AI 做的事情

- 扩展 `MergeSort.h`：新增 `struct ListNode { int val; ListNode *next; ...构造函数... };` 和 `ListNode *mergeSortList(ListNode *head);`。原两个数组函数不动。
- 扩展 `MergeSort.cpp`：
  - 匿名命名空间内 `MergeTwo(a,b)`：合并两有序链表，`a->val <= b->val` 优先取 `a`（保持稳定），用哨兵 `dummy`。
  - `Split(head, n)`：从 head 数前 n 个节点、切断，返回第 n+1 个节点（后半段新头）。
  - `mergeSortList`：先数长度 `length`；`width` 从 1 翻倍，每轮把链表按 `width` 切成对，`MergeTwo` 合并、`prev` 接上。只用几个指针变量，无递归、无新节点 → **O(1) 空间**。
- 写 `test.cpp`：
  - `RunBoth`：同一输入跑数组版 + 链表版，各比对手写/预言机期望，并加 `[list==array]` 直接比对两者结果。
  - `RunLarge`：大数组用 `std::sort` 作预言机。
  - `CheckStability`：**用原节点指针作为身份**，记录"指针→原始下标"，排序后检查每个相等分组内原始下标严格递增（稳定）；同时检查排序后节点指针集合与排序前完全相同（`[no-new-node]`，佐证 O(1) 辅助空间、无新建节点）。
  - 打印空间复杂度对比说明文字。
- 写 `Makefile`（同 QuickSort 风格）。

### 遇到的问题
1. `test.cpp` 里用了 `std::unordered_map` 但漏了 `#include <unordered_map>`，补上。
2. 首次 `make test` 输出高达 **6.5MB**：`Check` 在 PASS 时也把大数组完整打印进详情，刷屏。改为：`Check` 只在 FAIL 时打印详情；`Join` 元素过多时只显示前 12 项加总数。

### 测试结果
- 42/42 全 PASS：
  - 正确性（数组版/链表版/两者一致各一项）：空、单、有序、逆序、重复、全相等、含负、双元素、8 元素乱序、large-random(n=100000)、large-many-dups(n=100000，大量重复)。
  - 稳定性专项（链表版）：`stability-basic`、`stability-runs`、`stability-large`(5000 个, 取值 0..4)，各含 `[stable]` 与 `[no-new-node]`。
- 验证：二次 `make` 输出 `Nothing to be done`；`make clean` 删干净 `build`；零警告。

### MergeSort 最终文件结构
```
MyLab/three_baseline/MergeSort/
├── Makefile
└── code/
    ├── MergeSort.h
    ├── MergeSort.cpp
    └── test.cpp
```

---

## 临时命令（不写入报告）：建立本日志

### 用户 prompt

新建了 `ai-log.md`（在 `three_baseline` 下），要求把每一轮 prompt 和 AI 做的事情 / 遇到的问题 / 向用户提问的问题记录进去，尽量详细、分阶段，用于之后写实验报告参考，不苛求格式。

### AI 做的事情
- 读取确认 `ai-log.md` 为空文件后，按阶段 0–5 补写了本日志。

---

## 阶段 5：OrderedSearch 基础版 BinarySearch

### 用户 prompt

读 `src/Search/Baseline/src/StaticSearch/OrderedSearch` 下的 `README.md` 和 `ordered_search.h`，理解二分查找和后面两种变体的思路。`ordered_search.h` 里是 `namespace yatds::search::ordered`，定义 `SearchResult` 结构（`found`、`index`、`comparisons` 三个字段）和三个函数。**先只做第一个 `BinarySearch`**，每次取中点比较，返回是否命中、下标、比较次数。`comparisons` 要如实累计比较次数，后面性能分析要用。

> 注意：README 里提的左边界、右边界、插入点是二分查找的变体说明，`.h` 里没有这几个函数，**不用实现**。（与阶段 0 的初步规划不同，这里用户明确收窄：不补左/右边界与插入点。）

写完告诉：`BinarySearch` 怎么写的、比较次数在什么时机加一，用小数组手推查找过程。

### AI 做的事情

- 创建 `OrderedSearch/code/ordered_search.h`，**原样照抄**：`SearchResult {bool found=false; size_t index=0; int comparisons=0;}` + 三个函数声明，`namespace yatds::search::ordered`。（三个声明都留着，另两个先不实现。）
- 写 `ordered_search.cpp`，只实现 `BinarySearch`：
  - `lo=0`，`hi=static_cast<int>(size)-1`。**用 `int` 承接长度**：空数组时 `hi=-1`，循环不进入，避免 `size_t` 在 `size()-1` 上下溢。
  - `while(lo<=hi)`：`mid = lo + (hi-lo)/2`（防 `lo+hi` 溢出）；三路比较：相等→命中返回；`<key`→`lo=mid+1`；`>key`→`hi=mid-1`。
  - **比较次数加一时机**：每次算出 `mid` 后、三路判断之前 `++comparisons`，即每取一次中点与 key 比较一次就记一次。命中路径计到命中那次，未命中路径计到区间变空。
- 编译零警告。
- 手推 `[1,3,5,7,9,11,13]` 查 11 → `found=true, index=5, comparisons=2`；查 8（不存在）→ `found=false, comparisons=3`（lo/hi 收缩到 lo>hi）；空数组 → `found=false, comparisons=0`。均正确。

### 结果
BinarySearch 跑通，零警告。

---

## 阶段 6：OrderedSearch 插值 + 斐波那契 + 测试 + Makefile

### 用户 prompt

把剩下两个函数补上：
- `InterpolationSearch`：按 target 与区间端点的比例估算探针位置，注意 `A[hi]==A[lo]` 时防除零。
- `FibonacciSearch`：用斐波那契数列分割，先把数组补到 `F(k)` 大小再迭代，返回原数组下标。

然后写 `test.cpp`：
- 正确性覆盖命中、未命中、重复元素、单元素、空数组、target 在两端。
- **比较次数要手算核对**：小数组手写期望的比较次数，和程序输出对拍。
- 三种查找对比：均匀分布和非均匀分布数据上各跑一遍，比较各自的比较次数，看插值和斐波那契相对二分的差异。
- 写好 Makefile（`make`、`make test`、`make clean`）。

写完告诉：三个函数各怎么实现、插值除零怎么防、比较次数怎么统计、三种查找在均匀数据下的比较次数对比、编译零警告。

### AI 做的事情

- 在 `ordered_search.cpp` 补两个实现（`.h` 未改，仍三个 `SearchResult` 函数）：

  **InterpolationSearch**：
  - 循环条件 `lo<=hi && key>=data[lo] && key<=data[hi]`，所以 key 落在范围外时一次探针都不做、直接未命中。
  - **防除零**：循环体内先判 `data[lo]==data[hi]`（端点相等 → 整段同值，key 必等于它），走"直接命中"分支，不做 `(data[hi]-data[lo])` 除法。因为一旦进入循环且端点相等，key 必等于该值，所以命中判定是严格成立的。
  - 比例探针 `probe = lo + (key-data[lo])*(hi-lo)/(data[hi]-data[lo])`，差值/跨度用 `long long` 承接防乘法溢出。
  - `++comparisons` 放在每次探针求出 `probe` 后。

  **FibonacciSearch**：
  - 先找最小 `fk>=n` 的斐波那契数；`offset=-1`，`while(fk>1)` 按 `F(k-1)/F(k-2)` 分割，探针 `i=offset+f2`。
  - **补数组不真分配**：`i>=n` 时说明探进"补位区"（视为 +∞），计一次比较并视为 key 更小、向左收缩（`fk=f2` 那支）。补位只在逻辑上存在，不实际扩内存。
  - `data[i]<key` 走右半（`fk=f1`），`data[i]>key` 走左半（`fk=f2`），相等命中返回。
  - 循环结束若 `offset+1<n` 还漏最后一个元素，补一次比较确认，命中则返回 `offset+1`（原数组下标）。
- 写 `test.cpp`：
  - `ExpectFind`：一次跑三算法，验命中/未命中/下标（重复元素只要求下标处值==key，不锁定具体副本）。
  - `ExpectComp`：三算法一次跑完，**分别与手算比较次数**比对。手算覆盖：空、单（命/上下）、`[1,3,5,7,9]` 的 5/1/9/0/10/4、等距 `[10,20,30,40,50]` 的 6 种 key、全相等 `[2,2,2,2,2]`。
  - 随机对拍：3000 组随机有序数组×随机 key，三算法结果与**线性参考**（独立实现）比对，兜底正确性。
  - 均匀 vs 非均匀对比：n=20000，均匀用 `0..n-1`、非均匀用 `i²`，每 97 个查一个存在元素，打印平均比较次数；并做定性断言"均匀数据插值 < 二分"。
- 写 `Makefile`（与 QuickSort/MergeSort 同风格）。

### 测试结果
- **116/116 全 PASS**（正确性 + 比较次数手算对拍 + 随机对拍 + 均匀/非均匀对比断言）。
- 三种查找平均比较次数（n=20000，抽样 207 次查询，查存在元素）：

  | 数据 | 二分 | 插值 | 斐波那契 |
  | --- | --- | --- | --- |
  | 均匀 `0..n-1` | 13.38 | **1.00** | 14.10 |
  | 非均匀 `i²` | 13.38 | 17.10 | 14.10 |

  结论：均匀数据插值几乎一次命中（1 次 vs 二分 ~13 次，log₂20000≈14.3）；非均匀数据插值反而变差（17.1 次，比二分还多），印证"插值依赖分布均匀"；斐波那契稳定在 ~14 次与二分同阶、仅用加减法。
- 验证：二次 `make` 输出 `Nothing to be done`；`make clean` 删干净 `build`；零警告。

### OrderedSearch 最终文件结构
```
MyLab/three_baseline/OrderedSearch/
├── Makefile
└── code/
    ├── ordered_search.h
    ├── ordered_search.cpp
    └── test.cpp
```

---

## 阶段 7：three_baseline 收尾检查

### 用户 prompt

注意修改了 ai-log 的阶段数，后续别写错。现在对 `MyLab/three_baseline` 收尾，三个任务各自独立，不用互相 include。检查：
- 三个任务各自 `make` 零警告，`make test` 全过，`make clean` 删干净；
- 连跑两次 `make`，第二次不重新编译；
- 没有残留 build、exe、o、`__pycache__`、临时文件；
- 所有文件没有绝对路径；
- 三个任务的 `.h` 接口和 src 下题面一致，照抄没改。

做完告诉：三个任务的 `make test` 结果、零警告确认、最终目录树。

### AI 做的事情与遇到的问题

1. **头文件一致性问题（关键）**：diff 发现只有 `ordered_search.h` 与题面一致；`QuickSort.h`、`MergeSort.h` 里之前**追加了扩展声明**（`MedianThree`/`PartitionMedian`/`QuickSortMedian`/`CompareCount`、`ListNode`/`mergeSortList`），原签名未改但并非逐字一致。
   - **向用户提问**：扩展声明放哪？选项：拆单独头文件 / 保持现状 / 加注释。用户选**拆到单独头文件**。
   - **处理**：
     - `QuickSort.h`、`MergeSort.h` **恢复为题面逐字原样**（原两行签名不变）。
     - 新建 `QuickSort_ext.h`（`CompareCount`、`MedianThree`、`PartitionMedian`、`QuickSortMedian`）和 `MergeSort_ext.h`（`ListNode`、`mergeSortList`）。
     - `QuickSort.cpp`、`QuickSort/test.cpp` 改为同时 `#include "QuickSort.h"` 与 `"QuickSort_ext.h"`；`MergeSort.cpp`、`MergeSort/test.cpp` 同理包含 `MergeSort_ext.h`。
     - 两个 Makefile 的 `DEPS` 加上扩展头文件，保证头文件改动会触发重编。
   - `ordered_search.h` 与题面只差文件末尾换行符，补成逐字节一致。
   - 最终三个 `.h` 均与题面 **byte-for-byte 一致**（`diff` 无输出）。

2. **逐项验证（全部通过）**：
   - 三个任务 `make` 警告数均为 **0**；二次 `make` 均输出 `Nothing to be done`。
   - `make test`：QuickSort **22/22**、MergeSort **42/42**、OrderedSearch **116/116**，全 PASS。
   - `make clean` 后 `build/` 全部删除；`find` 扫描 `build`/`*.exe`/`*.o`/`__pycache__`/`*.tmp`/`*~`/`*.pyc`/`*.out` **无残留**。
   - 全目录 `grep` 绝对路径（`/home`、`/root`、`/tmp`、`/usr`、`/Users`、`盘符:\`）**无命中**；Makefile 内路径均为相对路径。

### 最终目录树
```
MyLab/three_baseline/
├── ai-log.md
├── MergeSort/
│   ├── Makefile
│   └── code/
│       ├── MergeSort.h        (与题面逐字一致)
│       ├── MergeSort_ext.h    (扩展：ListNode / mergeSortList)
│       ├── MergeSort.cpp
│       └── test.cpp
├── OrderedSearch/
│   ├── Makefile
│   └── code/
│       ├── ordered_search.h   (与题面逐字一致)
│       ├── ordered_search.cpp
│       └── test.cpp
└── QuickSort/
    ├── Makefile
    └── code/
        ├── QuickSort.h        (与题面逐字一致)
        ├── QuickSort_ext.h    (扩展：三数取中 / CompareCount)
        ├── QuickSort.cpp
        └── test.cpp
```

### 结果
三个任务独立、各自 `make` 零警告、`make test` 全过、`make clean` 删净、无残留与绝对路径、三个题面 `.h` 逐字未改。收尾完成。

---

## 阶段 8：第二批三个任务启动 —— sort/InsertSort 基础版

### 背景

用户补充任务：在已有 QuickSort、MergeSort、OrderedSearch 三个的基础上，再补三个，最终 **Sort 三个 + Search 三个，共六个**。新任务统一放在 `MyLab/three_baseline/sort/` 和 `MyLab/three_baseline/search/` 下，每个任务仍是 `Makefile` + `code/`（头文件、实现、测试）。编译约定、测试要求与前面完全相同。

### 用户 prompt（本段）

读 `src/Sort/Baseline/src/InsertSort/InsertSort` 下的 `README.md` 和 `InsertSort.h`，理解单次插入和整体流程。接口是 `void InsertSort(int arr[], int len)`，照抄接口，在 `MyLab/three_baseline/sort/InsertSort/code` 里写 `InsertSort.cpp`：从第二个元素开始，取当前元素当 base，和左侧已排序区间从后往前比较，比 base 大的往后挪，找到位置后把 base 放进去。相等元素不往后挪，保证稳定。写完用一个小数组手推一遍插入过程，再告诉我实现要点和编译有没有警告。

### AI 做的事情

1. 读题面：`InsertSort/README.md` 与 `InsertSort.h`。
   - 接口 `void InsertSort(int arr[], int len);`，头文件已带 `INSERT_SORT_H` 保护。
   - README 任务 2 的扩展是**二分插入排序** `void BinaryInsertSort(vector<int>& arr)`——本段先不做，留到扩展段。
   - 同目录还有 `ShellSort/`（希尔排序）题面，本段不涉及。
2. 建 `MyLab/three_baseline/sort/InsertSort/code/InsertSort.h`，**逐字照抄**题面头文件（`diff` 无输出，byte-for-byte 一致）。
3. 写 `InsertSort.cpp`：
   - 外层 `for (i = 1; i < len; ++i)`，把 `arr[0..i-1]` 视为已排序。
   - `base = arr[i]`，`j = i-1`；内层 `while (j >= 0 && arr[j] > base)` **严格大于**才 `arr[j+1] = arr[j]; --j;`，最后 `arr[j+1] = base`。
   - 严格大于保证相等元素不右移 → **稳定**；`len <= 1` 时外层不进入，空数组/单元素自然安全。

### 手推：`[5,2,4,6,1,3]`

| 轮次 i | base | 比较与移动 | 结果 |
| --- | --- | --- | --- |
| 1 | 2 | 5>2 → 5 右移 | `[2,5,4,6,1,3]` |
| 2 | 4 | 5>4 右移，2≤4 停 → 插入到 2 后 | `[2,4,5,6,1,3]` |
| 3 | 6 | 5≤6 停，原地 | `[2,4,5,6,1,3]` |
| 4 | 1 | 6,5,4,2 依次右移，越过头部 | `[1,2,4,5,6,3]` |
| 5 | 3 | 6,5,4 右移，2≤3 停 → 插入到 2 后 | `[1,2,3,4,5,6]` |

比较次数 1+2+1+4+3 = 11 次，符合逆序对相关的最坏上界。

### 结果

- 零警告：`g++ -std=c++17 -Wall -Wextra -Wpedantic -O2` 编译 **0 warning**。
- 正确性抽查：`[5,2,4,6,1,3]` → `[1,2,3,4,5,6]`；2000 组随机数组（n<50，值含负数）与 `std::sort` 对拍全过；空/单元素不崩。
- 本段只交付基础实现（头文件 + `InsertSort.cpp`），`test.cpp`、扩展（二分插入）和 `Makefile` 按规则等下一段再做。

---

## 阶段 9：InsertSort 二分插入扩展 + 测试 + Makefile

### 用户 prompt

给 `InsertSort.cpp` 加扩展，按 README 任务 2 做二分插入排序：在 `InsertSort_ext.h` 里声明 `void BinaryInsertSort(std::vector<int>& arr)` 和一个比较次数计数器，在有序区间内用二分查找定位插入位置，再把元素整体后移。二分只减少比较次数，移动次数不变；相等的 key 要插在相等元素之后，保持稳定。

然后写 `test.cpp`：正确性覆盖空数组、单元素、有序、逆序、重复、随机、大数组，小数组手写期望、大数组用 `std::sort` 算；再对比基础插入排序和二分插入排序在随机、有序、逆序数组上的比较次数，说明二分优化的是查找比较、没有改变移动次数。`Makefile` 写好 `make`、`make test`、`make clean`。

### AI 做的事情

1. 新建 `code/InsertSort_ext.h`（题面 `InsertSort.h` 保持逐字不动）：
   - `extern long long InsertCompareCount;`（元素比较次数）、`extern long long InsertMoveCount;`（元素移动次数，右移和落位都算）。
   - `void BinaryInsertSort(std::vector<int>& arr);`
   - 两个计数器两版共用，保证对比实验同一口径。
2. 改 `code/InsertSort.cpp`：
   - 定义两个计数器；给基础版 `InsertSort` 补上计数：内层每次比较 `++InsertCompareCount`，右移 `++InsertMoveCount`，最后落位 `++InsertMoveCount`；循环因 `j<0` 退出时不补计比较（那是越界判断不是元素比较），因 `arr[j] <= base` 停下时补记一次（这次确实比较了）。
   - `BinaryInsertSort`：对每个 `i`，在 `[0, i)` 上二分，区间取**半开 `[lo, hi)`**，`hi` 初值 `i`；`if (arr[mid] <= base) lo = mid + 1; else hi = mid;` → 结束时 `lo` 是**第一个 `> base` 的位置**（`upper_bound` 语义）。然后 `[lo, i)` 整体右移一格（`for (k = i; k > lo; --k) arr[k] = arr[k-1]`），`arr[lo] = base`。
3. 写 `code/test.cpp`：
   - `CheckCase`：小数组手写期望，基础版、二分版各验一次，再加 `[basic==binary]`。
   - `CheckLarge`：`std::sort` 作预言机（n=100000 随机、n=50000 大量重复）。
   - `CheckStability`：把 `(key, 原始下标)` 编码成一个 int（`key*4096 + idx`），排序后检查同 key 组内原始下标严格递增；同时验两版结果一致。
   - `CostOf`：清零计数器后单独跑一版，取 `(比较, 移动)`；`RunComparison` 在随机/有序/逆序（n=2000）上对比并断言 `moves` 相等。
4. 写 `Makefile`（与前面三个任务同风格，`DEPS` 含 `InsertSort_ext.h`）。

### 遇到的问题

1. **断言写错导致 1 个 FAIL**：最初把所有场景都断言成"二分比较次数 ≤ 基础版"，但**有序**数据上基础版内层第一次比较就停（提前终止），共约 n−1 次比较；二分版每轮固定做 ⌈log₂i⌉ 次，合计约 n·log n 次，反而更多（实测 1999 vs 17964）。这不是 bug，是插入排序"自适应"特性的体现。
   - **处理**：改成如实断言——有序场景断言 `binary > basic` 并在输出里解释"基础版提前终止、二分固定 log 次"；随机/逆序断言 `binary < basic`。全部 46 项通过。

### 测试结果

- **46/46 全 PASS**：小数组 10 组 × 3 项（基础/二分/一致），大数组 2 组 × 2 项，稳定性 3 组 × 2 项，对比 3 组 × 2 项。
- 比较/移动次数对比（n=2000）：

  | 输入 | 基础 比较 | 二分 比较 | 基础 移动 | 二分 移动 |
  | --- | --- | --- | --- | --- |
  | 随机 | 1,022,991 | **19,166**（约 53× 少） | 1,022,996 | 1,022,996（相同） |
  | 有序 | **1,999** | 17,964（约 9× 多） | 1,999 | 1,999（相同） |
  | 逆序 | 1,999,000 | **19,953**（约 100× 少） | 2,000,999 | 2,000,999（相同） |

  结论：二分插入把"查找比较"从 O(n²) 降到 O(n log n)，**移动次数逐项完全相同**（搬运量是 O(n²) 逆序对，二分管不到）；随机/逆序比较次数大降，但有序数据上基础版可提前终止、比较反而更少——所以二分插入只适合"比较昂贵、数据较乱"的场景。
- 验证：零警告；二次 `make` 输出 `Nothing to be done`；`make clean` 删净 `build/`；无绝对路径。

### InsertSort 最终文件结构
```
MyLab/three_baseline/sort/InsertSort/
├── Makefile
└── code/
    ├── InsertSort.h          (与题面逐字一致)
    ├── InsertSort_ext.h      (扩展：二分插入 / 比较与移动计数)
    ├── InsertSort.cpp
    └── test.cpp
```

---

## 阶段 10：SequentialSearch 顺序查找 + 哨兵查找 + 测试 + Makefile

### 用户 prompt

读 `src/Search/Baseline/src/StaticSearch/SequentialSearch` 下的 `README.md` 和 `search.h`。接口在 `namespace yatds::search::sequential` 里，`SearchResult` 有 `found`、`index`、`comparisons` 三个字段，两个函数 `SequentialSearch` 和 `SentinelSequentialSearch`。在 `MyLab/three_baseline/search/SequentialSearch/code` 里写实现，头文件照抄不改。

`SequentialSearch` 从表头逐个比较，找到返回下标，找不到返回 false。`SentinelSequentialSearch` 不能在传入的 const vector 上直接改，先拷贝一份，把 0 号位放成 key，从表尾往头扫；扫到就停。注意停在 0 号时要区分是原数组 0 号本来就是 key，还是哨兵，不能把哨兵当成命中。`comparisons` 如实累计关键字比较次数。

写 `test.cpp`：正确性覆盖空、单元素、首尾、不存在、重复元素；小数组手算比较次数对拍两种查找；大数组对比两种查找的平均比较次数，并说明哨兵省掉的是每次循环的边界判断，如果 comparisons 只统计关键字比较，两者的关键字比较次数会接近，报告里会单独分析这一点。`Makefile` 写好 `make`、`make test`、`make clean`。

### AI 做的事情

1. 头文件 `search.h`：直接 `cp` 题面原文件（连末尾换行都一致，`diff` 无输出）。注意题面 README 里写的是 `int SequentialSearch(vector<int>&, int)` 返回下标，而 `search.h` 是 `SearchResult` 结构体版本——**以 `search.h` 为准**，README 的任务描述只作思路参考。
2. 实现 `search.cpp`：
   - **SequentialSearch**：`for i in [0,n)`，每轮先 `++comparisons` 再比 `data[i]==key`，命中返回 `{found=true,index=i}`；空表 0 次比较。
   - **SentinelSequentialSearch**：
     - 空表直接返回未命中（0 次比较，没法放哨兵）。
     - **先**记 `origZeroIsKey = (data[0] == key)`，再拷贝 `buf = data`、`buf[0] = key`（不改入参）。
     - `i` 从 `n-1` 向 0 扫，每轮只 `++comparisons` + `if(buf[i]==key) break`（无越界判断）。
     - 停下后：`i>0` → 真实命中下标 `i`；`i==0` 且 `origZeroIsKey` → 真实命中下标 0；`i==0` 且非原命中 → 只是撞哨兵，`found` 保持 false。**比较次数照常算上撞哨兵那一次**（那也是一次真实的关键字比较）。
3. 写 `test.cpp`：
   - 小数组：11 组用例，每组对两种算法分别核对 `found/index/comparisons` 三字段的**手算期望**（含命中位置对应的 seq 比较 `p+1`、sentinel 比较 `n-last`）。
   - 随机对拍：3000 组（n<30，含重复/负数），与**独立参考模型**（不是被测代码）比对命中与否、`index` 处值、比较次数。
   - 大数组重复元素：n=50000、2000 次查询，只校验命中正确 + 下标处值正确（重复下两版命中不同副本是允许的）。
   - 大数组平均比较：n=100000 随机排列、2000 次命中查询 + 2000 次未命中查询，打印两版平均关键字比较并断言"接近"与"未命中都恰为 n"。

### 遇到的问题

- 无编译警告、无逻辑错误，首次 `make test` 即 26/26 全过。
- 一个**设计取舍**写进了测试与输出：重复元素下 `SequentialSearch` 命中**第一个**副本、`SentinelSequentialSearch` 从尾扫命中**最后一个**副本（例如 `[3,3,7,3]` 查 3：基础 index=0/1 次，哨兵 index=3/1 次）。两者都满足"`index` 处值==key"，测试不锁定具体副本，只校验该性质与比较次数。

### 测试结果

- **26/26 全 PASS**。
- 大数组平均关键字比较次数（n=100000，各 2000 次查询）：

  | 场景 | 顺序查找 | 哨兵查找 | 理论 |
  | --- | --- | --- | --- |
  | 命中 | 50309.7 | 49691.3 | (n+1)/2 = 50000.5 |
  | 未命中 | 100000 | 100000 | n = 100000 |

  结论：**只统计关键字比较时，两版几乎相同**（命中都在 (n+1)/2 附近，差异只是命中副本不同带来的抽样波动）。哨兵真正省的是每轮循环的**边界判断**（基础版每轮 2 次条件、哨兵每轮 1 次），而不是关键字比较次数——报告里会单独就"总条件判断 vs 关键字比较"做分析。
- 验证：零警告；二次 `make` 输出 `Nothing to be done`；`make clean` 删净；无绝对路径。

### SequentialSearch 最终文件结构
```
MyLab/three_baseline/search/SequentialSearch/
├── Makefile
└── code/
    ├── search.h      (与题面逐字一致)
    ├── search.cpp
    └── test.cpp
```

---

## 阶段 11：IndexedSequentialSearch 索引顺序表（分块）查找 + 测试 + Makefile

### 用户 prompt

读 `src/Search/Baseline/src/StaticSearch/IndexedSequentialSearch` 下的 `README.md` 和 `indexed_sequential_search.h`。接口是 `namespace yatds::search::indexed` 里的 `IndexedSequentialTable` 类，构造函数接收有序数组和 `block_size`，`Search` 返回 `SearchResult`。在 `MyLab/three_baseline/search/IndexedSequentialSearch/code` 里实现构造函数和 `Search`，头文件不改。

构造时按 `block_size` 分块，每块记录最大关键字、起始位置、块长度；`Search` 先在索引表里顺序查找定位目标所在块，再在块内顺序比较，`comparisons` 累计索引比较和块内比较的次数。注意边界：空数组、`block_size` 为 0 或大于数组长度、最后一块不足 `block_size`、`key` 大于所有块的最大值、重复元素。

写 `test.cpp`：正确性覆盖上述边界和普通命中/未命中；手算小数组的比较次数对拍；再对同一个有序数组试不同 `block_size`（比如 4、8、16、32、64），统计平均比较次数，观察块大小接近 `sqrt(n)` 时是不是比较划算。`Makefile` 写好 `make`、`make test`、`make clean`。

### AI 做的事情

1. 头文件：`cp` 题面原文件，`diff` 无输出（逐字节一致）。类里已有 `data_`、`index_` 和私有 `IndexEntry{max_key,start,length}`，只实现构造与 `Search`，不改声明。
2. 构造函数：
   - `data_ = data`；空表直接返回，索引表为空。
   - **`block_size == 0` 视作"整表一块"**（否则无法切块，且不能死循环）；`block_size > n` 自然只切一块。
   - `for (start = 0; start < n; start += block_size)`，`end = min(start+block_size, n)`，`length = end-start` —— **最后一块不足 `block_size` 时按实际长度记**。
   - `max_key` 用**块内扫描求最大值**，而不是取块尾。题面要求"块内无序也可用"，扫描才能覆盖。
3. `Search`：
   - 第一步顺序扫索引表，`++comparisons` 后判 `index_[i].max_key >= key`，**第一个满足的块**就是候选块（`>=` 而非 `>`：等值元素在该块）。
   - 若扫完都没有 `max_key >= key`（含索引为空），直接返回未命中——这就是"`key` 大于所有块最大值"的情况。
   - 第二步块内从 `start` 顺序比较 `length` 次上限，命中即返回；`comparisons` 两类比较合并在同一个字段累计。
   - 重复元素：块内顺序扫描返回**该块内第一个**匹配。
4. `test.cpp`：
   - `CheckCase`：手算 `found/index/comparisons` 三字段，覆盖空表、单元素（命中/区间内未命中/超过最大值）、`block_size=0`、`block_size>n`、题面样例 6 元素（首/块内空隙未命中/命中/第三块/尾/超上界）、最后一块不足（5 元素块大小 2）、重复元素、**块内无序**（构造时扫描求 max 才正确）。
   - 随机正确性：n ∈ {0,1,2,5,17,40,97} × block_size ∈ {0,1,2,3,4,8,16,1000}，各 50 个随机 key，用 `std::lower_bound` 校验"命中判断 + 下标是首个匹配"。
   - 块大小扫描：n=1024，`0..n-1`，逐个查全部 n 个元素，块大小 4/8/16/32/64，打印平均比较次数与理论值 `(b+1)/2+(s+1)/2`，断言最小值落在 `sqrt(n)=32`。

### 遇到的问题

1. **1 个编译警告**：`test.cpp` 里 `Join()` 定义但未使用（`-Wunused-function`，手算用例直接把数字打进 detail，用不到 Join）。删除该函数后零警告。
2. **手算写错 1 处**：`block-inner-unordered-miss`（`{1,5,3|8,6,9|12,10,15}`，`block=3`，查 7）一开始写成 4 次比较。实际是：索引 1 次（块1 max=5 < 7）→ 2 次（块2 max=9 ≥ 7，定位）→ 块内 3 次（8、6、9 都不等于 7），共 **5** 次。改成 5 后通过。

### 测试结果

- **22/22 全 PASS**（19 项手算 + 1 项随机正确性 + 2 项块大小扫描断言）。
- 块大小扫描（n=1024，查全部 1024 个元素）：

  | block_size | 块数 b | 平均比较次数 | 理论 (b+1)/2+(s+1)/2 |
  | --- | --- | --- | --- |
  | 4 | 256 | 131 | 131 |
  | 8 | 128 | 69 | 69 |
  | 16 | 64 | 41 | 41 |
  | **32** | **32** | **33** | 33 |
  | 64 | 16 | 41 | 41 |

  实测与理论**完全吻合**，最小值出现在 `block_size = 32 = sqrt(1024)`（33 次），两侧 16 / 64 都是 41 次——印证分块查找最优块大小是 `sqrt(n)`，此时 ASL ≈ `sqrt(n)+1`，介于顺序查找 O(n) 与二分查找 O(log n) 之间。
- 验证：零警告；二次 `make` 输出 `Nothing to be done`；`make clean` 删净；无绝对路径。

### IndexedSequentialSearch 最终文件结构
```
MyLab/three_baseline/search/IndexedSequentialSearch/
├── Makefile
└── code/
    ├── indexed_sequential_search.h   (与题面逐字一致)
    ├── indexed_sequential_search.cpp
    └── test.cpp
```

---

## 待办（后续阶段）
- [ ] 三个任务基础版 + 扩展 + 测试 + Makefile 均已就绪；如需补左/右边界、插入点（README 的二分变体）再加。
- [ ] 用户若要求，可整理三个任务的实验报告素材（含本日志的对比数据）。
- [x] 第二批：`sort/` 与 `search/` 下再补三个任务（共六个）。InsertSort（阶段 8/9）、SequentialSearch（阶段 10）、IndexedSequentialSearch（阶段 11）**全部完成**。至此 Sort 三个（QuickSort、MergeSort、InsertSort）+ Search 三个（OrderedSearch、SequentialSearch、IndexedSequentialSearch）共六个。
  - 待办：旧的三个（QuickSort/MergeSort/OrderedSearch）在 `three_baseline/` 根下，新的三个在 `sort/`、`search/` 子目录下；若要求统一目录结构，可把旧三个迁进对应子目录或加说明。
- [ ] 仓库根目录另有一份 `three_baseline/` 重复副本（untracked，与 `MyLab/three_baseline/` 内容相同，仅差 `评分标准.png`），已提醒用户，待确认后删除。