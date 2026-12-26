# 矩阵数据来源与许可（核心仓库自包含登记）

正式实验矩阵均来自 **SuiteSparse Matrix Collection**（原 University of Florida Sparse Matrix Collection）：
<https://sparse.tamu.edu/>

## 许可（已核实）

据官网 About 页 <https://sparse.tamu.edu/about> 明确说明：**“The matrices themselves are under the CC-BY 4.0 License.”**
即矩阵数据本身采用 **Creative Commons Attribution 4.0（CC-BY 4.0）**，使用时须署名来源：

- Kolodziej et al., *The SuiteSparse Matrix Collection Website Interface*, JOSS 4(35):1244, 2019, DOI 10.21105/joss.01244；
- Timothy A. Davis and Yifan Hu, *The University of Florida Sparse Matrix Collection*, ACM TOMS 38(1), Article 1, 2011, DOI 10.1145/2049662.2049663。

访问 / 下载日期（版本标识）：**2026-12-17**。该数据集未发布单独语义版本号，以该日官网下载的矩阵文件为版本快照，`.mtx` 文件头保留组名、年份与原始出处。本项目仅在本地实验使用，**未重新分发**原始矩阵文件
（`data/` 下的矩阵目录与压缩包被 `.gitignore` 忽略，仅提交本说明与下载脚本）。

## 矩阵登记表（nnz 为程序对 symmetric 矩阵展开后实际读入的值）

| 矩阵名 | 组 | 行数=列数 | nnz（程序读入） | 类型 / 领域 | 年份 | 详情页 | 下载包 |
|---|---|---:|---:|---|---:|---|---|
| bcsstk18 | HB | 11,948 | 149,090 | 结构工程刚度矩阵 | 1986 | <https://sparse.tamu.edu/HB/bcsstk18> | <https://sparse.tamu.edu/MM/HB/bcsstk18.tar.gz> |
| bcsstk30 | HB | 28,924 | 2,043,492 | 结构工程（海上平台 MSC NASTRAN） | 1986 | <https://sparse.tamu.edu/HB/bcsstk30> | <https://sparse.tamu.edu/MM/HB/bcsstk30.tar.gz> |
| bcsstk31 | HB | 35,588 | 1,181,416 | 结构工程 | 1986 | <https://sparse.tamu.edu/HB/bcsstk31> | <https://sparse.tamu.edu/MM/HB/bcsstk31.tar.gz> |
| bcsstk32 | HB | 44,609 | 2,014,701 | 结构工程 | 1986 | <https://sparse.tamu.edu/HB/bcsstk32> | <https://sparse.tamu.edu/MM/HB/bcsstk32.tar.gz> |
| cfd1 | Rothberg | 70,656 | 1,828,364 | 计算流体力学（对称压力矩阵，E. Rothberg/SGI） | 1997 | <https://sparse.tamu.edu/Rothberg/cfd1> | <https://sparse.tamu.edu/MM/Rothberg/cfd1.tar.gz> |
| af_shell1 | Schenk_AFE | 504,855 | 17,588,875 | 钣金成形有限元壳（AutoForm/O. Schenk，不定） | 2003 | <https://sparse.tamu.edu/Schenk_AFE/af_shell1> | <https://sparse.tamu.edu/MM/Schenk_AFE/af_shell1.tar.gz> |

> 官网详情页的 “Nonzeros / Pattern Entries” 多为上三角或模式计数（例如 af_shell1 官网 Nonzeros=17,562,051、
> Pattern Entries=17,588,875）；本项目读取器对 symmetric 矩阵自动展开为完整矩阵，故程序输出 nnz 与官网口径可能不同，属预期。

## 下载与解压

推荐一键脚本（内含正确 URL 与解压路径）：

```powershell
pwsh -File scripts/download_matrices.ps1
```

手动方式（下载包为 tar.gz，解压后通常为 `data/<name>/<name>/<name>.mtx`，可能嵌套一层同名目录）：

```powershell
# 若直连较慢，可加代理：curl -L -x http://127.0.0.1:7897 -o bcsstk18.tar.gz <URL>
curl -L -o bcsstk18.tar.gz https://sparse.tamu.edu/MM/HB/bcsstk18.tar.gz
tar -xzf bcsstk18.tar.gz -C data/bcsstk18
```

## 其他说明

- 内置随机稀疏矩阵 `make_random(rows, cols, nnz_per_row, seed=42)` **仅用于冒烟测试与正确性校验**，
  不作为正式加速比 / 带宽结论依据。
- 本项目未对原始矩阵做任何修改（仅读取并在内存中展开），符合 CC-BY 4.0 “尽量不改动原始数据”的要求。
- 更完整的排障记录（旧 URL 404、代理、404 组名等）见资料仓库
  `spmv-csr-docs/docs/数据来源与许可.md`。
