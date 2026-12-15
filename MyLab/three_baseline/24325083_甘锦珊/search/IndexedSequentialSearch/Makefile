# IndexedSequentialSearch —— 索引顺序表（分块）查找
#
#   make        编译 build/testIndexedSequentialSearch$(EXEEXT)
#   make test   编译并运行正确性 + 手算比较次数 + 块大小扫描测试
#   make clean  删除 build/ 目录
#
# 跨平台约定：
#   - 目标名带 $(EXEEXT)，Windows 下是 .exe；
#   - Windows 分支静态链接（-static -s），绕开 conda 等环境里旧 libstdc++ 的冲突；
#   - 每条 recipe 只写一条命令，不用 shell 循环、变量或 &&（cmd.exe 不支持）；
#   - 建目录用 Python 的 os.makedirs，删目录用 shutil.rmtree，cmd 与 sh 行为一致；
#   - build/ 作为 order-only 依赖：目录时间戳变化不会触发重新编译。

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -g

ifeq ($(OS),Windows_NT)
EXEEXT  := .exe
PYTHON  ?= python
LDFLAGS += -static -s
else
EXEEXT  :=
PYTHON  ?= python3
endif

BUILD  := build
TARGET := $(BUILD)/testIndexedSequentialSearch$(EXEEXT)
SRCS   := code/indexed_sequential_search.cpp code/test.cpp
DEPS   := code/indexed_sequential_search.h

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(SRCS) $(DEPS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $(SRCS)

$(BUILD):
	$(PYTHON) -c "import os; os.makedirs('$(BUILD)', exist_ok=True)"

test: $(TARGET)
	$(TARGET)

clean:
	$(PYTHON) -c "import shutil, os; shutil.rmtree('$(BUILD)') if os.path.isdir('$(BUILD)') else None"