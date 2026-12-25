# Search Project —— 校园资料检索系统 + 多类查找结构性能横向对比
#
#   make / mingw32-make    编译 build/search_project$(EXEEXT)
#   make test              编译并运行 build/test$(EXEEXT)（C++ 自测程序）
#   make bench             运行完整性能测评，写出 result/benchmark.csv 与 benchmark.md
#   make clean             删除 build/
#   运行：./build/search_project       交互菜单（校园资料检索 + 性能横向对比）
#         ./build/search_project <路径> 指定数据文件
#         ./build/search_project --dump-system
#         ./build/search_project --benchmark [--result-dir <目录>]
#
# 跨平台约定：
#   - C++17，警告全开（-Wall -Wextra -Wpedantic），要求零警告；
#   - 目标名带 $(EXEEXT)，Windows 下为 .exe，Makefile 用同一个名字记账；
#   - Windows 分支加 -static -s，静态链接 C++ 运行时；
#   - 每条 recipe 只写一条命令，不用 shell 循环、变量或 &&（cmd.exe 不支持）；
#   - 建目录用 Python 的 os.makedirs，删目录用 shutil.rmtree，
#     Windows 与 POSIX 下行为一致。

ifeq ($(OS),Windows_NT)
EXEEXT  := .exe
LDFLAGS += -static -s
PYTHON  := python
else
EXEEXT  :=
PYTHON  := python3
endif

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -g
CPPFLAGS += -Icode -Icode/dynamic -Icode/static/sequential -Icode/static/ordered -Icode/static/indexed

BUILD       := build
TARGET      := $(BUILD)/search_project$(EXEEXT)
TEST_TARGET := $(BUILD)/test$(EXEEXT)

# 三个复用的静态查找结构（只读，不改动）。
STATIC_SRCS := \
	code/static/sequential/search.cpp \
	code/static/ordered/ordered_search.cpp \
	code/static/indexed/indexed_sequential_search.cpp
STATIC_HDRS := \
	code/static/sequential/search.h \
	code/static/ordered/ordered_search.h \
	code/static/indexed/indexed_sequential_search.h

# 动态查找结构的实现（项目副本）。
DYNAMIC_SRCS := \
	code/dynamic/bst_avl.cpp \
	code/dynamic/trie.cpp
DYNAMIC_HDRS := \
	code/dynamic/bst_avl.h \
	code/dynamic/trie.h

SRCS := code/main.cpp code/record.cpp code/data_store.cpp code/retrieval.cpp code/benchmark.cpp $(STATIC_SRCS) $(DYNAMIC_SRCS)
HDRS := code/record.h code/data_store.h code/retrieval.h code/benchmark.h $(STATIC_HDRS) $(DYNAMIC_HDRS)

TEST_SRCS := code/test.cpp code/record.cpp code/data_store.cpp code/retrieval.cpp code/benchmark.cpp $(STATIC_SRCS) $(DYNAMIC_SRCS)
TEST_HDRS := code/record.h code/data_store.h code/retrieval.h code/benchmark.h $(STATIC_HDRS) $(DYNAMIC_HDRS)

.PHONY: all test bench clean

all: $(TARGET)

# 用 Python 建目录，不用 mkdir -p（cmd.exe 会把 -p 当成目录名）。
$(BUILD):
	$(PYTHON) -c "import os; os.makedirs('$(BUILD)', exist_ok=True)"

# 目录用 order-only 依赖：目录时间戳变化不会触发重编。
$(TARGET): $(SRCS) $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -o $@ $(SRCS) $(LDFLAGS)

$(TEST_TARGET): $(TEST_SRCS) $(TEST_HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -o $@ $(TEST_SRCS) $(LDFLAGS)

# test 是 C++ 自测程序：逐项打印 PASS/FAIL，全部通过返回 0，失败返回非零。
test: $(TEST_TARGET)
	$(TEST_TARGET)

# bench 用主程序直接跑完整测评（静态结构 + BST/AVL + Trie），结果写到 result/。
bench: $(TARGET)
	$(TARGET) --benchmark

clean:
	$(PYTHON) -c "import shutil; shutil.rmtree('$(BUILD)', ignore_errors=True)"
