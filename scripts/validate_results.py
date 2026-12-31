#!/usr/bin/env python3
"""Validate committed SpMV/CSR benchmark results and the CI smoke CSV.

Uses only the Python standard library so it can run in GitHub Actions and on a
bare Python installation without matplotlib/pandas. Exits 0 only when every
structural, numeric-consistency and figure check passes.
"""
import argparse
import csv
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RESULTS = os.path.join(ROOT, "results")

MATRICES = {"bcsstk18", "bcsstk30", "bcsstk31", "bcsstk32", "cfd1", "af_shell1"}
FIGURES = [
    "fig_speedup.png",
    "fig_thread_scaling.png",
    "fig_gflops_bw.png",
    "fig_bandwidth.png",
    "fig_schedule.png",
    "fig_p2.png",
    "fig_roofline.png",
]


class ValidationError(Exception):
    pass


def fail(msg):
    raise ValidationError(msg)


def load_csv(path):
    if not os.path.isfile(path):
        fail(f"missing file: {path}")
    with open(path, newline="", encoding="utf-8-sig") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            fail(f"empty CSV or missing header: {path}")
        rows = []
        for idx, row in enumerate(reader, start=2):
            if None in row:
                fail(f"{os.path.basename(path)}:{idx}: extra column(s)")
            for key, val in row.items():
                if val is None or val == "":
                    fail(f"{os.path.basename(path)}:{idx}: empty value in column {key!r}")
            rows.append(row)
    if not rows:
        fail(f"no data rows: {path}")
    return reader.fieldnames, rows


def as_float(row, col, path):
    try:
        v = float(row[col])
    except (KeyError, ValueError):
        fail(f"{os.path.basename(path)}: bad numeric value in column {col!r}")
    if not math.isfinite(v):
        fail(f"{os.path.basename(path)}: non-finite value in column {col!r}: {row[col]!r}")
    return v


def require_columns(fields, cols, path):
    missing = [c for c in cols if c not in fields]
    if missing:
        fail(f"{os.path.basename(path)}: missing column(s): {', '.join(missing)}")


def close(a, b, rel=5e-3, abs_tol=1e-9):
    return abs(a - b) <= max(abs_tol, rel * max(abs(a), abs(b)))


def validate_summary():
    path = os.path.join(RESULTS, "summary.csv")
    fields, rows = load_csv(path)
    require_columns(
        fields,
        [
            "matrix", "impl", "threads", "rows", "cols", "nnz",
            "mean_ms", "min_ms", "max_ms", "gflops", "bandwidth_gbs",
            "max_rel_err", "serial_ms", "speedup_vs_serial",
        ],
        path,
    )
    by_matrix = {}
    for r in rows:
        m = r["matrix"]
        if m not in MATRICES:
            fail(f"summary.csv: unexpected matrix {m!r}")
        mean_ms = as_float(r, "mean_ms", path)
        min_ms = as_float(r, "min_ms", path)
        max_ms = as_float(r, "max_ms", path)
        serial_ms = as_float(r, "serial_ms", path)
        speedup = as_float(r, "speedup_vs_serial", path)
        gflops = as_float(r, "gflops", path)
        nnz = as_float(r, "nnz", path)
        max_err = as_float(r, "max_rel_err", path)
        if not (mean_ms > 0 and serial_ms > 0 and min_ms > 0 and max_ms > 0):
            fail(f"summary.csv: non-positive timing for {m}/{r['impl']}")
        if not (min_ms <= mean_ms * 1.02 and mean_ms <= max_ms * 1.02):
            fail(f"summary.csv: min/mean/max ordering violated for {m}/{r['impl']}")
        if not close(speedup, serial_ms / mean_ms):
            fail(f"summary.csv: speedup mismatch for {m}/{r['impl']} t={r['threads']}")
        if not close(gflops, 2.0 * nnz / (mean_ms * 1e6), rel=2e-2, abs_tol=1e-6):
            fail(f"summary.csv: GFLOPS formula mismatch for {m}/{r['impl']} t={r['threads']}")
        if max_err < 0:
            fail(f"summary.csv: negative max_rel_err for {m}/{r['impl']}")
        by_matrix.setdefault(m, []).append(r)

    if set(by_matrix) != MATRICES:
        fail(f"summary.csv: matrices mismatch: {sorted(set(by_matrix))}")
    serial_baseline = {}
    best = {}
    for m, rs in by_matrix.items():
        impls = {r["impl"] for r in rs}
        for need in ("serial", "serial_unroll", "omp", "omp_static"):
            if need not in impls:
                fail(f"summary.csv: {m} missing implementation {need!r}")
        for need in ("omp", "omp_static"):
            ts = {int(r["threads"]) for r in rs if r["impl"] == need}
            if ts != {1, 2, 4, 8, 16}:
                fail(f"summary.csv: {m}/{need} thread set is {sorted(ts)}")
        serial_rows = [r for r in rs if r["impl"] == "serial"]
        if len(serial_rows) != 1:
            fail(f"summary.csv: expected exactly one serial row for {m}")
        serial_baseline[m] = as_float(serial_rows[0], "mean_ms", path)
        best[m] = max(as_float(r, "speedup_vs_serial", path) for r in rs)
    lo, hi = min(best.values()), max(best.values())
    if not (2.0 <= lo <= 2.5 and 3.8 <= hi <= 4.1):
        fail(f"summary.csv: double best speedup range out of expected bounds: {lo:.2f}-{hi:.2f}")
    print(f"[OK] summary.csv: {len(rows)} rows, 6 matrices, double best speedup {lo:.2f}x-{hi:.2f}x")
    return serial_baseline


def validate_p2(serial_baseline):
    path = os.path.join(RESULTS, "p2_summary.csv")
    fields, rows = load_csv(path)
    require_columns(
        fields,
        [
            "matrix", "impl", "threads", "mean_ms", "min_ms", "max_ms",
            "gflops", "bandwidth_gbs", "max_rel_err", "serial_ms",
            "speedup_vs_serial", "static16_ms", "speedup_vs_static16",
        ],
        path,
    )
    by_matrix = {}
    for r in rows:
        m = r["matrix"]
        if m not in MATRICES:
            fail(f"p2_summary.csv: unexpected matrix {m!r}")
        mean_ms = as_float(r, "mean_ms", path)
        serial_ms = as_float(r, "serial_ms", path)
        static16_ms = as_float(r, "static16_ms", path)
        speedup = as_float(r, "speedup_vs_serial", path)
        s16 = as_float(r, "speedup_vs_static16", path)
        max_err = as_float(r, "max_rel_err", path)
        if not (mean_ms > 0 and serial_ms > 0 and static16_ms > 0):
            fail(f"p2_summary.csv: non-positive timing for {m}/{r['impl']}")
        if not close(speedup, serial_ms / mean_ms):
            fail(f"p2_summary.csv: speedup mismatch for {m}/{r['impl']} t={r['threads']}")
        if not close(s16, static16_ms / mean_ms):
            fail(f"p2_summary.csv: static16 speedup mismatch for {m}/{r['impl']} t={r['threads']}")
        if max_err < 0:
            fail(f"p2_summary.csv: negative max_rel_err for {m}/{r['impl']}")
        by_matrix.setdefault(m, []).append(r)

    if set(by_matrix) != MATRICES:
        fail(f"p2_summary.csv: matrices mismatch: {sorted(set(by_matrix))}")
    f32_best = {}
    for m, rs in by_matrix.items():
        impls = {r["impl"] for r in rs}
        for need in ("serial", "omp_static", "omp_guided", "omp_static_f32"):
            if need not in impls:
                fail(f"p2_summary.csv: {m} missing implementation {need!r}")
        f32_rows = [r for r in rs if r["impl"] == "omp_static_f32"]
        # 总加速比口径：P2 float32 最佳耗时相对正式主基线（summary.csv）的朴素串行耗时。
        f32_best[m] = max(serial_baseline[m] / as_float(r, "mean_ms", path) for r in f32_rows)
    lo, hi = min(f32_best.values()), max(f32_best.values())
    mean = sum(f32_best.values()) / len(f32_best)
    if not (3.0 <= lo <= 3.3 and 5.2 <= hi <= 5.6):
        fail(f"p2_summary.csv: float32 total speedup range out of expected bounds: {lo:.2f}-{hi:.2f}")
    print(
        f"[OK] p2_summary.csv: {len(rows)} rows, float32 best total speedup vs formal baseline serial "
        f"{lo:.2f}x-{hi:.2f}x (mean {mean:.2f}x)"
    )
    return lo, hi


def validate_f32_accuracy():
    path = os.path.join(RESULTS, "f32_accuracy.csv")
    fields, rows = load_csv(path)
    require_columns(
        fields,
        ["matrix", "x_mode", "max_abs_err", "max_rel_elem", "rel_l2", "mean_abs_err"],
        path,
    )
    seen = set()
    for r in rows:
        m, mode = r["matrix"], r["x_mode"]
        if m not in MATRICES or mode not in ("ones", "rand"):
            fail(f"f32_accuracy.csv: unexpected pair {m!r}/{mode!r}")
        seen.add((m, mode))
        abs_err = as_float(r, "max_abs_err", path)
        max_rel = as_float(r, "max_rel_elem", path)
        rel_l2 = as_float(r, "rel_l2", path)
        mean_abs = as_float(r, "mean_abs_err", path)
        if abs_err < 0 or max_rel < 0 or rel_l2 < 0 or mean_abs < 0:
            fail(f"f32_accuracy.csv: negative error metric for {m}/{mode}")
        if mode == "rand" and rel_l2 > 1e-6:
            fail(f"f32_accuracy.csv: random-RHS relative L2 error too large for {m}: {rel_l2}")
    expected = {(m, mode) for m in MATRICES for mode in ("ones", "rand")}
    if seen != expected:
        fail(f"f32_accuracy.csv: matrix/mode coverage mismatch: {sorted(expected - seen)}")
    ones = {r["matrix"]: r for r in rows if r["x_mode"] == "ones"}
    if as_float(ones["bcsstk18"], "max_rel_elem", path) < 10.0:
        fail("f32_accuracy.csv: expected strong cancellation signal for bcsstk18 (ones)")
    if as_float(ones["af_shell1"], "max_rel_elem", path) < 0.01:
        fail("f32_accuracy.csv: expected cancellation signal for af_shell1 (ones)")
    print(f"[OK] f32_accuracy.csv: {len(rows)} rows (6 matrices x 2 RHS modes)")


def validate_figures():
    missing = []
    for name in FIGURES:
        p = os.path.join(RESULTS, "figures", name)
        if not os.path.isfile(p) or os.path.getsize(p) < 5000:
            missing.append(name)
    if missing:
        fail(f"figures: missing or too small: {', '.join(missing)}")
    print(f"[OK] figures: {len(FIGURES)} PNG files present")


def validate_smoke(path):
    fields, rows = load_csv(path)
    require_columns(fields, ["matrix", "impl", "threads", "mean_ms", "gflops", "bandwidth_gbs", "max_rel_err"], path)
    known = {"serial", "omp", "omp_static", "serial_unroll", "omp_guided", "omp_static_f32"}
    impls = set()
    for r in rows:
        if r["impl"] not in known:
            fail(f"{os.path.basename(path)}: unknown impl {r['impl']!r}")
        impls.add(r["impl"])
        mean_ms = as_float(r, "mean_ms", path)
        max_err = as_float(r, "max_rel_err", path)
        as_float(r, "gflops", path)
        as_float(r, "bandwidth_gbs", path)
        if mean_ms <= 0:
            fail(f"{os.path.basename(path)}: non-positive mean_ms for {r['impl']}")
        if max_err < 0 or max_err > 1e-3:
            fail(f"{os.path.basename(path)}: unexpected max_rel_err for {r['impl']}: {max_err}")
    if len(rows) < 2:
        fail(f"{os.path.basename(path)}: expected at least 2 result rows, got {len(rows)}")
    print(f"[OK] smoke CSV: {len(rows)} rows, impls={','.join(sorted(impls))}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--smoke", metavar="CSV", help="optional smoke benchmark CSV to validate")
    args = parser.parse_args()
    try:
        serial_baseline = validate_summary()
        validate_p2(serial_baseline)
        validate_f32_accuracy()
        validate_figures()
        if args.smoke:
            validate_smoke(os.path.abspath(args.smoke))
    except ValidationError as exc:
        print(f"[FAIL] {exc}", file=sys.stderr)
        return 1
    print("ALL RESULT CHECKS PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
