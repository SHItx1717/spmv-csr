# 运行 SpMV/CSR 基准并把结果追加到 results/ 下的 CSV
# 用法示例：
#   pwsh -File scripts/run_bench.ps1                      # 内置随机矩阵冒烟测试
#   pwsh -File scripts/run_bench.ps1 -Mtx data/bcsstk01.mtx -Repeat 30 -Warmup 10 -Threads 16
param(
    [string]$Mtx = '',
    [int]$Rows = 20000,
    [int]$Cols = 20000,
    [int]$NnzPerRow = 10,
    [int]$Repeat = 30,
    [int]$Warmup = 10,
    [int]$Threads = 16,
    [string]$Impl = 'both',   # serial | omp | both
    [string]$Name = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$exe = "$root\build\spmv_bench.exe"
if (-not (Test-Path $exe)) { & "$root\scripts\build.ps1" }

New-Item -ItemType Directory -Force -Path "$root\results" | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out = "results/bench_$stamp.csv"   # 相对路径，避免中文路径进入 C++ argv

$cli = @(
    '--rows', $Rows, '--cols', $Cols, '--nnz-per-row', $NnzPerRow,
    '--repeat', $Repeat, '--warmup', $Warmup, '--threads', $Threads,
    '--impl', $Impl, '--out', $out
)
if ($Mtx)  { $cli += @('--mtx', $Mtx) }
if ($Name) { $cli += @('--name', $Name) }

& $exe @cli
if ($LASTEXITCODE -ne 0) { throw "基准运行失败" }
Write-Host "结果已写入: $root\$out"
