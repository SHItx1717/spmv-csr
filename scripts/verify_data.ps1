# 校验 data/ 下 6 个 SuiteSparse 矩阵归档与解压后 .mtx 的 SHA256。
# 用法：pwsh -File scripts/verify_data.ps1
# 校验清单：data/checksums.sha256（路径相对仓库根目录）。
param(
    [string]$ChecksumFile = (Join-Path $PSScriptRoot '..\data\checksums.sha256')
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not (Test-Path -LiteralPath $ChecksumFile)) {
    Write-Host "找不到校验清单：$ChecksumFile"
    exit 1
}

$total = 0
$bad = 0
foreach ($line in Get-Content -LiteralPath $ChecksumFile) {
    if ([string]::IsNullOrWhiteSpace($line)) { continue }
    if ($line -notmatch '^([0-9a-fA-F]{64})\s+(.+)$') {
        Write-Host "格式错误：$line"
        $bad++
        continue
    }
    $expect = $Matches[1].ToLowerInvariant()
    $rel = $Matches[2].Trim()
    $path = Join-Path $root $rel
    $total++
    if (-not (Test-Path -LiteralPath $path)) {
        Write-Host "MISSING  $rel"
        $bad++
        continue
    }
    $actual = (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash.ToLowerInvariant()
    if ($actual -ne $expect) {
        Write-Host "MISMATCH $rel"
        $bad++
    } else {
        Write-Host "OK       $rel"
    }
}

if ($total -eq 0) {
    Write-Host '校验清单为空'
    exit 1
}
if ($bad -gt 0) {
    Write-Host "校验失败：$bad / $total 个文件缺失或哈希不一致；请先运行 scripts/download_matrices.ps1"
    exit 1
}
Write-Host "全部通过：$total 个文件 SHA256 一致"
