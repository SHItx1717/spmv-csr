# 构建 SpMV/CSR 基准（MSYS2 UCRT64 GCC，支持 OpenMP 与本机指令集）
# 用法：在 PowerShell 中执行  pwsh -File scripts/build.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$gcc = 'E:\msys64\ucrt64\bin\g++.exe'
if (-not (Test-Path $gcc)) { $gcc = 'g++' }

New-Item -ItemType Directory -Force -Path "$root\build" | Out-Null
$src = Get-ChildItem -Path "$root\src" -Filter *.cpp | ForEach-Object { $_.FullName }

& $gcc -std=c++17 -O3 -march=native -fopenmp -Wall -Wextra -I"$root\src" $src -o "$root\build\spmv_bench.exe"
if ($LASTEXITCODE -ne 0) { throw "编译失败，请检查上方错误信息" }

Write-Host "构建成功: $root\build\spmv_bench.exe"
