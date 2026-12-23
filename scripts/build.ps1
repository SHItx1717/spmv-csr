# 构建 SpMV/CSR 基准（MSYS2 UCRT64 GCC，支持 OpenMP 与本机指令集）
# 用法：在 PowerShell 中执行  pwsh -File scripts/build.ps1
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

New-Item -ItemType Directory -Force -Path "$root\build" | Out-Null
# 注意：传给 ld 的输出路径必须是相对 ASCII 路径，MinGW ld 无法处理中文绝对路径
$src = Get-ChildItem -Path "$root\src" -Filter *.cpp | ForEach-Object { "src\$($_.Name)" }

& $gcc -std=c++17 -O3 -march=native -fopenmp -Wall -Wextra -I"src" @src -o 'build\spmv_bench.exe'
if ($LASTEXITCODE -ne 0) { throw "编译失败，请检查上方错误信息" }

Write-Host "构建成功: $root\build\spmv_bench.exe"
