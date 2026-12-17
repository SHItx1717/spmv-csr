# 数据目录说明

本目录存放 SpMV/CSR 基准使用的稀疏矩阵输入。**大文件不提交到 Git**（见 `.gitignore`），
仅提交本说明、下载脚本与校验信息，保证可复现。

## 数据来源

- 主要来源：**SuiteSparse Matrix Collection**（原 University of Florida Sparse Matrix Collection）
  官网：https://sparse.tamu.edu/
  格式：Matrix Market（`.mtx`，文本）或压缩包（`.mtx.gz`）。
- 许可：各矩阵的许可不同（常见为 CC BY 4.0 / BSD / 公有领域等），**每个矩阵必须在
  `data/sources.md` 中记录出处、版本、许可与下载 URL**，不得笼统标注。
- 补充：内置随机稀疏矩阵（`make_random`）仅用于冒烟测试与正确性校验，不作为正式性能结论依据。

## 选样原则（覆盖不同稀疏度与结构）

正式实验选取 4–6 个矩阵，覆盖：

1. 小规模、规则结构（如结构化稀疏矩阵）；
2. 中等规模、非规则行宽（负载不均，考验动态调度）；
3. 大规模、低稀疏度（内存带宽受限，贴近 Roofline 带宽墙）；
4. 对称矩阵（验证 symmetric 展开与正确性）。

## 复现步骤

1. 按 `data/sources.md` 中的 URL 下载矩阵到本目录；
2. 若为 `.mtx.gz`，用 `tar -xzf xxx.mtx.gz` 或 7-Zip 解压为 `.mtx`；
3. 运行 `pwsh -File scripts/run_bench.ps1 -Mtx data/<matrix>.mtx -Name <matrix> ...`。

> 注意：Matrix Market 对称矩阵只给出上三角（或下三角），读取器会自动展开为完整矩阵；
> 展开后的 nnz 与原始文件记录的 nnz 不同，报告中以程序实际读入的 `nnz` 为准。
