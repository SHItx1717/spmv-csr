# float32 量化精度分析：6 矩阵 ×（全1 / 固定种子随机）右端向量，对比 float32 内核与 double 串行参考。
# 用法：pwsh -File scripts/run_f32_accuracy.ps1
# 结果：results/f32_accuracy.csv（追加写）
# 说明：在 ASCII 临时目录编译以规避 MinGW ld 中文路径编码问题；运行时 cwd 为仓库根。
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

$buildDir = Join-Path $env:TEMP 'spmv_f32acc_build'
if ($buildDir -match '[^\x00-\x7F]') { $buildDir = 'C:\ProgramData\spmv_f32acc_build' }
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $root 'results') | Out-Null

Copy-Item (Join-Path $root 'tools\f32_accuracy.cpp') $buildDir -Force
Copy-Item (Join-Path $root 'src\csr.cpp') $buildDir -Force
Copy-Item (Join-Path $root 'src\csr.hpp') $buildDir -Force

& $gcc -std=c++17 -O2 -march=native -fopenmp -Wall -Wextra -I$buildDir `
    (Join-Path $buildDir 'f32_accuracy.cpp') (Join-Path $buildDir 'csr.cpp') `
    -o (Join-Path $buildDir 'f32_accuracy.exe')
if ($LASTEXITCODE -ne 0) { throw 'float32 精度分析编译失败' }

Remove-Item 'results/f32_accuracy.csv' -ErrorAction SilentlyContinue
& (Join-Path $buildDir 'f32_accuracy.exe') --out 'results/f32_accuracy.csv'
if ($LASTEXITCODE -ne 0) { throw 'float32 精度分析运行失败' }
Write-Host "`nF32 ACCURACY DONE -> results/f32_accuracy.csv"
Get-Content 'results/f32_accuracy.csv'