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
    throw "Working tree đang có thay đổi chưa commit. Hãy commit toàn bộ thay đổi trên nhánh dev trước khi release!"
}

$Tag = "v$CleanVer"
$ExistingTag = git tag -l $Tag
if ($ExistingTag) {
    throw "Tag '$Tag' đã tồn tại! Hãy chọn số phiên bản mới hơn."
}

$OrigBranch = (git rev-parse --abbrev-ref HEAD).Trim()

Write-Host "1/4 Backing up dev to private repo..." -ForegroundColor Cyan
git push private dev
if ($LASTEXITCODE -ne 0) { throw "Push dev to private failed." }

Write-Host "2/4 Merging dev -> main (excluding dev-only files from public release)..." -ForegroundColor Cyan
git checkout main
if ($LASTEXITCODE -ne 0) { throw "Checkout main failed." }

git merge --no-commit --no-ff dev

# Đảm bảo các tệp chỉ dành cho dev không bao giờ lọt vào main / public release
# (đồng thời tự động giải quyết xung đột modify/delete nếu các tệp này được sửa trên dev)
git rm -f --ignore-unmatch AGENTS.md CHANGELOG_DEV.md publish-release.ps1 | Out-Null

$RemainingConflicts = git diff --name-only --diff-filter=U
if ($RemainingConflicts) {
    git merge --abort 2>$null
    git checkout $OrigBranch
    throw "Merge dev into main failed with unresolved conflicts: $RemainingConflicts"
}

git commit -m "Release $Tag"
if ($LASTEXITCODE -ne 0) {
    git checkout $OrigBranch
    throw "Commit release $Tag on main failed."
}

Write-Host "3/4 Pushing main & tag $Tag to private and public repos..." -ForegroundColor Cyan
git tag -a $Tag -m "WslyTelex $Tag"
git push private main
git push private $Tag
git push public main
git push public $Tag
if ($LASTEXITCODE -ne 0) {
    git checkout $OrigBranch
    throw "Push release $Tag to public failed."
}

Write-Host "4/4 Returning to dev branch..." -ForegroundColor Cyan
git checkout $OrigBranch

Write-Host "Done! GitHub Actions is building & publishing Release ${Tag}:" -ForegroundColor Green
Write-Host "https://github.com/Whitenessly/WslyTelex/releases/tag/$Tag" -ForegroundColor Green
