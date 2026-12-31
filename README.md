# SpMV/CSR 稀疏矩阵向量乘 CPU 优化（课程项目 · 核心仓库）

[![build-and-test](https://github.com/SHItx1717/spmv-csr/actions/workflows/ci.yml/badge.svg)](https://github.com/SHItx1717/spmv-csr/actions/workflows/ci.yml)

- 课程：《计算机组成与体系结构》期末项目（**题目五 · SpMV/CSR 子题**，学习通精确子编号以课程平台为准，暂记 #5）
- 组长：石婷萱（学号 2024141530095），单人组队
- 仓库性质：**核心仓库（代码 + commit 历史）**，public，地址 <https://github.com/SHItx1717/spmv-csr>
- Fork 关系：本仓库在 GitHub 上 **fork 自** <https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5>（页面显示 “forked from …”），
  在 fork 基础上以**自研 CSR/OpenMP 实现**为主线（CSR 读取器 + 串行 / OpenMP / 优化内核 + 基准脚本 + 单元测试 + 带宽/调度微基准），完整 commit 历史见 `master` 分支。

> 说明：本仓库既是课程要求的**核心仓库**，也是上游基准的个人 fork（fork 关系在仓库创建时建立，与分支内容无关）；
> 本地另配置 `upstream` remote 指向原始上游以便溯源（见第 2 节）。早期独立备份仓库 `SHItx1717/spmv-csr-self` 仅为改造前留档，**核心以本仓库为准**。

## 1. 项目简介

稀疏矩阵向量乘（Sparse Matrix-Vector Multiplication, SpMV）计算 \(y=Ax\)，是科学计算、有限元、
图计算与稀疏迭代求解器（CG / GMRES 等）中的基础内核。本项目以 **CSR（Compressed Sparse Row）** 格式为基线，
在真实笔记本 CPU 上完成串行基线、朴素 OpenMP 基线与四版优化（串行 4 路累加器 `serial_unroll`、
OpenMP 静态行块调度 + 行内累加 `omp_static`、guided 调度 + 行内累加 `omp_guided`、float32 量化 `omp_static_f32`），
使用 SuiteSparse Matrix Collection 的 6 个真实矩阵统一测量耗时、GFLOPS、理论最小流量带宽与加速比，
并与 Roofline / 缓存 / CPI 等课程模型对照。

此外还包含五项加固/进阶实验：

- **自动化正确性单元测试**（`tests/`，77 项断言，不依赖第三方框架，覆盖 MTX 错误路径与边界用例）；
- **可复现与结果校验**：`make check` 一键串起构建、单元测试、随机矩阵冒烟与结果校验；`scripts/validate_results.py` 校验汇总 CSV 字段、数值公式与图表完整性；`data/checksums.sha256` + `scripts/verify_data.ps1` 校验矩阵归档与解压后 `.mtx` 的 SHA256；
- **STREAM 风格实测内存带宽微基准**（`tools/bandwidth_bench.cpp`，copy/scale/add/triad × 线程扫描）；
- **OpenMP 调度策略对比实验**（`tools/schedule_bench.cpp`，同一朴素内核仅改变 static/dynamic/guided）；
- **P2 扩展**：同一时段 A/B 对比 `omp_static` / `omp_guided` / `omp_static_f32`（`scripts/run_p2_bench.ps1`），
  以及 float32 在“全 1 右端向量”与“固定种子随机右端向量”下的精度分析（`tools/f32_accuracy.cpp`）。

构建方式：Windows PowerShell 脚本（`scripts/*.ps1`）或跨平台 `Makefile`（Linux / macOS / MSYS2-UCRT64），
项目以 MIT License 发布（见 `LICENSE`）。

## 2. 仓库与上游关系

| 角色 | 地址 | 说明 |
|---|---|---|
| 上游原始仓库（fork 来源） | <https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5> | MIT License，CSR5 跨平台 SpMV 学术基准（ICS'15），含 CPU AVX2 版本 |
| **核心仓库（本仓库，即上游 fork）** | <https://github.com/SHItx1717/spmv-csr> | GitHub 上 fork=True、parent 为上述上游；自研代码与完整 commit 历史在 `master`；`origin` 指向本仓库，`upstream` 指向原始上游 |
| 资料仓库（文档 / 报告 / 日志） | <https://github.com/SHItx1717/spmv-csr-docs> | 报告 PDF/LaTeX/Markdown、环境记录、数据许可、实验日志 |
| 改造前独立备份（非核心） | <https://github.com/SHItx1717/spmv-csr-self> | 由原独立核心仓库改名保留的备份，仅作历史留档，评分以 `spmv-csr` 为准 |
| 向 fork 来源上游（CSR5）PR | [PR #14](https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5/pull/14) | 2026-12-31 提交（目前 open，待维护者审核）：在分支 `add-example-matrix` 新增根目录 `example.mtx` 示例矩阵、更新各版本 README 运行路径并修正 “Knights Landing” 拼写，回应上游 issue #2；本机用 CMake + GCC + OpenMP 编译并运行 `./spmv ../example.mtx`，输出 `Check... PASS!` |
| 同域开源贡献（**非** fork 来源） | [ddemidov/amgcl#327](https://github.com/ddemidov/amgcl/pull/327) | OpenMP 构建开关修复（issue #235），2026-12-17 提交并于当日（UTC 18:34）被维护者 ddemidov 合并（merge commit `f741c2c`，1 文件 +14/−8）；是否计入课程“PR 被上游合并”加分以教师评阅口径为准 |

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
├── LICENSE                   # MIT License
├── Makefile                  # 跨平台构建（Linux / macOS / Windows MSYS2-UCRT64）
├── requirements.txt          # 绘图依赖版本（matplotlib / pandas / numpy）
├── .github/workflows/ci.yml  # GitHub Actions：Linux GCC+OpenMP 上运行 make check（构建/77 项测试/冒烟/结果校验）
├── .gitignore                # 忽略 build/、.venv/、data/ 大文件（白名单 README/sources/checksums.sha256）
├── src/
│   ├── csr.hpp / csr.cpp     # CSR 结构、Matrix Market 读取、随机矩阵、serial/omp/优化/float32 内核、误差校验
│   └── benchmark.cpp         # 基准主程序：预热、重复计时、统计、CSV 输出、正确性校验
├── tests/
│   └── test_csr.cpp          # 单元测试：MTX 解析/错误路径/对称展开/合并/pattern、手算 SpMV、各内核一致性与边界（77 断言）
├── tools/
│   ├── bandwidth_bench.cpp   # STREAM 风格带宽微基准（copy/scale/add/triad）
│   ├── schedule_bench.cpp    # static/dynamic/guided 调度策略对比（同一朴素内核）
│   └── f32_accuracy.cpp      # float32 量化精度分析（全1/随机右端向量，最大逐元素与相对 L2 误差）
├── scripts/
│   ├── build.ps1             # 用 MSYS2 UCRT64 GCC 编译主基准 build/spmv_bench.exe
│   ├── download_matrices.ps1 # 下载并解压 6 个 SuiteSparse 矩阵
│   ├── run_bench.ps1         # 单矩阵 / 随机矩阵基准（封装 exe）
│   ├── run_all_bench.ps1     # 正式基线：serial + omp(dynamic,1) × 1/2/4/8/16
│   ├── run_opt_bench.ps1     # 正式优化：serial_unroll + omp_static × 1/2/4/8/16
│   ├── run_tests.ps1         # 编译并运行单元测试，输出存档 results/test_output.txt
│   ├── run_bandwidth.ps1     # 带宽微基准：4 内核 × 1/2/4/8/16 线程
│   ├── run_schedule_bench.ps1# 调度对比：6 矩阵 × 1/2/4/8/16 线程 × static/dynamic/guided
│   ├── run_p2_bench.ps1      # P2 对比：6 矩阵 × 1/2/4/8/16 线程 × serial/static/guided/f32
│   ├── run_f32_accuracy.ps1  # float32 精度分析：6 矩阵 × 全1/随机右端向量
│   ├── validate_results.py   # 纯标准库校验：summary/p2_summary/f32_accuracy 数值一致性与 7 张图（可校验 smoke CSV）
│   ├── verify_data.ps1       # 按 data/checksums.sha256 校验 6 个 .tar.gz 与 6 个 .mtx 的 SHA256
│   └── make_figures.py       # 合并 CSV、去重取最快、算加速比并绘制 7 张图
├── data/                     # 矩阵大文件不入库；仅 README.md、sources.md 与 checksums.sha256 入库
│   ├── README.md
│   ├── sources.md            # 6 个矩阵的出处、URL、CC-BY 4.0 许可登记
│   └── checksums.sha256      # 6 个归档 + 6 个解压 .mtx 的 SHA256 校验清单
└── results/                  # 原始计时 CSV（入库）+ summary.csv + p2_summary.csv + f32_accuracy.csv + README 清单 + figures/ 七张图
```

> 说明：`tests/` 与 `tools/` 下的程序各含 `main`，**不**被 `build.ps1`（只编译 `src/*.cpp` 到同一个 exe）纳入；
> 它们由 `run_tests.ps1` / `run_bandwidth.ps1` / `run_schedule_bench.ps1` / `run_f32_accuracy.ps1` 单独编译，`make` 也会一并构建。
> PowerShell 脚本统一在 ASCII 临时目录（`%TEMP%\spmv_*_build`）编译，以兼容非 ASCII 仓库路径下 MinGW `ld` 的输出路径编码问题
> （`build.ps1` 已改用相对输出路径 `build\spmv_bench.exe` 规避）；编译器按 `CXX` 环境变量 → 本机 MSYS2 UCRT64 → `PATH` 中 `g++` 顺序探测。

## 4. 环境要求

- OS：Windows 11 家庭中文版 10.0.26100（64 位）；
- 编译器：MSYS2 UCRT64 GCC 15.2.0（`E:\msys64\ucrt64\bin\g++.exe`），支持 OpenMP（`omp_get_max_threads()`=16）；
- CPU：12th Gen Intel Core i5-1240P（4P + 8E 混合架构，12 核 16 线程，支持 AVX2），16 GB 内存，无独立 GPU；
- 脚本：PowerShell 7（`pwsh`）；跨平台构建：`make`（MSYS2 可 `pacman -S make`，Linux/macOS 自带）；绘图：Python 3.13 + matplotlib 3.11 / pandas 3.1（项目内 `.venv`）；
- 无需 CMake：Windows 直接调用 g++ / `make`；其他平台可用
  `make CXX=g++ PYTHON=python3` 一键构建（Linux/macOS 无需修改）。

> 复现者若使用其他 CPU / OS，需在报告“实验设置”中记录差异；`-march=native` 会按本机指令集编译。

## 5. 快速复现

```powershell
# 0) 克隆（含资料仓库可另克隆 spmv-csr-docs）
git clone https://github.com/SHItx1717/spmv-csr.git
cd spmv-csr

# 1) 编译主基准（Windows PowerShell：生成 build/spmv_bench.exe）
pwsh -File scripts/build.ps1
#    或跨平台 Makefile（Linux / macOS / MSYS2 bash）：
#    make            # 构建全部 exe 到 build/
#    make test       # 运行单元测试并写 results/test_output.txt
#    make smoke      # 运行随机矩阵冒烟基准到 build/smoke.csv
#    make check      # 全量构建 + 单元测试 + 冒烟 + validate_results.py 结果校验
#    make figures PYTHON=.venv/Scripts/python.exe   # 重新生成汇总与 7 张图

# 2) 下载 6 个真实矩阵到 data/（大文件不入库；直连失败时脚本/代理见 data/sources.md）
pwsh -File scripts/download_matrices.ps1
pwsh -File scripts/verify_data.ps1          # 对照 data/checksums.sha256 校验 12 个文件 SHA256

# 3) 正式基线：serial + 朴素 omp(dynamic,1)，warmup10 / repeat30
pwsh -File scripts/run_all_bench.ps1

# 4) 正式优化：serial_unroll + omp_static，warmup10 / repeat30
pwsh -File scripts/run_opt_bench.ps1

# 5) 自动化正确性单元测试（不依赖下载矩阵，77 项断言；输出 results/test_output.txt）
pwsh -File scripts/run_tests.ps1

# 6) STREAM 风格实测带宽（copy/scale/add/triad × 1/2/4/8/16，warmup5/repeat20）
pwsh -File scripts/run_bandwidth.ps1

# 7) OpenMP 调度策略对比（6 矩阵 × 1/2/4/8/16 × static/dynamic/guided，warmup10/repeat30）
pwsh -File scripts/run_schedule_bench.ps1

# 8) P2 扩展对比（6 矩阵 × 1/2/4/8/16 × serial/static/guided/float32，warmup10/repeat30）
pwsh -File scripts/run_p2_bench.ps1

# 9) float32 量化精度分析（全1 / 固定种子随机右端向量）
pwsh -File scripts/run_f32_accuracy.ps1

# 10) 汇总 CSV 并绘图（首次需建虚拟环境并装依赖；自动生成 7 张图）
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe scripts/make_figures.py
```

（Linux/macOS 把 `.venv\Scripts\python.exe` 换成 `python` 即可；`results/README.md` 给出每个 CSV、汇总表与 7 张图的对应关系。）

也可直接运行主基准可执行文件（参数以 `benchmark.cpp` 为准）：

```powershell
# 真实矩阵（注意 .mtx 为嵌套路径，且一律用相对路径，规避中文绝对路径编码问题）
.\build\spmv_bench.exe --mtx data/bcsstk18/bcsstk18/bcsstk18.mtx `
  --name bcsstk18 --impl omp_static --threads 16 `
  --warmup 10 --repeat 30 --out results/manual.csv

# 内置随机矩阵冒烟（不依赖下载）
.\build\spmv_bench.exe --rows 20000 --cols 20000 --nnz-per-row 10 `
  --impl both --threads 16 --warmup 2 --repeat 5 --out results/smoke.csv
```

常用 CLI 参数：`--mtx`（矩阵路径）、`--name`、`--impl`（serial / omp / omp_static / serial_unroll / omp_guided / omp_static_f32 / both / all）、
`--threads`、`--warmup`、`--repeat`、`--out`（CSV 追加）。

## 6. 测量口径（与报告一致）

### 6.1 主基准（SpMV）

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

### 6.2 STREAM 风格实测带宽（独立微基准）

- 程序 `tools/bandwidth_bench.cpp`，数组规模 \(n=2^{25}\)（256 MB/数组，3 个数组约 768 MB，远超末级缓存）；
- 四内核 copy/scale/add/triad，按 STREAM 惯例计流量：copy/scale 每元素 16 B（2 次传输），add/triad 每元素 24 B（3 次传输）；
- warmup=5、repeat=20，报告 mean 与 min 时间对应的 mean/peak GB/s，并输出校验和防止死代码消除；
- 本机 t=16 triad peak ≈ **49.9 GB/s**（mean ≈ 48.7），单线程 triad peak ≈ 22.2 GB/s；该值为**连续流式**带宽，SpMV 随机 gather 的最小流量估算（37.7–44.4 GB/s）低于它，属预期。

### 6.3 调度策略对比（隔离变量）

- `tools/schedule_bench.cpp` 使用**同一朴素行并行内核**（行内单累加器，**不含** 4 路累加器），仅把 `schedule` 改为 static / dynamic,1 / guided；
- 目的是隔离“调度策略”变量；其绝对耗时与正式优化版 `omp_static`（static + 行内 4 路累加）**不可直接比较**；
- warmup=10、repeat=30，6 矩阵 × 1/2/4/8/16 线程，CSV 存 `results/bench_schedule_*.csv`；各调度结果与串行参考误差均为 0（行内累加顺序一致）。

### 6.4 自动化单元测试

- `tests/test_csr.cpp` 共 77 项断言：MTX 解析（general / symmetric 展开 / 重复列合并 / pattern 默认值）、手算 SpMV、
  serial/omp/omp_static/serial_unroll/omp_guided 与串行参考一致性、`max_rel_diff` 语义、
  float32 内核一致性（相对 double 参考 `<1e-4`）、`make_random` 截断与非法参数边界，
  以及 MTX 错误路径（缺文件/缺头/非法维度/坏条目/列号越界/坏值/截断输入）、空矩阵、对称 pattern、矩形矩阵/空行/乱序重复项、线程数大于行数等边界；
  测试同时促使 `read_mtx` 补齐“条目数少于声明 nnz 时报错”和“复用 `CSRMatrix` 时清空 `col_idx/values`”两处健壮性修复；
- `scripts/run_tests.ps1` 编译运行并把输出存档到 `results/test_output.txt`（本机结果：77 checks / 0 failures）。

### 6.6 结果自动校验与数据完整性

- `scripts/validate_results.py` 仅用 Python 标准库：校验 `summary.csv`（72 行、6 矩阵、4 种实现、线程集合 1/2/4/8/16、`speedup_vs_serial = serial_ms/mean_ms`、GFLOPS 公式）、
  `p2_summary.csv`（96 行、4 实现、加速比公式）、`f32_accuracy.csv`（6 矩阵 × 2 右端向量）、7 张图存在且非空，并可用 `--smoke <csv>` 校验随机冒烟输出；
- `make smoke` 运行 `--impl all` 的 5000×5000 随机矩阵冒烟（warmup2/repeat3）；`make check` 依次执行 `all`、`test`、`smoke`、`validate`，GitHub Actions CI 也运行同一命令；
- `data/checksums.sha256` 记录 6 个 `.tar.gz` 与 6 个解压后 `.mtx` 的 SHA256；下载后运行 `pwsh -File scripts/verify_data.ps1` 核对，避免坏包/半包导致错误基准。

### 6.5 P2 扩展：guided 调度与 float32 量化

- **同会话 A/B**：`scripts/run_p2_bench.ps1` 对 6 矩阵 × 1/2/4/8/16 线程 ×（serial、omp_static、omp_guided、omp_static_f32）统一测量（warmup10/repeat30），
  原始数据 `results/bench_p2_*.csv` 共两轮；`make_figures.py` 合并多轮并对同矩阵×实现×线程取 `mean_ms` 最小的一次，输出 `results/p2_summary.csv` 与 `fig_p2.png`。
  由于本机混合 P/E 核调度波动，P2 的绝对毫秒与表 1（主结果）不可跨会话比较，仅 P2 内部同会话比率有效；
- **float32 带宽口径**：`values`（float 4B）+`col_idx`（int 4B）每非零元、`row_ptr` 4B/行、`y` 4B/行，
  即 $\mathrm{BW}_{f32}=(\mathrm{nnz}\cdot8+(\mathrm{rows}+1)\cdot4+\mathrm{rows}\cdot4)/t$；
- **float32 精度**：`tools/f32_accuracy.cpp`（`results/f32_accuracy.csv`）分别在“全 1 右端向量”（与主基准一致）和“固定种子 12345 uniform[-1,1] 随机右端向量”（`x` 也先转 float）下比较
  `spmv_omp_static_f32` 与 double 串行参考，记录最大绝对误差、最大逐元素相对误差 `max_rel_diff`、相对 L2 误差 `||y-y_ref||_2/||y_ref||_2` 与平均绝对误差；
- **单元测试补充**：guided 与 float32 内核一致性、`make_random` 边界（`nnz_per_row > cols` 截断为 `cols`，避免死循环）。

## 7. 正式结果摘要（均值，warmup10/repeat30）

| 矩阵 | 朴素串行 (ms) | 最佳配置 | 最佳耗时 (ms) | GFLOPS | 带宽 (GB/s) | 加速比 |
|---|---:|---|---:|---:|---:|---:|
| bcsstk18  | 0.2354 | OMP静态 t=2  | 0.1069 | 2.79 | 18.08 | **2.20×** |
| bcsstk30  | 2.1594 | OMP静态 t=16 | 0.6241 | 6.55 | 39.85 | **3.46×** |
| bcsstk31  | 1.1337 | OMP静态 t=4  | 0.3288 | 7.19 | 44.42 | **3.45×** |
| bcsstk32  | 2.0072 | OMP静态 t=16 | 0.6563 | 6.14 | 37.66 | **3.06×** |
| cfd1      | 2.1573 | OMP静态 t=16 | 0.5421 | 6.75 | 42.04 | **3.98×** |
| af_shell1 | 18.3404| OMP静态 t=16 | 5.2025 | 6.76 | 41.73 | **3.53×** |

完整数据见 `results/bench_all_20261217_123927.csv`、`results/bench_opt_20261217_125100.csv`、
`results/bench_schedule_20261217_162901.csv`、`results/bandwidth_20261217_162803.csv` 与 `results/summary.csv`，
图表见 `results/figures/`（加速比、线程扩展、GFLOPS/带宽、Roofline、STREAM 带宽、调度对比、P2 扩展，共 7 张）。

**P2 扩展摘要（同会话 A/B，两轮 `bench_p2_*.csv` 合并取每配置最快；绝对毫秒不与上表跨会话比较）**：

| 矩阵 | static 最佳 | guided 最佳 | float32 最佳 | float32 相对 static | float32 相对基线串行（跨会话参考） |
|---|---:|---:|---:|---:|---:|
| bcsstk18  | 0.0800 ms (t=4)  | 0.0928 ms (t=2)  | 0.0743 ms (t=8)  | 1.08× | 3.17× |
| bcsstk30  | 0.6383 ms (t=16) | 0.6857 ms (t=16) | 0.4285 ms (t=16) | 1.49× | 5.04× |
| bcsstk31  | 0.3052 ms (t=16) | 0.3269 ms (t=16) | 0.2088 ms (t=8)  | 1.46× | 5.43× |
| bcsstk32  | 0.7471 ms (t=4)  | 0.6450 ms (t=8)  | 0.4345 ms (t=8)  | 1.72× | 4.62× |
| cfd1      | 0.6067 ms (t=16) | 0.6099 ms (t=4)  | 0.4007 ms (t=16) | 1.51× | 5.38× |
| af_shell1 | 5.1916 ms (t=8)  | 4.8228 ms (t=16) | 3.6701 ms (t=16) | 1.42× | 5.00× |

（最后一列为 P2 float32 最佳耗时与表 1 正式基线朴素串行耗时的跨会话参考比值，仅展示量化换带宽的端到端收益上界，不替代双精度主结果。）

- **guided vs static（均为 4 路累加内核）**：仅 bcsstk32（1.16×）与 af_shell1（1.08×）guided 最佳；其余矩阵 static 更快或持平（1.00–1.16×），
  说明调度收益与内核展开、矩阵规模和本机混合核波动耦合，static + 4 路累加仍是更稳的默认方案；
- **float32 精度（`results/f32_accuracy.csv`）**：全 1 右端向量下，bcsstk18/af_shell1 因刚度/不定矩阵行和近零（近似零空间方向）出现严重抵消，
  逐元素最大相对误差被放大到 256 / 0.164（但相对 L2 误差仅 5.7e-8 / 1.4e-4）；改用固定种子随机右端向量后，6 矩阵相对 L2 误差均在 7.7e-8–1.0e-7，
  逐元素最大相对误差 3.3e-7–2.3e-3（由个别近零输出行主导）。故 float32 量化是有效的带宽优化实验（额外 1.08–1.72×），但对病态/近零空间问题不能作为双精度替代，需混精度 + 迭代精化；
  若按跨会话参考口径与表 1 正式基线朴素串行耗时相比，float32 最佳配置总加速比达 **3.17–5.43×**（均值约 4.77×），不改变双精度主结论 2.20–3.98×。

**调度对比要点（朴素内核，mean_ms）**：`dynamic,1` 因逐行调度开销在所有矩阵/线程下均显著最慢（大矩阵高线程仍达 2–23 ms）；
`guided` 在大矩阵高线程（t=8/16）普遍最快（如 bcsstk30 t=16：static 0.943 / dynamic 1.995 / guided 0.469 ms；
af_shell1 t=16：4.927 / 23.095 / 4.624 ms）；`static` 在小矩阵与中等线程（如 bcsstk18 t=4 0.079 ms）仍有优势。

## 8. 提交规范与开发记录

- 分阶段提交：初始化 → 冒烟 → 下载脚本 → 基线正式基准 → 优化代码 → 优化基准 → 图表 → 单元测试 → 带宽微基准 → 调度对比 → 图表扩展 → P2 guided/float32 → 复现加固（`make check`、结果校验、数据 SHA256 校验、77 项边界测试），commit message 说明改动与验证方式；
- `results/` 下原始 CSV、测试输出与图表随仓库提交；`build/`、`.venv/` 与大型矩阵不入库；
- 三仓库（核心 / 资料 / 上游 fork）在评分结束前保持 **public**，评分结束后方可转私有；
- 报告正文与 PDF 在资料仓库 `spmv-csr-docs/report/`，六部分结构与课程模板一致。

## 9. 后续工作（当前未完成，如实列出）

- [x] 自动化正确性单元测试（`tests/`，77 项断言，`run_tests.ps1`），覆盖 MTX 错误路径与空矩阵/对称 pattern/矩形/空行/乱序重复/线程数大于行数等边界，并补齐 `read_mtx` 截断报错与复用对象清空逻辑；
- [x] STREAM 风格实测连续流式带宽微基准（`tools/bandwidth_bench.cpp`）；
- [x] static/dynamic/guided 调度策略隔离对比（`tools/schedule_bench.cpp`）；
- [x] P2 扩展：`omp_guided`（guided + 4 路累加）与 `omp_static_f32`（float32 量化）内核、同会话 A/B 基准（`run_p2_bench.ps1`）、float32 精度分析（`tools/f32_accuracy.cpp`）；
- [x] 跨平台 `Makefile`（`make check` 串联构建、测试、随机冒烟与结果校验）、`scripts/validate_results.py` 结果一致性校验、`data/checksums.sha256` + `scripts/verify_data.ps1` 数据完整性校验、`LICENSE`（MIT）、PowerShell 脚本编译器自动探测（`CXX` → MSYS2 UCRT64 → PATH）与 `build.ps1` 相对输出路径修复；
- [x] 向 fork 来源上游 CSR5 提交低风险文档/示例 PR [#14](https://github.com/weifengliu-ssslab/Benchmark_SpMV_using_CSR5/pull/14)（新增 `example.mtx`、更新运行路径与拼写修正，回应 issue #2；目前 open 待维护者审核）；
- [x] 向同域开源项目 ddemidov/amgcl 提交低风险构建修复 PR #327，已于 2026-12-17（UTC）被维护者合并（merge commit `f741c2c`，非本仓库 fork 来源）；
- [ ] 硬件性能计数器（perf / PCM / VTune）测量 SpMV 真实 DRAM 流量、缓存命中率与 CPI（STREAM 仅测连续流式带宽，不等同 SpMV 随机访存流量）；
- [ ] AVX2 gather 内联向量化与矩阵重排序（Cuthill–McKee / 按列重排）改善 `x` 访问局部性；
- [ ] 线程亲和绑定（`OMP_PROC_BIND` / `OMP_PLACES`）以稳定混合 P/E 核调度；
- [ ] 补充非对称、行宽高度不均的图矩阵（如 cage12）检验负载均衡；
- [ ] float32 混合精度（float 存储 + double 累加）与迭代精化，解决病态矩阵上单精度抵消导致的精度退化；
- [x] amgcl#327 已于 2026-12-17（UTC）被维护者合并（merge commit `f741c2c`）；报告、README 与实验日志已同步为“已合并”，最终答题框按“已合并”如实填写（是否计入加分以教师口径为准）。
