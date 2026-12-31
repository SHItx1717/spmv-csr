# `results/` 原始数据与图表清单

本目录所有文件均随核心仓库提交；大矩阵不提交（见 `data/sources.md` 与 `scripts/download_matrices.ps1`）。
除注明外，正式 SpMV 配置均为 `warmup=10, repeat=30`，报告取 `mean_ms`。

## 原始计时 / 精度 CSV

| 文件 | 产生脚本 | 内容 |
|---|---|---|
| `bench_all_20261217_123927.csv` | `scripts/run_all_bench.ps1` | 基线：serial + 朴素 OpenMP `schedule(dynamic,1)`，6 矩阵 × t=1/2/4/8/16 |
| `bench_opt_20261217_125100.csv` | `scripts/run_opt_bench.ps1` | 优化：`serial_unroll` + `omp_static`，6 矩阵 × t=1/2/4/8/16 |
| `bench_schedule_20261217_162901.csv` | `scripts/run_schedule_bench.ps1` | 调度隔离：同一朴素内核 static / dynamic,1 / guided，6 矩阵 × 1/2/4/8/16 线程（warmup10/repeat30） |
| `bench_p2_20261223_230946.csv`、`bench_p2_20261223_232549.csv` | `scripts/run_p2_bench.ps1` | P2 同会话 A/B/C 两轮：serial / omp_static / omp_guided / omp_static_f32，6 矩阵 × 1/2/4/8/16 线程 |
| `bandwidth_20261217_162803.csv` | `scripts/run_bandwidth.ps1` | STREAM 风格微基准 copy/scale/add/triad × t=1/2/4/8/16（n=2^25，warmup5/repeat20） |
| `f32_accuracy.csv` | `scripts/run_f32_accuracy.ps1` | float32 内核 vs double 串行参考的精度：全 1 与固定种子 12345 随机右端向量，最大逐元素误差与相对 L2 误差 |
| `smoke.csv`、`bcsstk18_smoke.csv` | `scripts/run_bench.ps1` / 手工 | 冒烟测试，仅验证读取与计时流程，不作为性能结论 |

注：两次 P2 轮次间亚毫秒矩阵存在 ±10–20% 抖动的波动（本机混合 P/E 核），故 P2 只在同会话内作相对比较；`make_figures.py` 对同矩阵×实现×线程取两轮 `mean_ms` 最小值，与主表同口径。

## 汇总表与图表（由 `scripts/make_figures.py` 生成）

| 文件 | 说明 |
|---|---|
| `summary.csv` | 主结果汇总（优化配置、加速比、GFLOPS、带宽、线程扩展）；对应报告表 1、表 2、图 2–4 |
| `p2_summary.csv` | P2 两轮合并后的每配置最快值；对应报告表 5（含相对正式基线串行的跨会话参考总加速比）、图 7 |
| `figures/fig_speedup.png` | 6 矩阵最佳配置相对朴素串行加速比（图 2） |
| `figures/fig_thread_scaling.png` | `omp_static` 线程扩展曲线（图 3） |
| `figures/fig_gflops_bw.png` | GFLOPS / 最小流量带宽对比（图 4） |
| `figures/fig_bandwidth.png` | STREAM 实测带宽（图 5） |
| `figures/fig_schedule.png` | static / dynamic / guided 调度对比（图 6） |
| `figures/fig_p2.png` | P2 耗时与加速比（图 7） |
| `figures/fig_roofline.png` | Roofline 散点与 STREAM 峰值参考线（图 8） |
| `test_output.txt` | `scripts/run_tests.ps1` / `make test` 输出：77 checks / 0 failures |

注：`make smoke` 生成的 `build/smoke.csv` 是 CI/本地冒烟产物（不改写本目录）；`make check` 会依次执行构建、单元测试、冒烟与 `scripts/validate_results.py` 结果校验。

## 复现顺序

1. `pwsh -File scripts/build.ps1` 或 `make all`；
2. `pwsh -File scripts/download_matrices.ps1`（6 个 SuiteSparse 矩阵，仅本地），随后 `pwsh -File scripts/verify_data.ps1` 校验 `data/checksums.sha256`；
3. 依次运行 `run_all_bench.ps1`、`run_opt_bench.ps1`、`run_tests.ps1`、`run_bandwidth.ps1`、`run_schedule_bench.ps1`、`run_p2_bench.ps1`、`run_f32_accuracy.ps1`；
4. `python -m pip install -r requirements.txt` 后运行 `python scripts/make_figures.py`；
5. 运行 `make check`（或 `python scripts/validate_results.py --smoke build/smoke.csv`）复核结果文件与图表一致性。

复现环境与 flags 见 `README.md` 第 4 节与资料仓库 `docs/环境记录.md`。