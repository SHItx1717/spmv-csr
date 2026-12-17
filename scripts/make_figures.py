# -*- coding: utf-8 -*-
"""
合并基线与优化版基准 CSV，计算相对朴素串行(serial)的加速比，输出：
  results/summary.csv                每矩阵×实现×线程 的汇总（含 speedup_vs_serial）
  results/fig_speedup.png            各矩阵最佳配置相对朴素串行的加速比
  results/fig_thread_scaling.png     omp_static 线程扩展性（mean_ms 随线程数）
  results/fig_gflops_bw.png          GFLOPS 与实测带宽对比
  results/fig_roofline.png           Roofline 散点（算术强度 vs 带宽/峰值）
用法：.venv\\Scripts\\python.exe scripts\\make_figures.py
"""
import glob
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "results")
FIG = os.path.join(RES, "figures")
os.makedirs(FIG, exist_ok=True)

# 中文字体（Windows 自带微软雅黑/黑体），避免中文乱码
plt.rcParams["font.sans-serif"] = ["Microsoft YaHei", "SimHei", "DejaVu Sans"]
plt.rcParams["axes.unicode_minus"] = False

# 本机实测/标称参数（i5-1240P，DDR4；报告中以实测带宽为准，此处仅画参考屋顶）
PEAK_BW_GBS = 41.7          # 实测 omp_static16 峰值带宽（GB/s），作为经验屋顶
PEAK_GFLOPS = 2.0 * 4.0 * 3.0 * 12.0  # 仅作量级参考：2 FMA × 4 宽 AVX2 × 3GHz × 12 核（理论上界，混合架构不达）

MATRIX_ORDER = ["bcsstk18", "bcsstk30", "bcsstk31", "bcsstk32", "cfd1", "af_shell1"]
IMPL_LABEL = {
    "serial": "朴素串行",
    "omp": "朴素OpenMP(dynamic,1)",
    "serial_unroll": "串行+4路累加",
    "omp_static": "OpenMP静态+4路累加",
}

def load_all():
    frames = []
    for pat in ["bench_all_*.csv", "bench_opt_*.csv"]:
        for f in sorted(glob.glob(os.path.join(RES, pat))):
            df = pd.read_csv(f)
            df["source_file"] = os.path.basename(f)
            frames.append(df)
    if not frames:
        sys.exit("未找到 results/bench_*.csv，请先运行基准脚本。")
    df = pd.concat(frames, ignore_index=True)
    # 同一矩阵×实现×线程可能因重复运行出现多行：取 mean_ms 最小（最快）的一次，避免偶发抖动
    df = df.sort_values("mean_ms").drop_duplicates(
        subset=["matrix", "impl", "threads"], keep="first"
    )
    return df

def main():
    df = load_all()

    # 朴素串行基线时间（每矩阵）
    base = df[df.impl == "serial"][["matrix", "mean_ms", "gflops", "bandwidth_gbs"]].rename(
        columns={"mean_ms": "serial_ms", "gflops": "serial_gflops", "bandwidth_gbs": "serial_bw"}
    )
    df = df.merge(base, on="matrix", how="left")
    df["speedup_vs_serial"] = df["serial_ms"] / df["mean_ms"]

    df = df.sort_values(["matrix", "impl", "threads"])
    df.to_csv(os.path.join(RES, "summary.csv"), index=False, encoding="utf-8-sig")

    # 控制台打印关键汇总：每矩阵各实现最佳（按 mean_ms）
    print("=== 每矩阵最佳配置（相对朴素串行） ===")
    best_rows = []
    for m in MATRIX_ORDER:
        sub = df[df.matrix == m]
        if sub.empty:
            continue
        b = sub.loc[sub.mean_ms.idxmin()]
        print(f"{m:10s} best={b.impl:14s} t={int(b.threads):2d} "
              f"{b.mean_ms:8.4f}ms  {b.gflops:6.3f} GFLOPS  {b.bandwidth_gbs:6.2f} GB/s  "
              f"speedup={b.speedup_vs_serial:.2f}x")
        best_rows.append(b)
    best = pd.DataFrame(best_rows)

    # ---------- 图1：各矩阵最佳加速比 ----------
    fig, ax = plt.subplots(figsize=(8, 4.5))
    colors = ["#4C72B0" if i == "serial" else "#55A868" for i in best.impl]
    bars = ax.bar(best.matrix, best.speedup_vs_serial, color="#55A868")
    ax.axhline(1.0, color="gray", ls="--", lw=1)
    for b, v in zip(bars, best.speedup_vs_serial):
        ax.text(b.get_x() + b.get_width() / 2, v + 0.05, f"{v:.2f}x",
                ha="center", va="bottom", fontsize=10)
    ax.set_ylabel("加速比（相对朴素串行）")
    ax.set_title("各矩阵最佳配置相对朴素串行的加速比")
    ax.set_ylim(0, max(best.speedup_vs_serial) * 1.18)
    plt.xticks(rotation=20)
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_speedup.png"), dpi=150)
    plt.close()

    # ---------- 图2：omp_static 线程扩展性 ----------
    fig, ax = plt.subplots(figsize=(8, 4.5))
    for m in MATRIX_ORDER:
        sub = df[(df.matrix == m) & (df.impl == "omp_static")].sort_values("threads")
        if sub.empty:
            continue
        ax.plot(sub.threads, sub.mean_ms, marker="o", label=m)
    ax.set_xscale("log", base=2)
    ax.set_xticks([1, 2, 4, 8, 16])
    ax.set_xticklabels(["1", "2", "4", "8", "16"])
    ax.set_xlabel("OpenMP 线程数")
    ax.set_ylabel("平均耗时 (ms，越低越好)")
    ax.set_title("omp_static 线程扩展性（warmup10/repeat30 均值）")
    ax.legend(fontsize=8, ncol=2)
    ax.grid(True, ls=":", alpha=0.6)
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_thread_scaling.png"), dpi=150)
    plt.close()

    # ---------- 图3：GFLOPS 与带宽（每矩阵：serial / serial_unroll / omp_static16） ----------
    sel = []
    for m in MATRIX_ORDER:
        for impl, t in [("serial", 1), ("serial_unroll", 1), ("omp_static", 16)]:
            r = df[(df.matrix == m) & (df.impl == impl) & (df.threads == t)]
            if not r.empty:
                sel.append(r.iloc[0])
    sel = pd.DataFrame(sel)
    labels = [f"{m}\n{IMPL_LABEL[i]}" for m, i in zip(sel.matrix, sel.impl)]
    x = range(len(sel))
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(13, 4.8))
    a1.bar(x, sel.gflops, color=["#4C72B0", "#C44E52", "#55A868"][:0] or "#4C72B0")
    # 按实现着色
    cmap = {"serial": "#4C72B0", "serial_unroll": "#C44E52", "omp_static": "#55A868"}
    a1.bar(x, sel.gflops, color=[cmap[i] for i in sel.impl])
    a1.set_xticks(list(x)); a1.set_xticklabels(labels, rotation=55, ha="right", fontsize=7)
    a1.set_ylabel("GFLOPS"); a1.set_title("双精度浮点吞吐")
    a2.bar(x, sel.bandwidth_gbs, color=[cmap[i] for i in sel.impl])
    a2.set_xticks(list(x)); a2.set_xticklabels(labels, rotation=55, ha="right", fontsize=7)
    a2.set_ylabel("实测最小流量带宽 (GB/s)"); a2.set_title("内存带宽（理论最小流量口径）")
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_gflops_bw.png"), dpi=150)
    plt.close()

    # ---------- 图4：Roofline 散点 ----------
    # 理论算术强度由 CSR 布局决定（与实现无关）：每 nnz 最小流量 = 8B(values)+4B(col_idx)，
    # 另加 row_ptr(4B/行) 与 y(8B/行)；AI = 2*nnz / bytes_theory。
    # 同一矩阵的不同实现落在同一 AI 竖线上，优化后点上移、逼近带宽屋顶。
    df["bytes_theory"] = df.nnz * 12.0 + (df.rows + 1) * 4.0 + df.rows * 8.0
    df["ai_theory"] = 2.0 * df.nnz / df.bytes_theory
    fig, ax = plt.subplots(figsize=(8.6, 5.2))
    for impl, marker, color in [("serial", "s", "#4C72B0"),
                                ("serial_unroll", "^", "#C44E52"),
                                ("omp_static", "o", "#55A868")]:
        sub = df[df.impl == impl]
        if sub.empty:
            continue
        ax.scatter(sub.ai_theory, sub.gflops, marker=marker, c=color, s=52,
                   label=IMPL_LABEL[impl], alpha=0.85, edgecolors="white", linewidths=0.5)
    # 经验带宽屋顶（实测 omp_static16 峰值约 42 GB/s）：GFLOPS = BW * AI
    ai_lo, ai_hi = df.ai_theory.min() * 0.985, df.ai_theory.max() * 1.015
    ax.plot([ai_lo, ai_hi], [PEAK_BW_GBS * ai_lo, PEAK_BW_GBS * ai_hi],
            "k--", lw=1.5, label=f"带宽屋顶（实测峰值 ~{PEAK_BW_GBS:.0f} GB/s）")
    ax.set_xlim(ai_lo, ai_hi)
    ax.set_ylim(0, 9.0)
    ax.set_xlabel("算术强度 AI = 2·nnz / 最小字节流量 (FLOP/Byte)")
    ax.set_ylabel("性能 (GFLOPS)")
    ax.set_title("SpMV/CSR Roofline（双精度；AI 由 CSR 布局决定，点越高越逼近带宽屋顶）")
    ax.legend(fontsize=8, loc="upper left")
    ax.grid(True, ls=":", alpha=0.5)
    # 标注 omp_static16 各矩阵最佳点
    best16 = df[(df.impl == "omp_static") & (df.threads == 16)]
    for _, r in best16.iterrows():
        ax.annotate(r.matrix, (r.ai_theory, r.gflops), textcoords="offset points",
                    xytext=(7, 3), fontsize=7.5, color="#2E7D32")
    ax.text(0.99, 0.03, "注：计算峰值（AVX2 双精度）远高于此区间，瓶颈为内存带宽/随机访存",
            transform=ax.transAxes, ha="right", va="bottom", fontsize=7.5, color="#555")
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_roofline.png"), dpi=150)
    plt.close()

    print(f"\n汇总已写出: {os.path.join(RES, 'summary.csv')}")
    print(f"图表已写出: {FIG}")

if __name__ == "__main__":
    main()
