#include "csr.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>
#include <algorithm>
#include <ctime>
#include <omp.h>

using namespace spmv;

struct BenchResult {
    std::string impl;
    int threads = 1;
    int repeat = 0, warmup = 0;
    double mean_ms = 0, min_ms = 0, max_ms = 0, std_ms = 0;
    double gflops = 0, bandwidth_gbs = 0, max_rel_err = 0;
};

static double mean_of(const std::vector<double>& v) {
    return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}

static double stddev_of(const std::vector<double>& v, double m) {
    double s = 0.0;
    for (double x : v) s += (x - m) * (x - m);
    return std::sqrt(s / static_cast<double>(v.size()));
}

int main(int argc, char** argv) {
    std::string mtx, out = "results/bench.csv", name;
    int rows = 20000, cols = 20000, nnz_per_row = 10, seed = 42;
    int repeat = 30, warmup = 10, threads = omp_get_max_threads();
    std::string impl = "both";

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--mtx") mtx = argv[++i];
        else if (a == "--rows") rows = std::stoi(argv[++i]);
        else if (a == "--cols") cols = std::stoi(argv[++i]);
        else if (a == "--nnz-per-row") nnz_per_row = std::stoi(argv[++i]);
        else if (a == "--seed") seed = std::stoi(argv[++i]);
        else if (a == "--repeat") repeat = std::stoi(argv[++i]);
        else if (a == "--warmup") warmup = std::stoi(argv[++i]);
        else if (a == "--threads") threads = std::stoi(argv[++i]);
        else if (a == "--impl") impl = argv[++i];
        else if (a == "--out") out = argv[++i];
        else if (a == "--name") name = argv[++i];
        else { std::cerr << "unknown argument: " << a << "\n"; return 2; }
    }

    CSRMatrix A;
    if (!mtx.empty()) {
        std::string err;
        if (!read_mtx(mtx, A, err)) { std::cerr << err << "\n"; return 1; }
        if (name.empty()) name = mtx;
    } else {
        A = make_random(rows, cols, nnz_per_row, static_cast<unsigned>(seed));
        if (name.empty())
            name = "random_" + std::to_string(rows) + "x" + std::to_string(cols)
                 + "_k" + std::to_string(nnz_per_row);
    }

    std::vector<double> x(A.cols, 1.0), y(A.rows), y_ref(A.rows);
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "matrix=" << name << " rows=" << A.rows << " cols=" << A.cols
              << " nnz=" << A.nnz << "\n";
    std::cout << "repeat=" << repeat << " warmup=" << warmup << " threads=" << threads
              << " impl=" << impl << "\n";

    std::vector<BenchResult> results;

    auto run_one = [&](const std::string& id, int th, auto&& fn) -> BenchResult {
        for (int w = 0; w < warmup; ++w) fn(A, x, y, th);

        std::vector<double> times;
        times.reserve(repeat);
        for (int r = 0; r < repeat; ++r) {
            auto t0 = std::chrono::steady_clock::now();
            fn(A, x, y, th);
            auto t1 = std::chrono::steady_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        }

        BenchResult br;
        br.impl = id;
        br.threads = th;
        br.repeat = repeat;
        br.warmup = warmup;
        br.mean_ms = mean_of(times);
        br.min_ms = *std::min_element(times.begin(), times.end());
        br.max_ms = *std::max_element(times.begin(), times.end());
        br.std_ms = stddev_of(times, br.mean_ms);

        double sec = br.mean_ms / 1000.0;
        br.gflops = 2.0 * static_cast<double>(A.nnz) / sec / 1e9;
        // 理论最小流量：values+col_idx 每非零元、row_ptr 每行、y 每行（仅作带宽上界参考）
        double bytes = static_cast<double>(A.nnz) * (sizeof(double) + sizeof(int))
                     + static_cast<double>(A.rows + 1) * sizeof(int)
                     + static_cast<double>(A.rows) * sizeof(double);
        br.bandwidth_gbs = bytes / sec / 1e9;

        if (id != "serial") {
            spmv_serial(A, x, y_ref, 1);
            br.max_rel_err = max_rel_diff(y, y_ref);
        }
        return br;
    };

    // float32 量化版独立计时：CSR 数值与 x/y 预先转为 float，计时只包含 SpMV 内核（与 double 版同口径）
    auto run_one_f32 = [&](const std::string& id, int th) -> BenchResult {
        CSRMatrixF Af = to_float(A);
        std::vector<float> xf(A.cols, 1.0f), yf(A.rows, 0.0f);
        for (int w = 0; w < warmup; ++w) spmv_omp_static_f32(Af, xf, yf, th);

        std::vector<double> times;
        times.reserve(repeat);
        for (int r = 0; r < repeat; ++r) {
            auto t0 = std::chrono::steady_clock::now();
            spmv_omp_static_f32(Af, xf, yf, th);
            auto t1 = std::chrono::steady_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        }

        BenchResult br;
        br.impl = id;
        br.threads = th;
        br.repeat = repeat;
        br.warmup = warmup;
        br.mean_ms = mean_of(times);
        br.min_ms = *std::min_element(times.begin(), times.end());
        br.max_ms = *std::max_element(times.begin(), times.end());
        br.std_ms = stddev_of(times, br.mean_ms);

        double sec = br.mean_ms / 1000.0;
        br.gflops = 2.0 * static_cast<double>(A.nnz) / sec / 1e9;
        // float32 最小流量：values(4B)+col_idx(4B) 每非零元、row_ptr 4B/行、y 4B/行
        double bytes = static_cast<double>(A.nnz) * (sizeof(float) + sizeof(int))
                     + static_cast<double>(A.rows + 1) * sizeof(int)
                     + static_cast<double>(A.rows) * sizeof(float);
        br.bandwidth_gbs = bytes / sec / 1e9;

        spmv_serial(A, x, y_ref, 1);
        std::vector<double> yf_d(yf.begin(), yf.end());
        br.max_rel_err = max_rel_diff(yf_d, y_ref);
        return br;
    };

    if (impl == "serial" || impl == "both") {
        results.push_back(run_one("serial", 1,
            [](const CSRMatrix& M, const std::vector<double>& xx,
               std::vector<double>& yy, int t) { spmv_serial(M, xx, yy, t); }));
    }
    if (impl == "omp" || impl == "both") {
        results.push_back(run_one("omp", threads,
            [](const CSRMatrix& M, const std::vector<double>& xx,
               std::vector<double>& yy, int t) { spmv_omp(M, xx, yy, t); }));
    }
    if (impl == "omp_static" || impl == "all") {
        results.push_back(run_one("omp_static", threads,
            [](const CSRMatrix& M, const std::vector<double>& xx,
               std::vector<double>& yy, int t) { spmv_omp_static(M, xx, yy, t); }));
    }
    if (impl == "serial_unroll" || impl == "all") {
        results.push_back(run_one("serial_unroll", 1,
            [](const CSRMatrix& M, const std::vector<double>& xx,
               std::vector<double>& yy, int t) { spmv_serial_unroll(M, xx, yy, t); }));
    }
    if (impl == "omp_guided" || impl == "all") {
        results.push_back(run_one("omp_guided", threads,
            [](const CSRMatrix& M, const std::vector<double>& xx,
               std::vector<double>& yy, int t) { spmv_omp_guided(M, xx, yy, t); }));
    }
    if (impl == "omp_static_f32" || impl == "all") {
        results.push_back(run_one_f32("omp_static_f32", threads));
    }

    for (const auto& br : results) {
        std::cout << "[" << br.impl << "] threads=" << br.threads
                  << " mean=" << br.mean_ms << " ms min=" << br.min_ms
                  << " max=" << br.max_ms << " std=" << br.std_ms
                  << " GFLOPS=" << br.gflops << " BW=" << br.bandwidth_gbs << " GB/s";
        if (br.impl != "serial") std::cout << " max_rel_err=" << br.max_rel_err;
        std::cout << "\n";
    }

    // 追加写入 CSV（原始数据入库，便于报告画图与复现）
    std::filesystem::path out_path(out);
    if (!out_path.parent_path().empty())
        std::filesystem::create_directories(out_path.parent_path());
    bool new_file = !std::filesystem::exists(out);
    std::ofstream fout(out, std::ios::app);
    if (!fout) { std::cerr << "cannot write " << out << "\n"; return 1; }
    if (new_file) {
        fout << "timestamp,matrix,impl,threads,rows,cols,nnz,repeat,warmup,"
                "mean_ms,min_ms,max_ms,std_ms,gflops,bandwidth_gbs,max_rel_err\n";
    }
    std::time_t now = std::time(nullptr);
    char tbuf[32];
    std::strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    for (const auto& br : results) {
        fout << tbuf << "," << name << "," << br.impl << "," << br.threads << ","
             << A.rows << "," << A.cols << "," << A.nnz << "," << br.repeat << "," << br.warmup << ","
             << br.mean_ms << "," << br.min_ms << "," << br.max_ms << "," << br.std_ms << ","
             << br.gflops << "," << br.bandwidth_gbs << "," << br.max_rel_err << "\n";
    }
    std::cout << "CSV appended: " << out << "\n";
    return 0;
}
