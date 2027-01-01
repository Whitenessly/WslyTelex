# Local Development Changelog (Dev Only)

Lịch sử các mốc phát triển tại máy (nhánh `dev`, định dạng `x.x.x`). Tệp này chỉ lưu trên `private/dev` và được tự động loại bỏ khi phát hành lên repo Public.

### [1.1.3] — Local Dev
- **Giữ cửa sổ Bảng điều khiển ở phía trước khi đóng cửa sổ con**: Chủ động đưa `hwnd_` lên `HWND_TOP` + `SetForegroundWindow` / `SetActiveWindow` trước khi hủy cửa sổ **Bảng tự sửa lỗi & gõ tắt** hoặc **Hộp thoại cập nhật**, khắc phục lỗi cửa sổ chính bị đẩy xuống sau các app khác sau khi `Alt + Tab`.

### [1.1.2] — Local Dev
- **Thu gọn mục Phím chuyển trong menu chuột phải khay hệ thống thành 1 dòng + tab con bên cạnh**: Rê chuột vào dòng `Phím chuyển` (có icon bàn phím nét dày + badge phím đang chọn + mũi tên `›`) sẽ mở bảng con bên cạnh (tự lật trái/phải theo mép màn hình) để chọn nhanh 1 trong 3 phím tắt (`Ctrl + Shift`, `Win + Space`, `Alt + Z`).
- **Đồng bộ vị trí cửa sổ Bảng tự sửa lỗi & gõ tắt**: Luôn căn theo khung mở rộng của cửa sổ chính để vị trí xuất hiện khi menu thu gọn khớp hoàn toàn với lúc menu mở rộng.

### [1.1.1] — Local Dev
- **Sửa lỗi xóa lùi về từ trước bị mất gõ tiếng Việt**: Khi gõ nhanh sai chính tả và đã bỏ qua từ sau (ví dụ `"muoons cái"`), xóa lùi bằng `Backspace` hoặc `Ctrl + Backspace` về tiền tố hợp lệ (`"mu"`) sẽ tự động mở khóa lại bộ gõ để gõ tiếp thành `"muốn"`.
- **Sửa lỗi nhân đôi chữ trên thanh địa chỉ Opera GX / trình duyệt Chromium** (ví dụ gõ `"coong"` thành `"coông"`): Áp dụng cơ chế xóa bôi đen gợi ý bằng `U+202F` (Narrow No-Break Space) + `Backspace` trên toàn bộ cửa sổ trình duyệt khi bật *Sửa lỗi gợi ý thanh URL trình duyệt*, hoạt động cả khi trình duyệt không lộ UIA/MSAA và không gây nộp từ / nhảy Markdown ở web editor.
- **Tách sạch tệp & quy ước nội bộ khỏi bản Public**: Tách `CHANGELOG_DEV.md` khỏi `CHANGELOG.md`, gỡ các quy ước dev khỏi `README.md` / script công khai, cập nhật quy tắc đặt số phiên bản `X.Y.Z` bám theo bản Release `X.Y` trong `AGENTS.md`.

### [1.0.5] — Local Dev
- Thay thế toàn bộ các ký tự biểu tượng mảnh bằng **bộ icon vector GDI+ nét dày, bo đầu tròn** (`CheckCircle`, `LogOut`, `ChevronUp/Down`, `RefreshCw`, `CloseX`, `Sparkles`, `Reset`, `CheckMark`) sắc nét ở mọi mức DPI trên cả cửa sổ chính, hộp thoại sửa lỗi và menu khay hệ thống.

### [1.0.4] — Local Dev
- Thiết kế lại **menu chuột phải khay hệ thống** siêu gọn (~252 × 258px), đồng bộ 100% Dark / Light / Auto Theme theo cửa sổ chính, bo góc Windows 11, chọn nhanh phím chuyển trên 1 hàng (`Ctrl+Shift | Win+Space | Alt+Z`).
- Tách riêng thông tin bản Release (`WSLY_IS_RELEASE=1`) với bản Dev local (`(Dev)`), và lọc Release Notes chỉ lấy từ mục `### [vX.X]` khi phát hành.

### [1.0.3] — Local Dev
- Thêm hệ thống **Check for Update** trực tiếp từ GitHub Releases (`Whitenessly/WslyTelex`) bằng WinHTTP HTTPS.
- Hộp thoại cập nhật đồng bộ Dark/Light Theme với 3 lựa chọn: **Cập nhật ngay** (tự tải `.exe`, thay thế và khởi động lại), **Nhắc sau**, và **Bỏ qua bản này**.
- Thêm tùy chọn tự động kiểm tra cập nhật khi mở trong mục `Hệ thống` và nút `Cập nhật` trên thanh công cụ đáy / menu khay hệ thống.
- Nhúng `VS_VERSION_INFO` vào file thực thi và hỗ trợ build tách riêng phiên bản release (`x.x`) và local (`x.x.x`) trong `build.ps1`.

### [1.0.2] — Local Dev
- Thêm tính năng **chọn 2 ảnh tùy chỉnh cho biểu tượng khay hệ thống** (Tiếng Việt / Tiếng Anh), tự động center-crop, thu nhỏ mượt bằng GDI+ và bo 4 góc nhẹ.
- Hỗ trợ chọn nhiều dòng (`Ctrl + Click`, `Shift + Click`, `Ctrl + A`) và xóa hàng loạt (nút xóa hoặc phím `Delete`) trong **Bảng tự sửa lỗi & gõ tắt**.
- Tự động quay về dạng **thu gọn** mỗi khi mở lại cửa sổ sau khi đã minimize/đóng xuống khay.

### [1.0.1] — Local Dev
- Bổ sung tính năng **Space-Backspace Recall** (xóa lùi qua dấu cách vẫn bỏ dấu được từ trước đó, ví dụ `"lai "` → Backspace → `j` → `"lại"`).
- Thiết kế lại **Bảng điều khiển** và **Bảng tự sửa lỗi & gõ tắt** theo phong cách UniKey hiện đại (Dark/Light/Auto Theme, thanh tiêu đề đồng bộ Windows Theme, 4 logo ứng dụng, đo `% CPU` & `RAM` thời gian thực).
- Căn giữa cửa sổ chuẩn theo kích thước mở rộng trên vùng làm việc thực tế (trừ Taskbar).
