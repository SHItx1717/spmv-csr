// OpenMP 调度策略对比：同一朴素行并行 SpMV 内核，仅改变 schedule(static/dynamic/guided)，
// 以隔离“调度策略”这一变量（内核体不含 4 路累加器，避免与 omp_static 优化版混淆）。
// 复用 csr 模块的 MTX 读取与串行参考；编译时链接 src/csr.cpp。
// 编译：见 scripts/run_schedule_bench.ps1。
#include "csr.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>
#include <omp.h>

using namespace spmv;

static double mean_of(const std::vector<double>& v) {
    return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}
static double stddev_of(const std::vector<double>& v, double m) {
    double s = 0.0;
    for (double x : v) s += (x - m) * (x - m);
    return std::sqrt(s / static_cast<double>(v.size()));
}

// 三个固定 schedule 内核（pragma 子句需编译期常量）；内核体完全一致，仅调度子句不同。
static void spmv_sched_static(const CSRMatrix& A, const std::vector<double>& x,
                              std::vector<double>& y, int th) {
    #pragma omp parallel for num_threads(th) schedule(static)
    for (int r = 0; r < A.rows; ++r) {
        double sum = 0.0;
        int end = A.row_ptr[r + 1];
        for (int k = A.row_ptr[r]; k < end; ++k)
            sum += A.values[k] * x[A.col_idx[k]];
        y[r] = sum;
    }
}
static void spmv_sched_dynamic(const CSRMatrix& A, const std::vector<double>& x,
                                std::vector<double>& y, int th) {
    #pragma omp parallel for num_threads(th) schedule(dynamic, 1)
    for (int r = 0; r < A.rows; ++r) {
        double sum = 0.0;
        int end = A.row_ptr[r + 1];
        for (int k = A.row_ptr[r]; k < end; ++k)
            sum += A.values[k] * x[A.col_idx[k]];
        y[r] = sum;
    }
}
static void spmv_sched_guided(const CSRMatrix& A, const std::vector<double>& x,
                              std::vector<double>& y, int th) {
    #pragma omp parallel for num_threads(th) schedule(guided)
    for (int r = 0; r < A.rows; ++r) {
        double sum = 0.0;
        int end = A.row_ptr[r + 1];
        for (int k = A.row_ptr[r]; k < end; ++k)
            sum += A.values[k] * x[A.col_idx[k]];
        y[r] = sum;
    }
}

struct SchedResult {
    std::string sched;
    int threads = 1;
    double mean_ms = 0, min_ms = 0, max_ms = 0, std_ms = 0;
    double gflops = 0, bandwidth_gbs = 0, max_rel_err = 0;
};

int main(int argc, char** argv) {
    std::string mtx, out = "results/bench_schedule.csv", name, sched = "all";
    int threads = omp_get_max_threads(), repeat = 30, warmup = 10;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--mtx") mtx = argv[++i];
        else if (a == "--out") out = argv[++i];
        else if (a == "--name") name = argv[++i];
        else if (a == "--sched") sched = argv[++i];
        else if (a == "--threads") threads = std::stoi(argv[++i]);
        else if (a == "--repeat") repeat = std::stoi(argv[++i]);
        else if (a == "--warmup") warmup = std::stoi(argv[++i]);
        else { std::cerr << "unknown argument: " << a << "\n"; return 2; }
    }
    if (mtx.empty()) { std::cerr << "--mtx is required\n"; return 2; }

    CSRMatrix A;
    std::string err;
    if (!read_mtx(mtx, A, err)) { std::cerr << err << "\n"; return 1; }
    if (name.empty()) name = mtx;

    std::vector<double> x(A.cols, 1.0), y(A.rows), y_ref(A.rows);
    spmv_serial(A, x, y_ref, 1);

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "matrix=" << name << " rows=" << A.rows << " cols=" << A.cols
              << " nnz=" << A.nnz << " threads=" << threads << " repeat=" << repeat
              << " warmup=" << warmup << "\n";

    std::vector<SchedResult> results;
    auto run_one = [&](const std::string& id, auto&& fn) {
        for (int w = 0; w < warmup; ++w) fn(A, x, y, threads);

        std::vector<double> times;
        times.reserve(repeat);
        for (int r = 0; r < repeat; ++r) {
            auto t0 = std::chrono::steady_clock::now();
            fn(A, x, y, threads);
            auto t1 = std::chrono::steady_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        }
        SchedResult br;
        br.sched = id;
        br.threads = threads;
        br.mean_ms = mean_of(times);
        br.min_ms = *std::min_element(times.begin(), times.end());
        br.max_ms = *std::max_element(times.begin(), times.end());
        br.std_ms = stddev_of(times, br.mean_ms);
        double sec = br.mean_ms / 1000.0;
        br.gflops = 2.0 * static_cast<double>(A.nnz) / sec / 1e9;
        double bytes = static_cast<double>(A.nnz) * (sizeof(double) + sizeof(int))
                     + static_cast<double>(A.rows + 1) * sizeof(int)
                     + static_cast<double>(A.rows) * sizeof(double);
        br.bandwidth_gbs = bytes / sec / 1e9;
        br.max_rel_err = max_rel_diff(y, y_ref);
        results.push_back(br);
        std::cout << "[" << id << "] t=" << threads << " mean=" << br.mean_ms
                  << "ms min=" << br.min_ms << " GFLOPS=" << br.gflops
                  << " BW=" << br.bandwidth_gbs << " max_rel_err=" << br.max_rel_err << "\n";
    };

    if (sched == "static" || sched == "all") run_one("static", spmv_sched_static);
    if (sched == "dynamic" || sched == "all") run_one("dynamic", spmv_sched_dynamic);
    if (sched == "guided" || sched == "all") run_one("guided", spmv_sched_guided);

    std::filesystem::path out_path(out);
    if (!out_path.parent_path().empty())
        std::filesystem::create_directories(out_path.parent_path());
    bool new_file = !std::filesystem::exists(out);
    std::ofstream fout(out, std::ios::app);
    if (!fout) { std::cerr << "cannot write " << out << "\n"; return 1; }
    if (new_file) {
        fout << "timestamp,matrix,schedule,threads,rows,cols,nnz,repeat,warmup,"
                "mean_ms,min_ms,max_ms,std_ms,gflops,bandwidth_gbs,max_rel_err\n";
    }
    std::time_t now = std::time(nullptr);
    char tbuf[32];
    std::strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    for (const auto& br : results) {
        fout << tbuf << "," << name << "," << br.sched << "," << br.threads << ","
             << A.rows << "," << A.cols << "," << A.nnz << "," << repeat << "," << warmup << ","
             << br.mean_ms << "," << br.min_ms << "," << br.max_ms << "," << br.std_ms << ","
             << br.gflops << "," << br.bandwidth_gbs << "," << br.max_rel_err << "\n";
    }
    std::cout << "CSV appended: " << out << "\n";
    return 0;
}
