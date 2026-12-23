# -*- coding: utf-8 -*-
"""
合并基线与优化版基准 CSV，计算相对朴素串行(serial)的加速比，输出：
  results/summary.csv                每矩阵×实现×线程 的汇总（含 speedup_vs_serial）
  results/fig_speedup.png            各矩阵最佳配置相对朴素串行的加速比
  results/fig_thread_scaling.png     omp_static 线程扩展性（mean_ms 随线程数）
  results/fig_gflops_bw.png          GFLOPS 与最小流量估算带宽对比
  results/fig_roofline.png           Roofline 散点（算术强度 vs 带宽/性能，参考线用 STREAM 实测峰值）
  results/fig_bandwidth.png          STREAM 风格实测带宽（copy/scale/add/triad × 线程）
  results/fig_schedule.png           static/dynamic/guided 调度策略对比（同一朴素内核）
  results/fig_p2.png                 P2 扩展：static vs guided vs float32（16 线程耗时 + 各实现最佳加速比）
  results/p2_summary.csv             P2 基准（bench_p2_*.csv）汇总（含相对串行/16线程 static 加速比）
用法：.venv\\Scripts\\python.exe scripts\\make_figures.py
"""
import glob
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "results")
FIG = os.path.join(RES, "figures")
os.makedirs(FIG, exist_ok=True)

# 中文字体（Windows 自带微软雅黑/黑体），避免中文乱码
plt.rcParams["font.sans-serif"] = ["Microsoft YaHei", "SimHei", "DejaVu Sans"]
plt.rcParams["axes.unicode_minus"] = False

# 兜底经验参考带宽（GB/s）：仅当缺少 STREAM 实测 CSV 时使用。
# 正常情况下 Roofline 参考线由 bandwidth_*.csv 的 t=16 triad peak 动态决定（独立实测连续流式带宽）。
REF_BW_GBS_FALLBACK = 42.0

MATRIX_ORDER = ["bcsstk18", "bcsstk30", "bcsstk31", "bcsstk32", "cfd1", "af_shell1"]
IMPL_LABEL = {
    "serial": "朴素串行",
    "omp": "朴素OpenMP(dynamic,1)",
    "serial_unroll": "串行+4路累加",
    "omp_static": "OpenMP静态+4路累加",
}
SCHED_LABEL = {"static": "static", "dynamic": "dynamic,1", "guided": "guided"}


def latest_csv(pattern):
    files = sorted(glob.glob(os.path.join(RES, pattern)))
    return files[-1] if files else None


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


def load_bandwidth():
    f = latest_csv("bandwidth_*.csv")
    if not f:
        return None
    return pd.read_csv(f)


def load_schedule():
    f = latest_csv("bench_schedule_*.csv")
    if not f:
        return None
    df = pd.read_csv(f)
    # 同矩阵×调度×线程去重，取 mean_ms 最小一次
    df = df.sort_values("mean_ms").drop_duplicates(
        subset=["matrix", "schedule", "threads"], keep="first"
    )
    return df


def bandwidth_peak(df_bw):
    """取 t=16 triad 的 peak_gbs 作为 STREAM 实测连续流式带宽峰值（缺省回退经验值）。"""
    if df_bw is None or df_bw.empty:
        return None
    sub = df_bw[(df_bw["threads"] == 16) & (df_bw["kernel"] == "triad")]
    if sub.empty:
        sub = df_bw[df_bw["kernel"] == "triad"]
    if sub.empty:
        return None
    return float(sub["peak_gbs"].max())


def make_bandwidth_fig(df_bw):
    if df_bw is None or df_bw.empty:
        print("跳过带宽图：未找到 bandwidth_*.csv")
        return
    styles = {
        "copy": ("#4C72B0", "o"),
        "scale": ("#55A868", "s"),
        "add": ("#C44E52", "^"),
        "triad": ("#8172B3", "D"),
    }
    fig, ax = plt.subplots(figsize=(8, 4.5))
    for k in ["copy", "scale", "add", "triad"]:
        sub = df_bw[df_bw["kernel"] == k].sort_values("threads")
        if sub.empty:
            continue
        color, marker = styles[k]
        ax.plot(sub.threads, sub.mean_gbs, marker=marker, color=color, label=f"{k} mean")
        ax.plot(sub.threads, sub.peak_gbs, ls=":", color=color, alpha=0.45)
    ax.set_xscale("log", base=2)
    ax.set_xticks([1, 2, 4, 8, 16])
    ax.set_xticklabels(["1", "2", "4", "8", "16"])
    ax.set_xlabel("OpenMP 线程数")
    ax.set_ylabel("带宽 (GB/s)")
    ax.set_title("STREAM 实测内存带宽")
    ax.legend(fontsize=8, ncol=2)
    ax.grid(True, ls=":", alpha=0.6)
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_bandwidth.png"), dpi=150)
    plt.close()
    print("已写出 fig_bandwidth.png")


def make_schedule_fig(df_sched):
    if df_sched is None or df_sched.empty:
        print("跳过调度图：未找到 bench_schedule_*.csv")
        return
    fig, axes = plt.subplots(2, 3, figsize=(13, 7.4), sharex=True)
    for ax, m in zip(axes.flat, MATRIX_ORDER):
        sub = df_sched[df_sched["matrix"] == m]
        for sched, color, marker in [("static", "#4C72B0", "o"),
                                     ("dynamic", "#C44E52", "s"),
                                     ("guided", "#55A868", "^")]:
            ss = sub[sub["schedule"] == sched].sort_values("threads")
            if ss.empty:
                continue
            ax.semilogy(ss.threads, ss.mean_ms, marker=marker, color=color,
                        label=SCHED_LABEL[sched])
        ax.set_title(m, fontsize=10)
        ax.grid(True, ls=":", alpha=0.5)
        ax.set_xticks([1, 2, 4, 8, 16])
        ax.set_xticklabels(["1", "2", "4", "8", "16"], fontsize=8)
    axes.flat[0].set_ylabel("平均耗时 (ms, log)")
    axes.flat[3].set_ylabel("平均耗时 (ms, log)")
    axes.flat[0].legend(fontsize=7.5)
    fig.supxlabel("OpenMP 线程数")
    fig.suptitle("调度策略对比", fontsize=11)
    plt.tight_layout(rect=[0, 0, 1, 0.95])
    plt.savefig(os.path.join(FIG, "fig_schedule.png"), dpi=150)
    plt.close()
    print("已写出 fig_schedule.png")


P2_LABEL = {
    "omp_static": "静态+4路累加",
    "omp_guided": "guided+4路累加",
    "omp_static_f32": "float32静态+4路累加",
}


def load_p2():
    frames = []
    for f in sorted(glob.glob(os.path.join(RES, "bench_p2_*.csv"))):
        frames.append(pd.read_csv(f))
    if not frames:
        return None
    df = pd.concat(frames, ignore_index=True)
    # 多轮会话合并：同矩阵×实现×线程取 mean_ms 最小的一次（与 summary 去重口径一致）
    df = df.sort_values("mean_ms").drop_duplicates(
        subset=["matrix", "impl", "threads"], keep="first"
    )
    return df


def make_p2_fig(df_p2):
    if df_p2 is None or df_p2.empty:
        print("跳过 P2 图：未找到 bench_p2_*.csv")
        return
    base = df_p2[df_p2.impl == "serial"][["matrix", "mean_ms"]].rename(
        columns={"mean_ms": "serial_ms"}
    )
    d = df_p2.merge(base, on="matrix", how="left")
    d["speedup_vs_serial"] = d["serial_ms"] / d["mean_ms"]
    st16 = d[(d.impl == "omp_static") & (d.threads == 16)][["matrix", "mean_ms"]].rename(
        columns={"mean_ms": "static16_ms"}
    )
    d = d.merge(st16, on="matrix", how="left")
    d["speedup_vs_static16"] = d["static16_ms"] / d["mean_ms"]
    d = d.sort_values(["matrix", "impl", "threads"])
    d.to_csv(os.path.join(RES, "p2_summary.csv"), index=False, encoding="utf-8-sig")

    print("=== P2 扩展：各实现最佳配置（同会话串行基线） ===")
    impls = ["omp_static", "omp_guided", "omp_static_f32"]
    for m in MATRIX_ORDER:
        parts = []
        for imp in impls:
            sub = d[(d.matrix == m) & (d.impl == imp)]
            if sub.empty:
                continue
            b = sub.loc[sub.mean_ms.idxmin()]
            parts.append(f"{imp} t={int(b.threads)} {b.mean_ms:.4f}ms {b.speedup_vs_serial:.2f}x err={b.max_rel_err:.2e}")
        print(f"{m:10s} " + " | ".join(parts))

    colors = {"omp_static": "#4C72B0", "omp_guided": "#55A868", "omp_static_f32": "#DD8452"}
    x = np.arange(len(MATRIX_ORDER))
    width = 0.26
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(13.5, 4.8))

    for i, imp in enumerate(impls):
        vals = []
        for m in MATRIX_ORDER:
            r = d[(d.matrix == m) & (d.impl == imp) & (d.threads == 16)]
            vals.append(float(r.mean_ms.iloc[0]) if not r.empty else np.nan)
        bars = a1.bar(x + (i - 1) * width, vals, width, color=colors[imp], label=P2_LABEL[imp])
        for b, v in zip(bars, vals):
            if not np.isnan(v):
                a1.text(b.get_x() + b.get_width() / 2, v * 1.06, f"{v:.2f}",
                        ha="center", va="bottom", fontsize=6.5, rotation=90)
    a1.set_yscale("log")
    a1.set_xticks(x)
    a1.set_xticklabels(MATRIX_ORDER, rotation=15)
    a1.set_ylabel("平均耗时 (ms, log)")
    a1.set_title("16 线程平均耗时")
    a1.set_ylim(top=a1.get_ylim()[1] * 2.2)
    a1.legend(fontsize=7.5)
    a1.grid(True, axis="y", ls=":", alpha=0.5)

    for i, imp in enumerate(impls):
        vals = []
        for m in MATRIX_ORDER:
            sub = d[(d.matrix == m) & (d.impl == imp)]
            vals.append(float(sub.speedup_vs_serial.max()) if not sub.empty else np.nan)
        bars = a2.bar(x + (i - 1) * width, vals, width, color=colors[imp], label=P2_LABEL[imp])
        for b, v in zip(bars, vals):
            if not np.isnan(v):
                a2.text(b.get_x() + b.get_width() / 2, v + 0.04, f"{v:.2f}x",
                        ha="center", va="bottom", fontsize=6.5)
    a2.axhline(1.0, color="gray", ls="--", lw=1)
    a2.set_xticks(x)
    a2.set_xticklabels(MATRIX_ORDER, rotation=15)
    a2.set_ylabel("最佳加速比（相对同会话朴素串行）")
    a2.set_title("各实现最佳线程加速比")
    a2.set_ylim(0, max(d.speedup_vs_serial.max(), 1.0) * 1.25)
    a2.grid(True, axis="y", ls=":", alpha=0.5)

    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_p2.png"), dpi=150)
    plt.close()
    print("已写出 fig_p2.png")


def main():
    df = load_all()
    df_bw = load_bandwidth()
    df_sched = load_schedule()
    df_p2 = load_p2()
    peak_bw = bandwidth_peak(df_bw)
    ref_bw = peak_bw if peak_bw is not None else REF_BW_GBS_FALLBACK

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
    bars = ax.bar(best.matrix, best.speedup_vs_serial, color="#55A868")
    ax.axhline(1.0, color="gray", ls="--", lw=1)
    for b, v in zip(bars, best.speedup_vs_serial):
        ax.text(b.get_x() + b.get_width() / 2, v + 0.05, f"{v:.2f}x",
                ha="center", va="bottom", fontsize=10)
    ax.set_ylabel("加速比（相对朴素串行）")
    ax.set_title("最佳加速比")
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
    ax.set_title("线程扩展性")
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
    cmap = {"serial": "#4C72B0", "serial_unroll": "#C44E52", "omp_static": "#55A868"}
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(13, 4.8))
    a1.bar(x, sel.gflops, color=[cmap[i] for i in sel.impl])
    a1.set_xticks(list(x)); a1.set_xticklabels(labels, rotation=55, ha="right", fontsize=7)
    a1.set_ylabel("GFLOPS"); a1.set_title("双精度浮点吞吐")
    a2.bar(x, sel.bandwidth_gbs, color=[cmap[i] for i in sel.impl])
    a2.set_xticks(list(x)); a2.set_xticklabels(labels, rotation=55, ha="right", fontsize=7)
    a2.set_ylabel("最小流量估算带宽 (GB/s)"); a2.set_title("最小流量带宽")
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_gflops_bw.png"), dpi=150)
    plt.close()

    # ---------- 图4：Roofline 散点（参考线用 STREAM 实测连续流式峰值） ----------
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
    ai_lo, ai_hi = df.ai_theory.min() * 0.985, df.ai_theory.max() * 1.015
    if peak_bw is not None:
        ref_label = f"STREAM 实测连续流式峰值 ~{ref_bw:.1f} GB/s（t=16 triad min）"
        ref_note = "注：参考线为 STREAM 风格微基准实测的连续流式带宽；SpMV 为随机 gather 访存，最小流量估算值低于该峰值"
    else:
        ref_label = f"带宽经验参考 ~{ref_bw:.0f} GB/s（最小流量估算，非峰值）"
        ref_note = "注：缺少 STREAM 实测 CSV，参考线仅为经验量级；参考线非硬件实测上限"
    ax.plot([ai_lo, ai_hi], [ref_bw * ai_lo, ref_bw * ai_hi],
            "k--", lw=1.5, label=ref_label)
    ax.set_xlim(ai_lo, ai_hi)
    ax.set_ylim(0, 9.0)
    ax.set_xlabel("算术强度 AI = 2·nnz / 最小字节流量 (FLOP/Byte)")
    ax.set_ylabel("性能 (GFLOPS)")
    ax.set_title("Roofline 分析")
    ax.legend(fontsize=7.5, loc="upper left")
    ax.grid(True, ls=":", alpha=0.5)
    best16 = df[(df.impl == "omp_static") & (df.threads == 16)]
    for _, r in best16.iterrows():
        ax.annotate(r.matrix, (r.ai_theory, r.gflops), textcoords="offset points",
                    xytext=(7, 3), fontsize=7.5, color="#2E7D32")
    ax.text(0.99, 0.03, ref_note,
            transform=ax.transAxes, ha="right", va="bottom", fontsize=7.5, color="#555")
    plt.tight_layout()
    plt.savefig(os.path.join(FIG, "fig_roofline.png"), dpi=150)
    plt.close()

    # ---------- 图5：STREAM 实测带宽 ----------
    make_bandwidth_fig(df_bw)

    # ---------- 图6：调度策略对比 ----------
    make_schedule_fig(df_sched)

    # ---------- 图7：P2 扩展（guided / float32） ----------
    make_p2_fig(df_p2)

    print(f"\n汇总已写出: {os.path.join(RES, 'summary.csv')}")
    print(f"图表已写出: {FIG}")
    if peak_bw is not None:
        print(f"STREAM 实测峰值参考: {peak_bw:.2f} GB/s")


if __name__ == "__main__":
    main()
