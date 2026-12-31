# Lịch sử phiên bản (Changelog)

## Quy ước đánh số phiên bản

- **Phiên bản phát hành (GitHub Release):** định dạng **`x.x`** (ví dụ `1.0`, `1.1`, `1.2`).
- **Phiên bản phát triển tại máy (Local):** định dạng **`x.x.x`** (ví dụ `1.0.1`, `1.0.2`, `1.0.3`).

---

## Local Development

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

---

## GitHub Releases

### [v1.1] — Menu khay hệ thống mới & Bộ icon vector sắc nét
- Thiết kế lại **menu chuột phải khay hệ thống** siêu gọn (~252 × 258px), đồng bộ 100% **Dark / Light / Auto Theme** theo cửa sổ chính, bo góc Windows 11, chọn nhanh phím chuyển ngay trên 1 hàng (`Ctrl+Shift | Win+Space | Alt+Z`).
- Nâng cấp toàn bộ biểu tượng hành động (`Đóng`, `Kết thúc`, `Thu nhỏ / Mở rộng`, `Kiểm tra cập nhật`, `Xóa`, `Nạp mẫu`, `Đặt lại`) sang **vector GDI+ nét dày bo tròn** sắc nét ở mọi mức DPI.
- Tách sạch thông tin hộp thoại `Thông tin` và ghi chú phát hành riêng cho bản Release.

### [v1.0] — Bản phát hành chính thức đầu tiên
- Ra mắt bộ gõ **WslyTelex** bản 1 file `.exe` duy nhất (C++17 Win32 Native, link tĩnh, không phụ thuộc runtime).
- **Passive Buffer**: Giữ nguyên từ đang gõ khi chuyển từ chế độ Tiếng Anh sang Tiếng Việt (`"la"` → chuyển VI → `wms` → `"lắm"`).
- **Zero-Latency Pass-Through & Fix thanh URL**: Giữ nguyên 100% gợi ý trình duyệt (`y` + `Enter` → `youtube.com`) và xử lý bôi đen gợi ý khi gõ dấu trên thanh địa chỉ.
- **Tương thích Discord / Electron**: Gửi phím Minimal-Diff Unicode không dùng gạch chân TSF, có chế độ giãn nhịp Backspace 1ms.
- **Space-Backspace Recall**, kiểm tra chính tả & tự khôi phục từ tiếng Anh, bảng tự sửa lỗi / gõ tắt, phím tắt `Ctrl + Shift` / `Win + Space` / `Alt + Z`, 4 logo ứng dụng, Dark/Light Theme, chọn ảnh tùy chỉnh cho khay hệ thống, khởi động cùng Windows và Check for Update từ GitHub.
