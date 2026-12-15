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

## 待办（后续阶段）
- [ ] 三个任务基础版 + 扩展 + 测试 + Makefile 均已就绪；如需补左/右边界、插入点（README 的二分变体）再加。
- [ ] 用户若要求，可整理三个任务的实验报告素材（含本日志的对比数据）。