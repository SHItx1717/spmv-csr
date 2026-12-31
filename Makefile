# SpMV/CSR 跨平台构建（Linux / macOS / Windows MSYS2-UCRT64）
# 用法：
#   make                  # 编译全部可执行文件到 build/
#   make test             # 运行单元测试，输出存档 results/test_output.txt
#   make smoke            # 运行随机矩阵冒烟基准到 build/smoke.csv
#   make validate         # smoke + 校验已提交 CSV/图表（scripts/validate_results.py）
#   make check            # 全量构建 + 单元测试 + smoke + 结果校验
#   make figures          # 由 results/*.csv 生成汇总与图表（需 Python + matplotlib/pandas）
#   make clean            # 删除 build/
# 说明：Windows 下请用 MSYS2 UCRT64 环境的 bash 运行 make；若 python3 不在 PATH，
#       可显式指定：make check PYTHON=.venv/Scripts/python.exe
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
SMOKE_CSV ?= $(BUILD)/smoke.csv

.PHONY: all test smoke validate check figures clean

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
	./$(TEST) > results/test_output.txt && cat results/test_output.txt

smoke: $(BENCH) | $(BUILD)
	rm -f $(SMOKE_CSV)
	./$(BENCH) --rows 5000 --cols 5000 --nnz-per-row 10 --impl all --threads 4 --warmup 2 --repeat 3 --out $(SMOKE_CSV)

validate: smoke
	$(PYTHON) scripts/validate_results.py --smoke $(SMOKE_CSV)

check: all test validate

figures:
	$(PYTHON) scripts/make_figures.py

clean:
	rm -rf $(BUILD)