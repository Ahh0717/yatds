# QuickSort —— 快速排序基础版 + 三数取中扩展
#
#   make        编译 build/testQuickSort$(EXEEXT)
#   make test   编译并运行正确性 + 比较次数对比测试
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
TARGET := $(BUILD)/testQuickSort$(EXEEXT)
# QuickSort.h 在 code/ 目录，与 .cpp 同级，直接相对包含。
SRCS   := code/QuickSort.cpp code/test.cpp
DEPS   := code/QuickSort.h code/QuickSort_ext.h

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