# SpMV/CSR 跨平台构建（Linux / macOS / Windows MSYS2-UCRT64）
# 用法：
#   make                  # 编译全部可执行文件到 build/
#   make test             # 运行单元测试，输出存档 results/test_output.txt
#   make figures          # 由 results/*.csv 生成汇总与图表（需 Python + matplotlib/pandas）
#   make clean            # 删除 build/
# 说明：Windows 下请用 MSYS2 UCRT64 环境的 bash 运行 make；若 python3 不在 PATH，
#       可显式指定：make figures PYTHON=.venv/Scripts/python.exe
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O3 -march=native -fopenmp -Wall -Wextra
CPPFLAGS ?= -I src
BUILD ?= build
PYTHON ?= python3

ifeq ($(OS),Windows_NT)
EXE := .exe
else
EXE :=
endif

BENCH := $(BUILD)/spmv_bench$(EXE)
TEST  := $(BUILD)/test_csr$(EXE)
BW    := $(BUILD)/bandwidth_bench$(EXE)
SCHED := $(BUILD)/schedule_bench$(EXE)
ACC   := $(BUILD)/f32_accuracy$(EXE)

.PHONY: all test figures clean

all: $(BENCH) $(TEST) $(BW) $(SCHED) $(ACC)

$(BUILD):
	mkdir -p $(BUILD)

$(BENCH): src/benchmark.cpp src/csr.cpp src/csr.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) src/benchmark.cpp src/csr.cpp -o $@

$(TEST): tests/test_csr.cpp src/csr.cpp src/csr.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) tests/test_csr.cpp src/csr.cpp -o $@

$(BW): tools/bandwidth_bench.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) tools/bandwidth_bench.cpp -o $@

$(SCHED): tools/schedule_bench.cpp src/csr.cpp src/csr.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) tools/schedule_bench.cpp src/csr.cpp -o $@

$(ACC): tools/f32_accuracy.cpp src/csr.cpp src/csr.hpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) tools/f32_accuracy.cpp src/csr.cpp -o $@

test: $(TEST)
	./$(TEST) | tee results/test_output.txt

figures:
	$(PYTHON) scripts/make_figures.py

clean:
	rm -rf $(BUILD)