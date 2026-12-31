# WslyTelex — Project Rules (Dev Only)

Mọi phiên làm việc trong dự án **WslyTelex** PHẢI tuân thủ các nguyên tắc sau:

## 1. Luồng Git & Bảo mật mã nguồn chưa phát hành
- **Hai remote**:
  - `private`: `https://github.com/Whitenessly/WslyTelex-dev.git` (repo kín dùng để phát triển và backup).
  - `public`: `https://github.com/Whitenessly/WslyTelex.git` (repo công khai chỉ dùng cho bản phát hành Release).
- **Làm việc hằng ngày**:
  - Mọi chỉnh sửa, tính năng mới, sửa lỗi đều thực hiện và build ở local trên nhánh **`dev`**.
  - **CHỈ commit & push lên `private/dev`** (`git push private dev`) **khi người dùng yêu cầu lưu** rõ ràng — không tự ý commit/push sau mỗi lần chỉnh sửa.
  - **TUYỆT ĐỐI KHÔNG** push nhánh, commit hay tag lên remote `public` nếu người dùng không yêu cầu **release** rõ ràng.
- **Tách tệp dev khỏi Release**:
  - `AGENTS.md` được lưu và đẩy lên `private/dev`, nhưng **không được đưa vào nhánh `main` / repo `public`**.

## 2. Quy ước phiên bản (Versioning)
- **Bản phát hành công khai (GitHub Release)**: định dạng **`x.x`** (ví dụ: `1.0`, `1.1`, `1.2`, `2.0`).
- **Bản phát triển tại máy (Local Dev)**: định dạng **`x.x.x`** (trong `src/version.h`, ví dụ: `1.0.5`).
- **Tự động tăng số patch Local Dev**: Mỗi lần hoàn thành và lưu một đợt tính năng/cập nhật mới lên nhánh `dev` (`private/dev`), PHẢI tăng chữ số thứ 3 (`WSLY_VER_PATCH` & `WSLY_VER_TOKEN` trong `src/version.h`) và ghi lại thay đổi tương ứng trong `CHANGELOG.md` trước khi build & push lên `private/dev`.
- **Bản Release không lộ thông tin Dev**:
  - Khi build Release (`.\build.ps1 -Version "x.x"`), cờ `WSLY_IS_RELEASE=1` được bật: hộp thoại **Thông tin** chỉ hiển thị phiên bản Release (`WslyTelex vX.X`), không hiển thị bất kỳ nhãn hay thông tin bản dev nào.
  - Release Notes trên GitHub chỉ lấy từ mục `### [vX.X]` tương ứng trong `CHANGELOG.md`.

## 3. Quy trình phát hành (chỉ chạy khi người dùng yêu cầu Release)
1. Cập nhật mục `### [vX.X]` trong `CHANGELOG.md` và commit toàn bộ thay đổi trên nhánh `dev`.
2. Chạy `.\publish-release.ps1 -Version "X.X"` — script sẽ tự động:
   - Backup `dev` lên `private/dev`.
   - Merge `dev` sang `main`, tự loại bỏ `AGENTS.md` khỏi commit trên `main`.
   - Gắn tag `vX.X`, đẩy `main` và tag `vX.X` lên `private` và `public` (kích hoạt GitHub Actions build 1 file `WslyTelex.exe` và đăng GitHub Release).
   - Tự chuyển lại về nhánh `dev`.
