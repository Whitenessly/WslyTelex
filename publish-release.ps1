param(
    [Parameter(Mandatory = $true)]
    [string]$Version
)

$ErrorActionPreference = "Stop"

$CleanVer = $Version.TrimStart('v', 'V')
if ($CleanVer -notmatch '^\d+\.\d+$') {
    throw "Phiên bản Release phải có định dạng x.x (ví dụ: 1.1, 1.2, 2.0). Bạn đã nhập: '$Version'"
}

$Status = git status --porcelain
if ($Status) {
    throw "Working tree đang có thay đổi chưa commit. Hãy commit toàn bộ thay đổi trước khi phát hành!"
}

$Tag = "v$CleanVer"
$ExistingTag = git tag -l $Tag
if ($ExistingTag) {
    throw "Tag '$Tag' đã tồn tại! Hãy chọn số phiên bản mới hơn."
}

Write-Host "1/3 Backing up main to private repo..." -ForegroundColor Cyan
git push private main
if ($LASTEXITCODE -ne 0) { throw "Push to private failed." }

Write-Host "2/3 Pushing main to public repo..." -ForegroundColor Cyan
git push public main
if ($LASTEXITCODE -ne 0) { throw "Push to public failed." }

Write-Host "3/3 Tagging $Tag and triggering GitHub Actions Release..." -ForegroundColor Cyan
git tag -a $Tag -m "WslyTelex $Tag"
git push private $Tag
git push public $Tag
if ($LASTEXITCODE -ne 0) { throw "Push tag $Tag to public failed." }

Write-Host "Done! GitHub Actions is now building & publishing Release $Tag at:" -ForegroundColor Green
Write-Host "https://github.com/Whitenessly/WslyTelex/releases/tag/$Tag" -ForegroundColor Green
