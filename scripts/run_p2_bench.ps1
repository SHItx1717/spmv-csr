# P2 扩展基准：6 矩阵 × 线程(1/2/4/8/16) × (serial, omp_static, omp_guided, omp_static_f32)
# 用途：同一时段内对比 static vs guided 调度，以及 float32 量化相对双精度版本的带宽/耗时/误差。
# 用法：pwsh -File scripts/run_p2_bench.ps1
# 结果：results/bench_p2_<时间戳>.csv（warmup10/repeat30，与正式基准同口径）
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$exe  = Join-Path $root 'build\spmv_bench.exe'
if (-not (Test-Path $exe)) { & (Join-Path $PSScriptRoot 'build.ps1') }

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out   = "results/bench_p2_$stamp.csv"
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

    Write-Host "=== $($m.name) serial ==="
    & $exe --mtx $m.path --warmup 10 --repeat 30 --impl serial --name $m.name --out $out
    if ($LASTEXITCODE -ne 0) { throw "serial 失败: $($m.name)" }

    foreach ($impl in @('omp_static', 'omp_guided', 'omp_static_f32')) {
        foreach ($t in $threads) {
            Write-Host "=== $($m.name) $impl t=$t ==="
            & $exe --mtx $m.path --warmup 10 --repeat 30 --impl $impl --threads $t --name $m.name --out $out
            if ($LASTEXITCODE -ne 0) { throw "$impl t=$t 失败: $($m.name)" }
        }
    }
}

Write-Host "`nP2 BENCH DONE -> $out"
Get-Content $out