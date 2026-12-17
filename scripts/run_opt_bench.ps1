# 优化版正式基准：对 data/ 下全部矩阵跑 serial_unroll(V2) + omp_static(V1, 1/2/4/8/16 线程)
# 用法：pwsh -File scripts/run_opt_bench.ps1
# 结果：results/bench_opt_<时间戳>.csv（与基线 bench_all_*.csv 同口径：warmup10/repeat30）
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$exe  = Join-Path $root 'build\spmv_bench.exe'
if (-not (Test-Path $exe)) { & (Join-Path $PSScriptRoot 'build.ps1') }

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out   = "results/bench_opt_$stamp.csv"
$env:OMP_NUM_THREADS = '16'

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

    # V2：串行 4 路累加器（无 OpenMP 开销）
    Write-Host "=== $($m.name) serial_unroll ==="
    & $exe --mtx $m.path --warmup 10 --repeat 30 --impl serial_unroll --name $m.name --out $out
    if ($LASTEXITCODE -ne 0) { throw "serial_unroll 失败: $($m.name)" }

    # V1：静态调度 OpenMP 扫描
    foreach ($t in $threads) {
        Write-Host "=== $($m.name) omp_static t=$t ==="
        & $exe --mtx $m.path --warmup 10 --repeat 30 --impl omp_static --threads $t --name $m.name --out $out
        if ($LASTEXITCODE -ne 0) { throw "omp_static t=$t 失败: $($m.name)" }
    }
}

Write-Host "`nOPT BENCH DONE -> $out"
Get-Content $out
