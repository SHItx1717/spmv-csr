# 编译并运行 CSR/SpMV 自动化单元测试（tests/test_csr.cpp，链接 src/csr.cpp）
# 用法：pwsh -File scripts/run_tests.ps1
# 测试不依赖外部矩阵：小矩阵在程序内生成并写入临时 .mtx；运行输出存档 results/test_output.txt
# 说明：部分 MinGW ld 在非 ASCII 路径下创建输出 exe 会报编码错误，因此统一在 ASCII 临时目录编译，
#       再把测试输出写回仓库 results/。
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

# 选择 ASCII 构建目录（若 TEMP 含非 ASCII 字符则回退到 ProgramData）
$buildDir = Join-Path $env:TEMP 'spmv_csr_test_build'
if ($buildDir -match '[^\x00-\x7F]') { $buildDir = 'C:\ProgramData\spmv_csr_test_build' }
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $root 'results') | Out-Null

Copy-Item (Join-Path $root 'tests\test_csr.cpp') $buildDir -Force
Copy-Item (Join-Path $root 'src\csr.cpp')      $buildDir -Force
Copy-Item (Join-Path $root 'src\csr.hpp')       $buildDir -Force

& $gcc -std=c++17 -O2 -march=native -fopenmp -Wall -Wextra `
    (Join-Path $buildDir 'test_csr.cpp') (Join-Path $buildDir 'csr.cpp') `
    -o (Join-Path $buildDir 'test_csr.exe')
if ($LASTEXITCODE -ne 0) { throw '单元测试编译失败' }

$out = & (Join-Path $buildDir 'test_csr.exe') 2>&1
$code = $LASTEXITCODE
$out | Tee-Object -FilePath (Join-Path $root 'results\test_output.txt')
if ($code -ne 0) { throw "单元测试失败（exit=$code）" }
Write-Host "`nTESTS PASSED -> results/test_output.txt"
