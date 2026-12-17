# 下载 SuiteSparse Matrix Collection 矩阵（Matrix Market .tar.gz）
# 用法：pwsh -File scripts/download_matrices.ps1
# 说明：
#   - 官网 https://sparse.tamu.edu ，Matrix Market 下载路径为 /MM/<Group>/<Name>.tar.gz（301 到 R2 存储）；
#   - 下载后解压到 data/<name>/，大文件不提交 Git（见 .gitignore）；
#   - 每个矩阵的许可需在解压后查看包内 README/LICENSE，并登记到 docs/数据来源与许可.md。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$data = Join-Path $root 'data'
New-Item -ItemType Directory -Force -Path $data | Out-Null
Set-Location $data

# 2026-12-17 探测 HTTP 200 的矩阵（覆盖不同规模/稀疏度/领域，均为对称矩阵）
$matrices = @(
    @{ group = 'HB';          name = 'bcsstk18'; note = '11948x11948, 149090 nnz, 结构工程（冒烟/正确性）' },
    @{ group = 'HB';          name = 'bcsstk30'; note = '28924x28924, 2043492 nnz, 结构工程' },
    @{ group = 'HB';          name = 'bcsstk31'; note = '35588x35588, 1181416 nnz, 结构工程' },
    @{ group = 'HB';          name = 'bcsstk32'; note = '44609x44609, 2014701 nnz, 结构工程' },
    @{ group = 'Rothberg';   name = 'cfd1';     note = '70656x70656, 1828364 nnz, 计算流体力学' },
    @{ group = 'Schenk_AFE';  name = 'af_shell1';note = '50485x50485, 有限元壳结构' }
)

foreach ($m in $matrices) {
    $name = $m.name
    $url  = "https://sparse.tamu.edu/MM/$($m.group)/$name.tar.gz"
    $gz   = "$name.tar.gz"
    $existing = Get-ChildItem -Path $name -Recurse -Filter *.mtx -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($existing) { Write-Host "skip $name (already extracted: $($existing.FullName))"; continue }

    Write-Host "download $name from $url"
    curl.exe -L --fail --retry 2 --connect-timeout 20 --max-time 300 -o $gz $url
    if ($LASTEXITCODE -ne 0) { Write-Warning "download failed: $name"; continue }

    New-Item -ItemType Directory -Force -Path (Join-Path $data $name) | Out-Null
    tar -xzf $gz -C (Join-Path $data $name)
    $mtx = Get-ChildItem -Path $name -Recurse -Filter *.mtx | Select-Object -First 1
    if ($mtx) { Write-Host "extracted $name -> $($mtx.FullName)" }
    else { Write-Warning "extracted but no .mtx found under $name" }
}

Write-Host "Done. 请在 data/<name>/ 下确认 .mtx，并把出处/版本/许可登记到资料仓库 docs/数据来源与许可.md。"
