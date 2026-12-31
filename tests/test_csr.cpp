// 自动化正确性单元测试：CSR 读取（含对称展开 / 重复列合并 / pattern）与各 SpMV 内核一致性。
// 不依赖第三方测试框架；main 返回 0 表示全部通过，非 0 表示存在失败。
// 编译：见 scripts/run_tests.ps1（链接 src/csr.cpp）。
#include "csr.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace spmv;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond) do {                                                        \
    ++g_checks;                                                                 \
    if (!(cond)) {                                                              \
        std::cerr << "  [FAIL] line " << __LINE__ << ": " #cond << "\n";        \
        ++g_failures;                                                           \
    }                                                                           \
} while (0)

// 把一段 Matrix Market 文本写入临时文件，返回路径（测试串行运行，使用固定文件名）。
static std::string write_temp_mtx(const std::string& content) {
    namespace fs = std::filesystem;
    fs::path p = fs::temp_directory_path() / "spmv_csr_test_tmp.mtx";
    { std::ofstream f(p, std::ios::binary); f << content; }
    return p.string();
}

static bool approx(double a, double b, double tol = 1e-12) {
    return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b));
}

// 1) 普通 general 矩阵：维度、行指针、列号、值与排序。
static void test_read_general() {
    std::cout << "[test] read general\n";
    const std::string mtx =
        "%%MatrixMarket matrix coordinate real general\n"
        "3 3 4\n"
        "1 1 2.0\n"
        "1 3 1.0\n"
        "2 2 3.0\n"
        "3 2 4.0\n";
    CSRMatrix A;
    std::string err;
    CHECK(read_mtx(write_temp_mtx(mtx), A, err));
    CHECK(A.rows == 3 && A.cols == 3 && A.nnz == 4);
    CHECK(A.row_ptr == std::vector<int>({0, 2, 3, 4}));
    CHECK(A.col_idx == std::vector<int>({0, 2, 1, 1}));
    CHECK(A.values == std::vector<double>({2.0, 1.0, 3.0, 4.0}));
}

// 2) symmetric 矩阵：上三角三元组应展开为完整对称矩阵（对角不重复镜像）。
static void test_read_symmetric() {
    std::cout << "[test] read symmetric expansion\n";
    const std::string mtx =
        "%%MatrixMarket matrix coordinate real symmetric\n"
        "3 3 3\n"
        "1 1 2.0\n"
        "1 2 1.0\n"
        "2 3 4.0\n";
    CSRMatrix A;
    std::string err;
    CHECK(read_mtx(write_temp_mtx(mtx), A, err));
    // 原始 3 条：对角 1 条 + 2 条非对角，镜像后 nnz = 1 + 2*2 = 5。
    CHECK(A.rows == 3 && A.cols == 3 && A.nnz == 5);
    CHECK(A.row_ptr == std::vector<int>({0, 2, 4, 5}));
    CHECK(A.col_idx == std::vector<int>({0, 1, 0, 2, 1}));
    CHECK(A.values == std::vector<double>({2.0, 1.0, 1.0, 4.0, 4.0}));
}

// 3) 同一行同一列的重复条目应合并求和。
static void test_read_duplicate_merge() {
    std::cout << "[test] duplicate column merge\n";
    const std::string mtx =
        "%%MatrixMarket matrix coordinate real general\n"
        "2 2 3\n"
        "1 1 1.0\n"
        "1 1 2.0\n"
        "2 2 5.0\n";
    CSRMatrix A;
    std::string err;
    CHECK(read_mtx(write_temp_mtx(mtx), A, err));
    CHECK(A.nnz == 2);  // 两条 (0,0) 合并为一条
    CHECK(A.row_ptr == std::vector<int>({0, 1, 2}));
    CHECK(A.col_idx == std::vector<int>({0, 1}));
    CHECK(approx(A.values[0], 3.0));
    CHECK(approx(A.values[1], 5.0));
}

// 4) pattern 矩阵无值，读取后默认值为 1.0。
static void test_read_pattern() {
    std::cout << "[test] pattern default value\n";
    const std::string mtx =
        "%%MatrixMarket matrix coordinate pattern general\n"
        "2 2 2\n"
        "1 1\n"
        "2 2\n";
    CSRMatrix A;
    std::string err;
    CHECK(read_mtx(write_temp_mtx(mtx), A, err));
    CHECK(A.nnz == 2);
    CHECK(A.values == std::vector<double>({1.0, 1.0}));
}

// 5) 串行 SpMV 对手算小矩阵结果正确。
static void test_spmv_serial_hand() {
    std::cout << "[test] serial SpMV hand-computed\n";
    const std::string mtx =
        "%%MatrixMarket matrix coordinate real general\n"
        "3 3 4\n"
        "1 1 2.0\n"
        "1 3 1.0\n"
        "2 2 3.0\n"
        "3 2 4.0\n";
    CSRMatrix A;
    std::string err;
    CHECK(read_mtx(write_temp_mtx(mtx), A, err));
    std::vector<double> x = {1.0, 2.0, 3.0};
    std::vector<double> y(3, 0.0);
    spmv_serial(A, x, y, 1);
    // y0 = 2*1 + 1*3 = 5 ; y1 = 3*2 = 6 ; y2 = 4*2 = 8
    CHECK(approx(y[0], 5.0));
    CHECK(approx(y[1], 6.0));
    CHECK(approx(y[2], 8.0));
}

// 6) 各 OpenMP / 展开内核与串行参考一致（随机矩阵，容差宽松以容纳累加顺序差异）。
static void test_kernels_consistency() {
    std::cout << "[test] kernels consistency vs serial\n";
    CSRMatrix A = make_random(600, 600, 10, 7);
    CHECK(A.rows == 600 && A.nnz == 6000);
    std::vector<double> x(A.cols, 1.0);
    std::vector<double> y_ref(A.rows, 0.0), y(A.rows, 0.0);

    spmv_serial(A, x, y_ref, 1);

    spmv_omp(A, x, y, 4);
    CHECK(max_rel_diff(y, y_ref) < 1e-9);

    spmv_omp(A, x, y, 1);  // 单线程 OpenMP 路径
    CHECK(max_rel_diff(y, y_ref) < 1e-9);

    spmv_omp_static(A, x, y, 4);
    CHECK(max_rel_diff(y, y_ref) < 1e-9);

    spmv_serial_unroll(A, x, y, 1);
    CHECK(max_rel_diff(y, y_ref) < 1e-9);
}

// 7) max_rel_diff 的基本语义。
static void test_max_rel_diff() {
    std::cout << "[test] max_rel_diff semantics\n";
    CHECK(max_rel_diff({1.0, 2.0}, {1.0, 2.0}) == 0.0);
    double d = max_rel_diff({1.0, 2.0}, {1.0, 3.0});
    CHECK(approx(d, 1.0 / 3.0, 1e-12));
}

// 8) guided 内核、float32 量化内核与 make_random 边界保护。
static void test_p2_kernels() {
    std::cout << "[test] guided / float32 kernels and make_random guard\n";
    CSRMatrix A = make_random(240, 240, 8, 11);
    std::vector<double> x(A.cols, 1.0), y_ref(A.rows, 0.0), y(A.rows, 0.0);
    spmv_serial(A, x, y_ref, 1);

    spmv_omp_guided(A, x, y, 4);
    CHECK(max_rel_diff(y, y_ref) < 1e-9);

    CSRMatrixF F = to_float(A);
    CHECK(F.rows == A.rows && F.cols == A.cols && F.nnz == A.nnz);
    CHECK(F.row_ptr == A.row_ptr && F.col_idx == A.col_idx);
    CHECK(F.values.size() == A.values.size());
    std::vector<float> xf(A.cols, 1.0f), yf(A.rows, 0.0f);
    spmv_omp_static_f32(F, xf, yf, 4);
    std::vector<double> yfd(yf.begin(), yf.end());
    CHECK(max_rel_diff(yfd, y_ref) < 1e-4);  // float32 累加精度量级

    // nnz_per_row > cols 时截断为每行 cols 个，不应死循环
    CSRMatrix B = make_random(5, 5, 10, 3);
    CHECK(B.rows == 5 && B.cols == 5 && B.nnz == 25);
}

// 9) MTX 错误路径：缺文件、缺头、非法维度、坏条目、越界、坏值、截断输入。
static void test_read_errors() {
    std::cout << "[test] read error handling\n";
    CSRMatrix A;
    std::string err;
    CHECK(!read_mtx("__spmv_missing_file__.mtx", A, err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!read_mtx(write_temp_mtx("3 3 1\n1 1 1.0\n"), A, err));
    CHECK(err.find("header") != std::string::npos);
    err.clear();
    CHECK(!read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate real general\n0 3 0\n"), A, err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate real general\n2 2 2\n1 x 1.0\n"), A, err));
    CHECK(!err.empty());
    err.clear();
    CHECK(!read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate real general\n2 2 1\n1 3 1.0\n"), A, err));
    CHECK(err.find("out of range") != std::string::npos);
    err.clear();
    CHECK(!read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate real general\n2 2 1\n1 1 abc\n"), A, err));
    CHECK(err.find("bad value") != std::string::npos);
    err.clear();
    CHECK(!read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate real general\n2 2 3\n1 1 1.0\n"), A, err));
    CHECK(err.find("unexpected end") != std::string::npos);
}

// 10) 空矩阵、对称 pattern、矩形/空行/乱序重复项，以及线程数大于行数。
static void test_edge_cases() {
    std::cout << "[test] empty / symmetric pattern / rectangular / skew rows\n";
    CSRMatrix A;
    std::string err;
    CHECK(read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate real general\n3 5 0\n"), A, err));
    CHECK(A.rows == 3 && A.cols == 5 && A.nnz == 0);
    CHECK(A.row_ptr == std::vector<int>({0, 0, 0, 0}));
    std::vector<double> x5(5, 1.0), y3(3, 7.0);
    spmv_serial(A, x5, y3, 1);
    CHECK(y3 == std::vector<double>({0.0, 0.0, 0.0}));
    std::fill(y3.begin(), y3.end(), 7.0);
    spmv_omp_static(A, x5, y3, 8);  // 线程数 > 行数
    CHECK(y3 == std::vector<double>({0.0, 0.0, 0.0}));

    err.clear();
    CHECK(read_mtx(write_temp_mtx("%%MatrixMarket matrix coordinate pattern symmetric\n3 3 2\n1 2\n2 3\n"), A, err));
    CHECK(A.nnz == 4);
    CHECK(A.row_ptr == std::vector<int>({0, 1, 3, 4}));
    CHECK(A.col_idx == std::vector<int>({1, 0, 2, 1}));
    CHECK(A.values == std::vector<double>({1.0, 1.0, 1.0, 1.0}));

    err.clear();
    const std::string mtx =
        "%%MatrixMarket matrix coordinate real general\n"
        "4 6 5\n"
        "1 4 2.0\n"
        "1 1 1.0\n"
        "1 4 3.0\n"
        "3 6 -1.0\n"
        "4 2 4.0\n";
    CHECK(read_mtx(write_temp_mtx(mtx), A, err));
    CHECK(A.rows == 4 && A.cols == 6 && A.nnz == 4);  // 重复 (1,4) 合并
    CHECK(A.row_ptr == std::vector<int>({0, 2, 2, 3, 4}));
    CHECK(A.col_idx == std::vector<int>({0, 3, 5, 1}));
    CHECK(approx(A.values[1], 5.0));
    std::vector<double> x6 = {1, 2, 3, 4, 5, 6};
    std::vector<double> yref(4, 0.0), y(4, 0.0);
    spmv_serial(A, x6, yref, 1);
    CHECK(approx(yref[0], 21.0));
    CHECK(approx(yref[1], 0.0));
    CHECK(approx(yref[2], -6.0));
    CHECK(approx(yref[3], 8.0));
    spmv_serial_unroll(A, x6, y, 1);
    CHECK(max_rel_diff(y, yref) < 1e-12);
    spmv_omp_static(A, x6, y, 8);  // 线程数 > 行数
    CHECK(max_rel_diff(y, yref) < 1e-12);
    spmv_omp_guided(A, x6, y, 8);
    CHECK(max_rel_diff(y, yref) < 1e-12);
    CSRMatrixF F = to_float(A);
    std::vector<float> xf(x6.begin(), x6.end()), yf(4, 0.0f);
    spmv_omp_static_f32(F, xf, yf, 8);
    std::vector<double> yfd(yf.begin(), yf.end());
    CHECK(max_rel_diff(yfd, yref) < 1e-5);
}

// 11) make_random 非法参数与零非零元边界。
static void test_make_random_invalid() {
    std::cout << "[test] make_random invalid args and zero nnz\n";
    bool threw = false;
    try { (void)make_random(0, 3, 1, 7); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { (void)make_random(3, 3, -1, 7); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CSRMatrix Z = make_random(3, 3, 0, 7);
    CHECK(Z.nnz == 0 && Z.row_ptr == std::vector<int>({0, 0, 0, 0}));
    std::vector<double> xz(3, 1.0), yz(3, 9.0);
    spmv_omp_static(Z, xz, yz, 4);
    CHECK(yz == std::vector<double>({0.0, 0.0, 0.0}));
}

int main() {
    std::cout << "=== SpMV/CSR unit tests ===\n";
    test_read_general();
    test_read_symmetric();
    test_read_duplicate_merge();
    test_read_pattern();
    test_spmv_serial_hand();
    test_kernels_consistency();
    test_max_rel_diff();
    test_p2_kernels();
    test_read_errors();
    test_edge_cases();
    test_make_random_invalid();

    namespace fs = std::filesystem;
    std::error_code ec;
    fs::remove(fs::temp_directory_path() / "spmv_csr_test_tmp.mtx", ec);

    std::cout << "----------------------------\n";
    std::cout << "checks=" << g_checks << " failures=" << g_failures << "\n";
    if (g_failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cerr << "TESTS FAILED\n";
    return 1;
}
