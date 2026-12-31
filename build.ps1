param(
    [string]$Version = "",
    [string]$Output = ""
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$OutExe = if ($Output) { $Output } else { Join-Path $Root "WslyTelex.exe" }
$OutDir = Split-Path -Parent $OutExe
if ($OutDir -and -not (Test-Path $OutDir)) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}
$ResObj = Join-Path $Root "src\resource.o"

# Hỗ trợ override phiên bản khi build bản Release (x.x) vs Local (x.x.x mặc định trong src/version.h)
$VerDefinesRc = @()
$VerDefinesCpp = @()
if ($Version) {
    $CleanVer = $Version.TrimStart('v', 'V')
    $Parts = $CleanVer.Split('.')
    $Maj = if ($Parts.Length -ge 1 -and $Parts[0] -match '^\d+$') { [int]$Parts[0] } else { 1 }
    $Min = if ($Parts.Length -ge 2 -and $Parts[1] -match '^\d+$') { [int]$Parts[1] } else { 0 }
    $Pat = if ($Parts.Length -ge 3 -and $Parts[2] -match '^\d+$') { [int]$Parts[2] } else { 0 }

    $IsRelease = if ($CleanVer -match '^\d+\.\d+$') { 1 } else { 0 }
    $VerDefinesRc = @(
        "-DWSLY_IS_RELEASE=$IsRelease",
        "-DWSLY_VER_MAJOR=$Maj",
        "-DWSLY_VER_MINOR=$Min",
        "-DWSLY_VER_PATCH=$Pat",
        "-DWSLY_VER_TOKEN=$CleanVer"
    )
    $VerDefinesCpp = $VerDefinesRc
    Write-Host "Target version override: v$CleanVer" -ForegroundColor Yellow
} else {
    $VerHeader = Get-Content (Join-Path $Root "src\version.h") -Raw
    $LocalVer = if ($VerHeader -match 'WSLY_VER_TOKEN\s+([0-9.]+)') { $Matches[1] } else { "dev" }
    Write-Host "Target version: local default from src/version.h (v$LocalVer)" -ForegroundColor Cyan
}

Write-Host "Compiling manifest, version info, and icon resources..." -ForegroundColor Cyan
& windres --include-dir (Join-Path $Root "src") @VerDefinesRc (Join-Path $Root "src\resource.rc") -O coff -o $ResObj
if ($LASTEXITCODE -ne 0) {
    throw "windres failed with exit code $LASTEXITCODE"
}

Write-Host "Building $OutExe with MinGW-w64 g++..." -ForegroundColor Cyan

$Sources = @(
    (Join-Path $Root "src\main.cpp"),
    (Join-Path $Root "src\tray_app.cpp"),
    (Join-Path $Root "src\hook_manager.cpp"),
    (Join-Path $Root "src\telex_engine.cpp"),
    (Join-Path $Root "src\updater.cpp"),
    $ResObj
)

try {
    & g++ -std=c++17 -O2 -Wall -Wextra `
        -municode -mwindows `
        -DUNICODE -D_UNICODE `
        @VerDefinesCpp `
        -static -static-libgcc -static-libstdc++ `
        $Sources `
        -o $OutExe `
        -luser32 -lgdi32 -lgdiplus -lcomdlg32 -lshell32 -ladvapi32 -lcomctl32 -ldwmapi -luxtheme -lpsapi -lwinhttp -lole32 -loleaut32 -loleacc -luuid

    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE"
    }
} finally {
    if (Test-Path $ResObj) {
        Remove-Item -Force $ResObj -ErrorAction SilentlyContinue
    }
}

$SizeKB = [math]::Round((Get-Item $OutExe).Length / 1KB, 1)
Write-Host "Build succeeded: $OutExe ($SizeKB KB)" -ForegroundColor Green
