# 正式基准：对 data/ 下全部矩阵跑 串行 + OpenMP(1/2/4/8/16 线程)
# 用法：pwsh -File scripts/run_all_bench.ps1
# 结果：results/bench_all_<时间戳>.csv（追加模式，含矩阵/版本/线程/统计/GFLOPS/带宽/误差）
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root   # 关键：切到项目根，后续 --mtx/--out 一律用相对路径，避免中文绝对路径进入 C++ argv/filesystem
$exe  = Join-Path $root 'build\spmv_bench.exe'
if (-not (Test-Path $exe)) { & (Join-Path $PSScriptRoot 'build.ps1') }

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out   = "results/bench_all_$stamp.csv"   # 相对路径（纯 ASCII），规避 MinGW 中文路径编码问题
$env:OMP_NUM_THREADS = '16'

# 矩阵名 -> .mtx 相对 data 的路径（af_shell1 用主矩阵，忽略 _b 右端向量）
$mats = @(
    @{ name = 'bcsstk18';  path = 'data/bcsstk18/bcsstk18/bcsstk18.mtx' },
    @{ name = 'bcsstk30';  path = 'data/bcsstk30/bcsstk30/bcsstk30.mtx' },
    @{ name = 'bcsstk31';  path = 'data/bcsstk31/bcsstk31/bcsstk31.mtx' },
    @{ name = 'bcsstk32';  path = 'data/bcsstk32/bcsstk32/bcsstk32.mtx' },
    @{ name = 'cfd1';      path = 'data/cfd1/cfd1/cfd1.mtx' },
    @{ name = 'af_shell1'; path = 'data/af_shell1/af_shell1/af_shell1.mtx' }
)
$threads = @(1, 2, 4, 8, 16)

foreach ($m in $mats) {
    if (-not (Test-Path $m.path)) { Write-Warning "missing $($m.path) ; skip $($m.name)"; continue }

    # 串行基线（impl=serial，程序内固定单线程）
    Write-Host "=== $($m.name) serial ==="
    & $exe --mtx $m.path --warmup 10 --repeat 30 --impl serial --name $m.name --out $out
    if ($LASTEXITCODE -ne 0) { throw "serial 失败: $($m.name)" }

    foreach ($t in $threads) {
        Write-Host "=== $($m.name) omp t=$t ==="
        & $exe --mtx $m.path --warmup 10 --repeat 30 --impl omp --threads $t --name $m.name --out $out
        if ($LASTEXITCODE -ne 0) { throw "omp t=$t 失败: $($m.name)" }
    }
}

Write-Host "`nALL BENCH DONE -> $out"
Get-Content $out
