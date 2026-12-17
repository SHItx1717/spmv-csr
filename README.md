# SpMV/CSR 稀疏矩阵向量乘 CPU 优化（课程项目核心仓库）

- 课程：《计算机组成与体系结构》课程项目（题目五 · SpMV/CSR 子题，具体编号以学习通为准）
- 组长：石婷萱（2024141530095）
- 仓库性质：**核心仓库**（代码 + commit 历史），最终在 GitHub 上为上游仓库的 public fork。

## 1. 项目简介

稀疏矩阵向量乘（Sparse Matrix-Vector Multiplication, SpMV）是科学计算、有限元、
图计算与稀疏神经网络中的基础算子。本项目以 **CSR（Compressed Sparse Row）** 格式为基线，
在真实 CPU 上完成串行基线与多版本优化（OpenMP 并行、SIMD/向量化、分块与缓存优化等），
使用 SuiteSparse Matrix Collection 的真实矩阵统一测量耗时、GFLOPS、有效带宽与加速比，
并与 Roofline / 缓存与 CPI 等课程模型对照。

## 2. 上游仓库（fork 来源）

- 上游：`weifengliu-ssslab/Benchmark_SpMV_using_CSR5`（MIT License，CSR5 跨平台 SpMV 学术基准，
  含 CPU AVX2 版本，论文 ICS'15）。
- 选择理由：主题与 SpMV/CSR 直接相关、license 清晰（MIT）、公开可访问、含 CPU 实现可作参考。
- 说明：本仓库在 fork 关系下新增独立的 `src/` 优化实现与 `scripts/` 复现脚本；
  上游原始代码保留在其原有目录中，不做破坏性修改。最终 fork URL 与向上游 PR 链接在提交前补全。

## 3. 目录结构

```
spmv-csr/
├── README.md                 # 本文件：环境、构建、运行、口径
├── .gitignore
├── src/
│   ├── csr.hpp / csr.cpp     # CSR 结构、Matrix Market 读取、随机矩阵、串行/OpenMP SpMV
│   └── benchmark.cpp         # 基准主程序：预热、重复计时、统计、CSV 输出、正确性校验
├── scripts/
│   ├── build.ps1             # 用 MSYS2 UCRT64 GCC 编译
│   └── run_bench.ps1         # 一键运行基准并写入 results/
├── data/                     # 矩阵数据（大文件不入库，见 data/README.md）
├── results/                  # 原始计时 CSV（入库，作为报告原始数据）
└── docs/                     # 核心仓库内的开发记录（资料仓库另放文档/日志/报告）
```

## 4. 环境要求

- OS：Windows 11（本机实测 10.0.26100，64 位）；
- 编译器：MSYS2 UCRT64 GCC 15.2.0（`E:\msys64\ucrt64\bin\g++.exe`），支持 OpenMP；
- CPU：12th Gen Intel Core i5-1240P（12 核 16 线程，支持 AVX2），16GB 内存；
- 构建工具：PowerShell 7（`pwsh`）；无需 CMake，直接调用 g++。

> 复现者若使用其他 CPU/OS，需在报告"实验设置"中记录差异；`-march=native` 会按本机指令集编译。

## 5. 构建与运行

```powershell
# 1) 编译（生成 build/spmv_bench.exe）
pwsh -File scripts/build.ps1

# 2) 内置随机矩阵冒烟测试（验证工具链与正确性）
pwsh -File scripts/run_bench.ps1 -Rows 20000 -NnzPerRow 10 -Repeat 5 -Warmup 2 -Threads 16

# 3) 真实矩阵正式基准（先按 data/README.md 下载 .mtx）
pwsh -File scripts/run_bench.ps1 -Mtx data/bcsstk01.mtx -Name bcsstk01 -Repeat 30 -Warmup 10 -Threads 16
```

也可直接运行可执行文件：

```powershell
.\build\spmv_bench.exe --mtx data/bcsstk01.mtx --repeat 30 --warmup 10 --threads 16 --impl both --out results/bench.csv
```

## 6. 测量口径（与报告一致）

- 指标：每次 SpMV 的平均耗时（ms）、最小/最大/标准差、GFLOPS（`2*nnz/time_s`）、
  理论最小流量带宽（`(nnz*(8+4)+(rows+1)*4+rows*8)/time_s`，仅作带宽上界参考）；
- 次数：正式实验预热 10 次、计时重复 30 次，报告均值与标准差；
- 正确性：OpenMP 结果与串行结果逐行比较，输出最大相对误差（应接近浮点舍入误差）；
- 对比：同一矩阵、同一输入、同一编译 flags 下比较串行基线与各优化版本；
  加速比 = 基线平均耗时 / 优化版本平均耗时；
- 线程数：记录 `OMP_NUM_THREADS` 与 `--threads`，i5-1240P 为 P/E 混合架构，
  正式实验固定线程数与调度策略（`schedule(dynamic,1)`），并在报告中说明。

## 7. 开发与提交规范

- 分阶段提交：基线可运行 → OpenMP 版本 → 实验数据 → SIMD/分块优化 → 文档与脚本，
  不一次性提交全部代码；
- 每个优化版本对应独立 commit，commit message 说明改动与验证方式；
- `results/` 下 CSV 为原始数据，随仓库提交；`build/` 与大型矩阵不入库；
- 三仓库均为 public，评分结束后方可转私有。

## 8. 待办（按优先级）

- [ ] 下载并记录 4–6 个 SuiteSparse 矩阵来源与许可（`data/sources.md`）
- [ ] 串行基线 + OpenMP 版本正式基准，生成数据表与图
- [ ] SIMD/向量化与分块/缓存优化版本，逐版 commit
- [ ] 与 Roofline / 缓存 / CPI 模型对照分析
- [ ] GitHub fork 上游、推送核心仓库、补全答题框 URL
- [ ] 向上游提交低风险改进 PR（可选，争取 +10%）
