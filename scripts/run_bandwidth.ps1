# STREAM 风格实测带宽微基准：对 copy/scale/add/triad 四内核扫描 1/2/4/8/16 线程。
# 用法：pwsh -File scripts/run_bandwidth.ps1
# 结果：results/bandwidth_<时间戳>.csv（mean/peak GB/s，warmup5/repeat20，n=2^25 元素/数组）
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

$buildDir = Join-Path $env:TEMP 'spmv_bw_build'
if ($buildDir -match '[^\x00-\x7F]') { $buildDir = 'C:\ProgramData\spmv_bw_build' }
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $root 'results') | Out-Null

Copy-Item (Join-Path $root 'tools\bandwidth_bench.cpp') $buildDir -Force
& $gcc -std=c++17 -O3 -march=native -fopenmp -Wall -Wextra `
    (Join-Path $buildDir 'bandwidth_bench.cpp') -o (Join-Path $buildDir 'bandwidth_bench.exe')
if ($LASTEXITCODE -ne 0) { throw '带宽基准编译失败' }

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out   = "results/bandwidth_$stamp.csv"

foreach ($t in @(1, 2, 4, 8, 16)) {
    Write-Host "=== bandwidth t=$t ==="
    & (Join-Path $buildDir 'bandwidth_bench.exe') --n 33554432 --repeat 20 --warmup 5 `
        --threads $t --name stream_like --out $out
    if ($LASTEXITCODE -ne 0) { throw "bandwidth t=$t 失败" }
}

Write-Host "`nBANDWIDTH DONE -> $out"
Get-Content $out
