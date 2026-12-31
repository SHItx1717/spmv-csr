#include "csr.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <random>
#include <cmath>
#include <unordered_set>
#include <climits>
#include <stdexcept>

namespace spmv {

bool read_mtx(const std::string& path, CSRMatrix& out, std::string& err) {
    std::ifstream fin(path);
    if (!fin) { err = "cannot open file: " + path; return false; }

    std::string line;
    bool header_found = false, symmetric = false, pattern = false;
    int nrows = 0, ncols = 0;
    long long nnz = 0;

    // 1) 解析头部与维度行
    while (std::getline(fin, line)) {
        if (line.empty()) continue;
        if (line[0] == '%') {
            if (!header_found && line.rfind("%%MatrixMarket", 0) == 0) {
                header_found = true;
                std::string h = line;
                std::transform(h.begin(), h.end(), h.begin(),
                               [](unsigned char c) { return std::tolower(c); });
                if (h.find("symmetric") != std::string::npos) symmetric = true;
                if (h.find("pattern") != std::string::npos) pattern = true;
            }
            continue;
        }
        std::istringstream iss(line);
        if (!(iss >> nrows >> ncols >> nnz)) { err = "bad dimension line: " + line; return false; }
        break;
    }
    if (!header_found) { err = "missing Matrix Market header"; return false; }
    if (nrows <= 0 || ncols <= 0 || nnz < 0) { err = "invalid dimensions"; return false; }

    // 2) 读取三元组，按行暂存；symmetric 矩阵展开为完整矩阵
    std::vector<std::vector<std::pair<int, double>>> rows(nrows);
    long long read_count = 0;
    while (read_count < nnz && std::getline(fin, line)) {
        if (line.empty() || line[0] == '%') continue;
        std::istringstream iss(line);
        int i = 0, j = 0;
        double v = 1.0;
        if (!(iss >> i >> j)) { err = "bad entry line: " + line; return false; }
        if (!pattern) {
            if (!(iss >> v)) { err = "bad value in line: " + line; return false; }
        }
        --i; --j; // 1-based -> 0-based
        if (i < 0 || i >= nrows || j < 0 || j >= ncols) { err = "index out of range"; return false; }
        rows[i].push_back({j, v});
        if (symmetric && i != j) rows[j].push_back({i, v});
        ++read_count;
    }
    if (read_count != nnz) {
        err = "unexpected end of file: expected " + std::to_string(nnz) +
              " entries, got " + std::to_string(read_count);
        return false;
    }

    // 3) 每行按列排序、合并重复列，构造 CSR
    out.rows = nrows;
    out.cols = ncols;
    out.row_ptr.assign(nrows + 1, 0);
    out.col_idx.clear();
    out.values.clear();
    long long total = 0;
    for (int r = 0; r < nrows; ++r) {
        auto& vec = rows[r];
        std::sort(vec.begin(), vec.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<std::pair<int, double>> merged;
        merged.reserve(vec.size());
        for (const auto& p : vec) {
            if (!merged.empty() && merged.back().first == p.first)
                merged.back().second += p.second;
            else
                merged.push_back(p);
        }
        rows[r].swap(merged);
        if (total > INT_MAX) { err = "nnz exceeds int32; need int64 indexing"; return false; }
        out.row_ptr[r] = static_cast<int>(total);
        total += static_cast<long long>(rows[r].size());
    }
    if (total > INT_MAX) { err = "nnz exceeds int32; need int64 indexing"; return false; }
    out.row_ptr[nrows] = static_cast<int>(total);
    out.nnz = total;

    out.col_idx.reserve(static_cast<size_t>(total));
    out.values.reserve(static_cast<size_t>(total));
    for (int r = 0; r < nrows; ++r) {
        for (const auto& p : rows[r]) {
            out.col_idx.push_back(p.first);
            out.values.push_back(p.second);
        }
    }
    return true;
}

CSRMatrix make_random(int rows, int cols, int nnz_per_row, unsigned seed) {
    if (rows <= 0 || cols <= 0 || nnz_per_row < 0)
        throw std::invalid_argument("make_random: rows/cols must be > 0 and nnz_per_row >= 0");
    // 每行最多 cols 个不同列，超过则截断，避免采样循环永不终止
    if (nnz_per_row > cols) nnz_per_row = cols;
    CSRMatrix A;
    A.rows = rows;
    A.cols = cols;
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> dist(-1.0, 1.0);
    A.row_ptr.resize(rows + 1);

    long long total = 0;
    for (int r = 0; r < rows; ++r) {
        A.row_ptr[r] = static_cast<int>(total);
        std::vector<int> cs;
        cs.reserve(nnz_per_row);
        std::unordered_set<int> seen;
        seen.reserve(static_cast<size_t>(nnz_per_row) * 2);
        while (static_cast<int>(cs.size()) < nnz_per_row) {
            int c = static_cast<int>(rng() % static_cast<unsigned>(cols));
            if (seen.insert(c).second) cs.push_back(c);
        }
        std::sort(cs.begin(), cs.end());
        for (int c : cs) {
            A.col_idx.push_back(c);
            A.values.push_back(dist(rng));
            ++total;
        }
    }
    A.row_ptr[rows] = static_cast<int>(total);
    A.nnz = total;
    return A;
}

void spmv_serial(const CSRMatrix& A, const std::vector<double>& x,
                 std::vector<double>& y, int threads) {
    (void)threads;
    for (int r = 0; r < A.rows; ++r) {
        double sum = 0.0;
        int end = A.row_ptr[r + 1];
        for (int k = A.row_ptr[r]; k < end; ++k) {
            sum += A.values[k] * x[A.col_idx[k]];
        }
        y[r] = sum;
    }
}

void spmv_omp(const CSRMatrix& A, const std::vector<double>& x,
              std::vector<double>& y, int threads) {
    #pragma omp parallel for num_threads(threads) schedule(dynamic, 1)
    for (int r = 0; r < A.rows; ++r) {
        double sum = 0.0;
        int end = A.row_ptr[r + 1];
        for (int k = A.row_ptr[r]; k < end; ++k) {
            sum += A.values[k] * x[A.col_idx[k]];
        }
        y[r] = sum;
    }
}

// 行内 4 路累加：把单个 sum 的串行依赖链拆成 4 条独立链，便于 CPU 乱序/向量化
static inline double row_dot_unroll4(const CSRMatrix& A, const std::vector<double>& x, int r) {
    int begin = A.row_ptr[r];
    int end   = A.row_ptr[r + 1];
    int k = begin;
    double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
    for (; k + 3 < end; k += 4) {
        s0 += A.values[k]     * x[A.col_idx[k]];
        s1 += A.values[k + 1] * x[A.col_idx[k + 1]];
        s2 += A.values[k + 2] * x[A.col_idx[k + 2]];
        s3 += A.values[k + 3] * x[A.col_idx[k + 3]];
    }
    double sum = (s0 + s1) + (s2 + s3);
    for (; k < end; ++k) sum += A.values[k] * x[A.col_idx[k]];
    return sum;
}

// V1：静态行块调度。FEM/结构类对称矩阵各行非零数较均匀，static 把行均分到线程，
// 避免 schedule(dynamic,1) 对每行一次的原子调度开销（朴素 omp 在 t=1 都显著变慢）。
void spmv_omp_static(const CSRMatrix& A, const std::vector<double>& x,
                     std::vector<double>& y, int threads) {
    #pragma omp parallel for num_threads(threads) schedule(static)
    for (int r = 0; r < A.rows; ++r) {
        y[r] = row_dot_unroll4(A, x, r);
    }
}

// V1b：与 V1 完全相同的行内 4 路累加器，仅换 schedule(guided)，用于在正式实现中量化调度差异。
void spmv_omp_guided(const CSRMatrix& A, const std::vector<double>& x,
                     std::vector<double>& y, int threads) {
    #pragma omp parallel for num_threads(threads) schedule(guided)
    for (int r = 0; r < A.rows; ++r) {
        y[r] = row_dot_unroll4(A, x, r);
    }
}

static inline float row_dot_unroll4_f32(const CSRMatrixF& A, const std::vector<float>& x, int r) {
    int begin = A.row_ptr[r];
    int end   = A.row_ptr[r + 1];
    int k = begin;
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    for (; k + 3 < end; k += 4) {
        s0 += A.values[k]     * x[A.col_idx[k]];
        s1 += A.values[k + 1] * x[A.col_idx[k + 1]];
        s2 += A.values[k + 2] * x[A.col_idx[k + 2]];
        s3 += A.values[k + 3] * x[A.col_idx[k + 3]];
    }
    float sum = (s0 + s1) + (s2 + s3);
    for (; k < end; ++k) sum += A.values[k] * x[A.col_idx[k]];
    return sum;
}

CSRMatrixF to_float(const CSRMatrix& A) {
    CSRMatrixF F;
    F.rows = A.rows;
    F.cols = A.cols;
    F.nnz = A.nnz;
    F.row_ptr = A.row_ptr;
    F.col_idx = A.col_idx;
    F.values.resize(A.values.size());
    for (size_t i = 0; i < A.values.size(); ++i)
        F.values[i] = static_cast<float>(A.values[i]);
    return F;
}

// float32 量化版：values/x/y 用 float（每非零元 values+col_idx 8B），静态调度 + 行内 4 路累加。
void spmv_omp_static_f32(const CSRMatrixF& A, const std::vector<float>& x,
                         std::vector<float>& y, int threads) {
    #pragma omp parallel for num_threads(threads) schedule(static)
    for (int r = 0; r < A.rows; ++r) {
        y[r] = row_dot_unroll4_f32(A, x, r);
    }
}

// V2：纯串行 + 4 路累加器（无 OpenMP 开销），用于衡量行内 ILP/展开的收益。
void spmv_serial_unroll(const CSRMatrix& A, const std::vector<double>& x,
                        std::vector<double>& y, int threads) {
    (void)threads;
    for (int r = 0; r < A.rows; ++r) {
        y[r] = row_dot_unroll4(A, x, r);
    }
}

double max_rel_diff(const std::vector<double>& a, const std::vector<double>& b) {
    double m = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        double d = std::fabs(a[i] - b[i]);
        double denom = std::max(1.0, std::fabs(b[i]));
        m = std::max(m, d / denom);
    }
    return m;
}

} // namespace spmv
