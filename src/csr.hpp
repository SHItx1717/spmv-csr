#pragma once
#include <vector>
#include <string>

namespace spmv {

// CSR 稀疏矩阵（double 数值，int32 列索引/行指针；适用于 nnz < 2^31 的中小规模矩阵）
struct CSRMatrix {
    int rows = 0;
    int cols = 0;
    long long nnz = 0;
    std::vector<int> row_ptr;   // 长度 rows+1，row_ptr[r] 为第 r 行在 col_idx/values 中的起始下标
    std::vector<int> col_idx;   // 长度 nnz，每个非零元的列号
    std::vector<double> values; // 长度 nnz，每个非零元的值
};

// 读取 Matrix Market 文本格式（.mtx），支持 coordinate real/integer/pattern 与 symmetric
bool read_mtx(const std::string& path, CSRMatrix& out, std::string& err);

// 生成随机稀疏矩阵（每行约 nnz_per_row 个非零元，值均匀分布于 [-1,1]），用于冒烟测试
CSRMatrix make_random(int rows, int cols, int nnz_per_row, unsigned seed);

// y = A * x；threads 仅 OpenMP 版本使用，串行版本忽略该参数
void spmv_serial(const CSRMatrix& A, const std::vector<double>& x,
                 std::vector<double>& y, int threads = 1);
void spmv_omp(const CSRMatrix& A, const std::vector<double>& x,
              std::vector<double>& y, int threads);

// 优化版 V1：OpenMP 静态行块调度（避免 dynamic,1 的 per-row 调度开销）+ 行内 4 路累加器
void spmv_omp_static(const CSRMatrix& A, const std::vector<double>& x,
                     std::vector<double>& y, int threads);

// 优化版 V2：串行行内 4 路累加器 + 循环展开（打破 sum 依赖链，提升 ILP）
void spmv_serial_unroll(const CSRMatrix& A, const std::vector<double>& x,
                        std::vector<double>& y, int threads = 1);

// 两个结果向量的最大相对误差（分母至少为 1，避免零向量除零）
double max_rel_diff(const std::vector<double>& a, const std::vector<double>& b);

} // namespace spmv
