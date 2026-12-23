# OpenMP 调度策略对比：6 个矩阵 × 线程(1/2/4/8/16) × static/dynamic/guided。
# 用法：pwsh -File scripts/run_schedule_bench.ps1
# 结果：results/bench_schedule_<时间戳>.csv（warmup10/repeat30，与主基准同口径；内核为朴素行并行，仅调度不同）
# 说明：在 ASCII 临时目录编译以规避 MinGW ld 中文路径编码问题；运行时 cwd 为仓库根，输出用相对路径。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# 编译器探测：环境变量 CXX -> 本机 MSYS2 UCRT64 默认路径（优先，避免 PATH 中旧 MinGW）-> PATH 中的 g++ -> 兜底 g++
$gcc = $env:CXX
if (-not $gcc -and (Test-Path 'E:\msys64\ucrt64\bin\g++.exe')) { $gcc = 'E:\msys64\ucrt64\bin\g++.exe' }
if (-not $gcc) {
    $cmd = Get-Command g++ -ErrorAction SilentlyContinue
    if ($cmd) { $gcc = $cmd.Source }
}
if (-not $gcc) { $gcc = 'g++' }

$buildDir = Join-Path $env:TEMP 'spmv_sched_build'
if ($buildDir -match '[^\x00-\x7F]') { $buildDir = 'C:\ProgramData\spmv_sched_build' }
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $root 'results') | Out-Null

Copy-Item (Join-Path $root 'tools\schedule_bench.cpp') $buildDir -Force
Copy-Item (Join-Path $root 'src\csr.cpp') $buildDir -Force
Copy-Item (Join-Path $root 'src\csr.hpp') $buildDir -Force

& $gcc -std=c++17 -O3 -march=native -fopenmp -Wall -Wextra -I"$buildDir" `
    (Join-Path $buildDir 'schedule_bench.cpp') (Join-Path $buildDir 'csr.cpp') `
    -o (Join-Path $buildDir 'schedule_bench.exe')
if ($LASTEXITCODE -ne 0) { throw '调度基准编译失败' }

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out   = "results/bench_schedule_$stamp.csv"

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
    foreach ($t in $threads) {
        Write-Host "=== $($m.name) t=$t ==="
        & (Join-Path $buildDir 'schedule_bench.exe') --mtx $m.path --warmup 10 --repeat 30 `
            --sched all --threads $t --name $m.name --out $out
        if ($LASTEXITCODE -ne 0) { throw "调度基准失败: $($m.name) t=$t" }
    }
}

Write-Host "`nSCHEDULE DONE -> $out"
Get-Content $out
