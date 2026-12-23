// float32 量化精度分析：对 6 个正式矩阵，分别在“全 1 右端向量”和“固定种子随机右端向量”
// 下比较 spmv_omp_static_f32（float32 存储+float32 累加）与 spmv_serial（double 参考）的误差。
// 指标：max_abs_err（最大绝对误差）、max_rel_elem（最大逐元素相对误差，分母 max(1,|y_ref|)，
// 与 benchmark 同口径）、rel_l2（相对 L2 误差 ||y-y_ref||_2 / ||y_ref||_2）、mean_abs_err。
// 编译：见 scripts/run_f32_accuracy.ps1 或 Makefile。
#include "csr.hpp"

#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace spmv;

struct AccRow {
    std::string matrix, x_mode;
    double max_abs = 0, max_rel_elem = 0, rel_l2 = 0, mean_abs = 0;
};

static AccRow eval_one(const CSRMatrix& A, const CSRMatrixF& F,
                       const std::vector<double>& x, const std::vector<float>& xf,
                       const std::string& name, const std::string& mode) {
    std::vector<double> yref(A.rows, 0.0), ytmp_f_d(A.rows, 0.0);
    std::vector<float> yf(A.rows, 0.0f);
    spmv_serial(A, x, yref, 1);
    spmv_omp_static_f32(F, xf, yf, 1);

    AccRow r;
    r.matrix = name;
    r.x_mode = mode;
    double num = 0.0, den = 0.0, sum_abs = 0.0;
    for (int i = 0; i < A.rows; ++i) {
        double v = static_cast<double>(yf[i]);
        double d = std::fabs(v - yref[i]);
        r.max_abs = std::max(r.max_abs, d);
        r.max_rel_elem = std::max(r.max_rel_elem, d / std::max(1.0, std::fabs(yref[i])));
        num += d * d;
        den += yref[i] * yref[i];
        sum_abs += d;
    }
    r.rel_l2 = std::sqrt(num) / std::max(1e-300, std::sqrt(den));
    r.mean_abs = sum_abs / static_cast<double>(A.rows);
    return r;
}

int main(int argc, char** argv) {
    std::string out = "results/f32_accuracy.csv";
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out") out = argv[++i];
        else { std::cerr << "unknown argument: " << a << "\n"; return 2; }
    }
    const char* mats[6] = {"bcsstk18", "bcsstk30", "bcsstk31", "bcsstk32", "cfd1", "af_shell1"};
    std::vector<AccRow> rows;

    for (const char* m : mats) {
        std::string path = std::string("data/") + m + "/" + m + "/" + m + ".mtx";
        CSRMatrix A;
        std::string err;
        if (!read_mtx(path, A, err)) { std::cerr << err << "\n"; return 1; }
        CSRMatrixF F = to_float(A);

        // 1) 全 1 向量（与主基准相同；对刚度矩阵相当于近似刚体模态，行和可能接近 0）
        std::vector<double> x1(A.cols, 1.0);
        std::vector<float> xf1(A.cols, 1.0f);
        rows.push_back(eval_one(A, F, x1, xf1, m, "ones"));

        // 2) 固定种子 uniform[-1,1] 随机向量（x 也先转 float，模拟 float32 端到端输入）
        std::mt19937 rng(12345);
        std::uniform_real_distribution<double> dist(-1.0, 1.0);
        std::vector<double> xr(A.cols);
        std::vector<float> xrf(A.cols);
        for (int j = 0; j < A.cols; ++j) {
            xr[j] = dist(rng);
            xrf[j] = static_cast<float>(xr[j]);
        }
        rows.push_back(eval_one(A, F, xr, xrf, m, "rand"));
        std::cout << m << " done\n";
    }

    std::time_t now = std::time(nullptr);
    char tbuf[32];
    std::strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));

    bool new_file = false;
    {
        std::ifstream check(out, std::ios::binary);
        new_file = !check.good();
    }
    std::ofstream fout(out, std::ios::app);
    if (!fout) { std::cerr << "cannot write " << out << "\n"; return 1; }
    if (new_file) {
        fout << "timestamp,matrix,x_mode,max_abs_err,max_rel_elem,rel_l2,mean_abs_err\n";
    }
    fout << std::setprecision(10);
    for (const auto& r : rows) {
        fout << tbuf << "," << r.matrix << "," << r.x_mode << "," << r.max_abs << ","
             << r.max_rel_elem << "," << r.rel_l2 << "," << r.mean_abs << "\n";
    }
    std::cout << "CSV appended: " << out << "\n";
    return 0;
}