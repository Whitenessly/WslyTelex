# Lịch sử phiên bản (Changelog)

### [v1.2] — Sửa lỗi thanh địa chỉ trình duyệt, Xóa lùi thông minh & Menu phím chuyển gọn mới
- **Sửa lỗi nhân đôi chữ trên thanh địa chỉ Opera GX & trình duyệt Chromium/Gecko**: Khắc phục lỗi gợi ý bôi đen làm gõ `"coong"` thành `"coông"` bằng cơ chế xóa chọn `U+202F`, an toàn cho cả web gõ phím và ô chat web.
- **Sửa lỗi xóa lùi về từ trước không nhận tiếng Việt**: Khi gõ nhanh sai chính tả và đã bỏ qua từ phía sau, xóa lùi bằng `Backspace` hoặc `Ctrl + Backspace` về phần âm tiết hợp lệ sẽ tự động mở khóa bộ gõ để tiếp tục bỏ dấu mượt mà.
- **Menu chuột phải khay hệ thống gọn hơn**: Gom mục **Phím chuyển** thành 1 dòng duy nhất kèm badge phím đang dùng; rê chuột vào sẽ mở tab con bên cạnh (tự lật trái/phải theo mép màn hình) để chọn nhanh `Ctrl + Shift`, `Win + Space` hoặc `Alt + Z`.
- **Cải thiện hành vi cửa sổ con**: Vị trí mở **Bảng tự sửa lỗi & gõ tắt** đồng nhất ở cả chế độ thu gọn lẫn mở rộng, và luôn giữ **Bảng điều khiển** ở phía trước khi đóng cửa sổ con sau khi `Alt + Tab`.

### [v1.1] — Menu khay hệ thống mới & Bộ icon vector sắc nét
- Thiết kế lại **menu chuột phải khay hệ thống** siêu gọn (~252 × 258px), đồng bộ 100% **Dark / Light / Auto Theme** theo cửa sổ chính, bo góc Windows 11, chọn nhanh phím chuyển ngay trên 1 hàng (`Ctrl+Shift | Win+Space | Alt+Z`).
- Nâng cấp toàn bộ biểu tượng hành động (`Đóng`, `Kết thúc`, `Thu nhỏ / Mở rộng`, `Kiểm tra cập nhật`, `Xóa`, `Nạp mẫu`, `Đặt lại`) sang **vector GDI+ nét dày bo tròn** sắc nét ở mọi mức DPI.
- Tách sạch thông tin hộp thoại `Thông tin` và ghi chú phát hành riêng cho bản Release.

### [v1.0] — Bản phát hành chính thức đầu tiên
- Ra mắt bộ gõ **WslyTelex** bản 1 file `.exe` duy nhất (C++17 Win32 Native, link tĩnh, không phụ thuộc runtime).
- **Passive Buffer**: Giữ nguyên từ đang gõ khi chuyển từ chế độ Tiếng Anh sang Tiếng Việt (`"la"` → chuyển VI → `wms` → `"lắm"`).
- **Zero-Latency Pass-Through & Fix thanh URL**: Giữ nguyên 100% gợi ý trình duyệt (`y` + `Enter` → `youtube.com`) và xử lý bôi đen gợi ý khi gõ dấu trên thanh địa chỉ.
- **Tương thích Discord / Electron**: Gửi phím Minimal-Diff Unicode không dùng gạch chân TSF, có chế độ giãn nhịp Backspace 1ms.
- **Space-Backspace Recall**: Xóa lùi qua dấu cách vẫn tiếp tục bỏ dấu được từ trước đó (`"lai "` → Backspace → `j` → `"lại"`).
- Kiểm tra chính tả & tự khôi phục từ tiếng Anh, bảng tự sửa lỗi / gõ tắt (hỗ trợ `Ctrl+Click`, `Ctrl+A`, `Delete`), phím tắt `Ctrl + Shift` / `Win + Space` / `Alt + Z`, 4 logo ứng dụng, Dark/Light/Auto Theme, chọn ảnh tùy chỉnh bo góc cho khay hệ thống, khởi động cùng Windows và tự động kiểm tra & tải cập nhật từ GitHub.
