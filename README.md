# SpMV/CSR 稀疏矩阵向量乘 CPU 优化（课程项目 · 核心仓库）

- 课程：《计算机组成与体系结构》期末项目（**题目五 · SpMV/CSR 子题**，学习通精确子编号以课程平台为准，暂记 #5）
- 组长：石婷萱（学号 2024141530095），单人组队
- 仓库性质：**核心仓库（代码 + commit 历史）**，public，地址 <https://github.com/SHItx1717/spmv-csr>
- Fork 关系：本仓库在 GitHub 上 **fork 自** <https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5>（页面显示 “forked from …”），
  在 fork 基础上以**自研 CSR/OpenMP 实现**为主线（CSR 读取器 + 串行 / OpenMP / 优化内核 + 基准脚本），完整 commit 历史见 `master` 分支。

> 说明：本仓库既是课程要求的**核心仓库**，也是上游基准的个人 fork（fork 关系在仓库创建时建立，与分支内容无关）；
> 本地另配置 `upstream` remote 指向原始上游以便溯源（见第 2 节）。早期独立备份仓库 `SHItx1717/spmv-csr-self` 仅为改造前留档，**核心以本仓库为准**。

## 1. 项目简介

稀疏矩阵向量乘（Sparse Matrix-Vector Multiplication, SpMV）计算 \(y=Ax\)，是科学计算、有限元、
图计算与稀疏迭代求解器（CG / GMRES 等）中的基础内核。本项目以 **CSR（Compressed Sparse Row）** 格式为基线，
在真实笔记本 CPU 上完成串行基线、朴素 OpenMP 基线与两版优化（串行 4 路累加器、OpenMP 静态行块调度 + 行内累加），
使用 SuiteSparse Matrix Collection 的 6 个真实矩阵统一测量耗时、GFLOPS、理论最小流量带宽与加速比，
并与 Roofline / 缓存 / CPI 等课程模型对照。

## 2. 仓库与上游关系

| 角色 | 地址 | 说明 |
|---|---|---|
| 上游原始仓库（fork 来源） | <https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5> | MIT License，CSR5 跨平台 SpMV 学术基准（ICS'15），含 CPU AVX2 版本 |
| **核心仓库（本仓库，即上游 fork）** | <https://github.com/SHItx1717/spmv-csr> | GitHub 上 fork=True、parent 为上述上游；自研代码与完整 commit 历史在 `master`；`origin` 指向本仓库，`upstream` 指向原始上游 |
| 资料仓库（文档 / 报告 / 日志） | <https://github.com/SHItx1717/spmv-csr-docs> | 报告 PDF/LaTeX/Markdown、环境记录、数据许可、实验日志 |
| 改造前独立备份（非核心） | <https://github.com/SHItx1717/spmv-csr-self> | 由原独立核心仓库改名保留的备份，仅作历史留档，评分以 `spmv-csr` 为准 |
| 向上游 PR | 无 | 当前为自研实现，尚未向上游提交 PR（可选加分项；上游近年维护不活跃） |

本地 remote 配置（`origin` 为本 fork，`upstream` 为原始上游）：

```powershell
git remote add origin https://github.com/SHItx1717/spmv-csr.git
git remote add upstream https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5.git
git fetch upstream   # 可选：同步上游 CSR5 原始代码
```

## 3. 目录结构

```
spmv-csr/
├── README.md                 # 本文件：环境、构建、运行、口径、结果
├── .gitignore                # 忽略 build/、.venv/、data/ 大文件（白名单 README/sources）
├── src/
│   ├── csr.hpp / csr.cpp     # CSR 结构、Matrix Market 读取、随机矩阵、serial/omp/优化内核、误差校验
│   └── benchmark.cpp         # 基准主程序：预热、重复计时、统计、CSV 输出、正确性校验
├── scripts/
│   ├── build.ps1             # 用 MSYS2 UCRT64 GCC 编译
│   ├── download_matrices.ps1# 下载并解压 6 个 SuiteSparse 矩阵
│   ├── run_bench.ps1         # 单矩阵 / 随机矩阵基准（封装 exe）
│   ├── run_all_bench.ps1     # 正式基线：serial + omp(dynamic,1) × 1/2/4/8/16
│   ├── run_opt_bench.ps1     # 正式优化：serial_unroll + omp_static × 1/2/4/8/16
│   └── make_figures.py       # 合并两份 CSV、去重取最快、算加速比并绘制 4 张图
├── data/                     # 矩阵大文件不入库；仅 README.md 与 sources.md 入库
│   ├── README.md
│   └── sources.md            # 6 个矩阵的出处、URL、CC-BY 4.0 许可登记
└── results/                  # 原始计时 CSV（入库）+ summary.csv + figures/ 四张图
```

## 4. 环境要求

- OS：Windows 11 家庭中文版 10.0.26100（64 位）；
- 编译器：MSYS2 UCRT64 GCC 15.2.0（`E:\msys64\ucrt64\bin\g++.exe`），支持 OpenMP（`omp_get_max_threads()`=16）；
- CPU：12th Gen Intel Core i5-1240P（4P + 8E 混合架构，12 核 16 线程，支持 AVX2），16 GB 内存，无独立 GPU；
- 脚本：PowerShell 7（`pwsh`）；绘图：Python 3.13 + matplotlib 3.11 / pandas 3.1（项目内 `.venv`）；
- 无需 CMake，直接调用 g++。

> 复现者若使用其他 CPU / OS，需在报告“实验设置”中记录差异；`-march=native` 会按本机指令集编译。

## 5. 快速复现

```powershell
# 0) 克隆（含资料仓库可另克隆 spmv-csr-docs）
git clone https://github.com/SHItx1717/spmv-csr.git
cd spmv-csr

# 1) 编译（生成 build/spmv_bench.exe）
pwsh -File scripts/build.ps1

# 2) 下载 6 个真实矩阵到 data/（大文件不入库；直连失败时脚本/代理见 data/sources.md）
pwsh -File scripts/download_matrices.ps1

# 3) 正式基线：serial + 朴素 omp(dynamic,1)，warmup10 / repeat30
pwsh -File scripts/run_all_bench.ps1

# 4) 正式优化：serial_unroll + omp_static，warmup10 / repeat30
pwsh -File scripts/run_opt_bench.ps1

# 5) 汇总 CSV 并绘图（首次需建虚拟环境并装依赖）
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install matplotlib pandas
.\.venv\Scripts\python.exe scripts/make_figures.py
```

也可直接运行可执行文件（参数以 `benchmark.cpp` 为准）：

```powershell
# 真实矩阵（注意 .mtx 为嵌套路径，且一律用相对路径，规避中文绝对路径编码问题）
.\build\spmv_bench.exe --mtx data/bcsstk18/bcsstk18/bcsstk18.mtx `
  --name bcsstk18 --impl omp_static --threads 16 `
  --warmup 10 --repeat 30 --out results/manual.csv

# 内置随机矩阵冒烟（不依赖下载）
.\build\spmv_bench.exe --rows 20000 --cols 20000 --nnz-per-row 10 `
  --impl both --threads 16 --warmup 2 --repeat 5 --out results/smoke.csv
```

常用 CLI 参数：`--mtx`（矩阵路径）、`--name`、`--impl`（serial / omp / omp_static / serial_unroll / both / all）、
`--threads`、`--warmup`、`--repeat`、`--out`（CSV 追加）。

## 6. 测量口径（与报告一致）

- **耗时**：每个配置 warmup=10 次、repeat=30 次，计时仅包裹正式 repeat 调用（不含读取与校验），报告取 30 次均值（CSV 另存 min/max/std）；
- **GFLOPS**：\(2\cdot\mathrm{nnz}/t\)（每个非零元计 1 次乘 + 1 次加）；
- **带宽（理论最小流量口径，保守估计）**：
  \[
  \mathrm{BW}=\frac{\mathrm{nnz}\cdot12+(\mathrm{rows}+1)\cdot4+\mathrm{rows}\cdot8}{t}
  \]
  （`values` 8B + `col_idx` 4B 每非零元，`row_ptr` 4B/行，输出 `y` 8B/行）；该值不含随机访存缓存未命中带来的额外 DRAM 流量；
- **正确性**：每个非串行实现与朴素串行参考逐元素比较最大相对误差，正式结果均 \(\le 7.2\times10^{-7}\)；
- **调度**：基线 `spmv_omp` 用 `schedule(dynamic,1)`；优化版 `omp_static` 用 `schedule(static)` 行块均分并在每行内复用 4 路累加器；
- **加速比**：同一矩阵、同一输入、同一编译 flags 下，朴素串行平均耗时 / 该配置平均耗时；
- **线程扫描**：OpenMP 取 1/2/4/8/16，串行固定单线程。

## 7. 正式结果摘要（均值，warmup10/repeat30）

| 矩阵 | 朴素串行 (ms) | 最佳配置 | 最佳耗时 (ms) | GFLOPS | 带宽 (GB/s) | 加速比 |
|---|---:|---|---:|---:|---:|---:|
| bcsstk18  | 0.2354 | OMP静态 t=2  | 0.1069 | 2.79 | 18.08 | **2.20×** |
| bcsstk30  | 2.1594 | OMP静态 t=16 | 0.6241 | 6.55 | 39.85 | **3.46×** |
| bcsstk31  | 1.1337 | OMP静态 t=4  | 0.3288 | 7.19 | 44.42 | **3.45×** |
| bcsstk32  | 2.0072 | OMP静态 t=16 | 0.6563 | 6.14 | 37.66 | **3.06×** |
| cfd1      | 2.1573 | OMP静态 t=16 | 0.5421 | 6.75 | 42.04 | **3.98×** |
| af_shell1 | 18.3404| OMP静态 t=16 | 5.2025 | 6.76 | 41.73 | **3.53×** |

完整数据见 `results/bench_all_20261217_123927.csv`、`results/bench_opt_20261217_125100.csv` 与 `results/summary.csv`，
图表见 `results/figures/`（加速比、线程扩展、GFLOPS/带宽、Roofline）。

## 8. 提交规范与开发记录

- 分阶段提交：初始化 → 冒烟 → 下载脚本 → 基线正式基准 → 优化代码 → 优化基准 → 图表，commit message 说明改动与验证方式；
- `results/` 下原始 CSV 与图表随仓库提交；`build/`、`.venv/` 与大型矩阵不入库；
- 三仓库（核心 / 资料 / 上游 fork）在评分结束前保持 **public**，评分结束后方可转私有；
- 报告正文与 PDF 在资料仓库 `spmv-csr-docs/report/`，六部分结构与课程模板一致。

## 9. 后续工作（当前未完成，如实列出）

- [ ] 硬件性能计数器（perf / PCM / VTune）测量真实 DRAM 流量、缓存命中率与 CPI；
- [ ] AVX2 gather 内联向量化与矩阵重排序（Cuthill–McKee / 按列重排）改善 `x` 访问局部性；
- [ ] 线程亲和绑定（`OMP_PROC_BIND` / `OMP_PLACES`）以稳定混合 P/E 核调度；
- [ ] 补充非对称、行宽高度不均的图矩阵（如 cage12）检验负载均衡；
- [ ] float 混合精度压缩以减半带宽；
- [ ] 向上游提交低风险改进 PR（可选，争取 +10%；当前 PR 为“无”）。
