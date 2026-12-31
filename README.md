# WslyTelex

**WslyTelex** là bộ gõ tiếng Việt **Telex** gọn nhẹ viết bằng **C++ Win32 API thuần** (~1.3 MB, chạy bằng 1 file `.exe` duy nhất, tiêu thụ ~0% CPU & ~3–4 MB RAM), được xây dựng để khắc phục dứt điểm các khó chịu thường gặp trên UniKey và bộ gõ Telex mặc định của Windows.

[![Latest Release](https://img.shields.io/github/v/release/Whitenessly/WslyTelex?label=Release&color=3B82F6)](https://github.com/Whitenessly/WslyTelex/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-1D4ED8)](https://github.com/Whitenessly/WslyTelex/releases)
[![Language](https://img.shields.io/badge/C%2B%2B17-Win32%20Native-00599C)](#tự-biên-dịch-từ-mã-nguồn)

---

## Tại sao tạo ra WslyTelex?

| Vấn đề gặp phải | Cách **WslyTelex** giải quyết |
| :--- | :--- |
| **Quên bật tiếng Việt giữa từ** (gõ `"la"` ở chế độ EN, bật VI phải xóa đi gõ lại `"lắm"`) | **Passive Buffer**: Âm thầm ghi nhớ từ đang gõ ở chế độ EN và giữ nguyên bộ đệm khi chuyển **E → V** — gõ tiếp `wms` sẽ đổi ngay `"la"` thành `"lắm"`. |
| **Gõ `"chắc chắn"` đầu dòng trên Discord/Electron bị lỗi `"cchắcchawns"`** | Dùng **Win32 Low-Level Hook + Minimal-Diff Unicode** (không dùng gạch chân TSF của Windows IME) kèm tùy chọn giãn nhịp Backspace cho ứng dụng Electron. |
| **Gõ `'y'` + `Enter` trên thanh URL bị search `"y"` thay vì vào `youtube.com`** | **Zero-Latency Pass-Through**: Mọi phím chưa biến đổi chữ (như `'y'`, `Enter`) đi thẳng tới trình duyệt với độ trễ 0ms; đồng thời tự nhận diện thanh địa chỉ để xử lý phần bôi đen gợi ý khi gõ dấu tiếng Việt. |
| **Lỡ bấm dấu cách (`"lai "`), xóa lùi về rồi bấm `j` không bỏ được dấu** | **Space-Backspace Recall**: Ghi nhớ lịch sử từ trên cùng dòng, xóa lùi qua dấu cách vẫn bỏ dấu thành `"lại"` mượt mà. |

---

## Tính năng nổi bật

- **Telex chuẩn & thông minh**: Đầy đủ quy tắc Telex (`aa/aw/ee/oo/ow/uw/dd`, `s/f/r/x/j/z`), hỗ trợ gõ `w → ư`, hoàn tác gõ lặp (`ww → w`, `dd → đ → ddd → dd`, `ass → as`), chọn kiểu đặt dấu **`hòa, thúy, khỏe`** hoặc **`hoà, thuý, khoẻ`**.
- **Kiểm tra chính tả & Tự khôi phục từ tiếng Anh**: Tự nhận diện và trả về tiếng Anh gốc cho các từ sai cấu trúc âm tiết Việt (`user`, `fix`, `window`, `word`, `discord`, `youtube`, `text`, `next`...).
- **Bảng tự sửa lỗi & gõ tắt**: Thêm/sửa/xóa cặp gõ sai hoặc gõ tắt (`ko → không`, `dc → được`...), hỗ trợ giữ kiểu viết hoa (`Ko → Không`, `KO → KHÔNG`), chọn nhiều bằng `Ctrl + Click`, `Shift + Click`, `Ctrl + A` và xóa nhanh bằng `Delete`.
- **Giao diện hiện đại kiểu UniKey**:
  - Hỗ trợ **Dark Theme**, **Light Theme**, và **Auto** (theo Windows), màu thanh tiêu đề đồng bộ trực tiếp theo Windows Theme.
  - Mặc định mở ở dạng **thu gọn** gọn gàng, bấm **`↓ Mở rộng`** để mở đầy đủ cài đặt.
  - Chọn **4 bộ Logo ứng dụng** (`Rainbow`, `BW`, `Teal`, `Gray`).
  - Tùy chỉnh **Biểu tượng khay hệ thống**: chữ `V/E` nền trong suốt kiểu Windows 11, badge màu, hoặc **tự chọn 2 ảnh riêng bo 4 góc** cho 2 chế độ Tiếng Việt & Tiếng Anh.
  - Hiển thị trực tiếp mức tiêu thụ **`% CPU` & `RAM`** của ứng dụng.
- **Tự động kiểm tra & cài đặt cập nhật từ GitHub**: Thông báo khi có bản Release mới với 3 lựa chọn **`Cập nhật ngay`** (tải trực tiếp file `.exe` mới, tự thay thế và khởi động lại), **`Nhắc sau`**, hoặc **`Bỏ qua bản này`**.
- **Portable 100%**: Chỉ 1 file `WslyTelex.exe` duy nhất, cấu hình lưu cạnh file tại `WslyTelex.ini`, hỗ trợ **Khởi động cùng Windows** ở chế độ thu nhỏ xuống khay.

---

## Tải về & Sử dụng

1. Tải file **`WslyTelex.exe`** mới nhất tại trang [**GitHub Releases**](https://github.com/Whitenessly/WslyTelex/releases/latest).
2. Tắt các bộ gõ khác (như UniKey) và để bàn phím mặc định của Windows ở **English (US)** để tránh xung đột.
3. Chạy **`WslyTelex.exe`** — không cần cài đặt.
   - **Click trái** vào icon khay hệ thống để chuyển nhanh **Tiếng Việt ↔ Tiếng Anh** (hoặc dùng phím tắt **`Ctrl + Shift`**, **`Win + Space`**, **`Alt + Z`**).
   - **Click đúp** vào icon khay hệ thống (hoặc chuột phải → `Bảng điều khiển WslyTelex...`) để mở bảng cài đặt.

---

## Quy ước phiên bản (Versioning)

- **Bản phát hành (GitHub Release)**: Sử dụng định dạng **`x.x`** (ví dụ: `v1.0`, `v1.1`, `v1.2`).
- **Bản phát triển nội bộ (Local Dev)**: Sử dụng định dạng **`x.x.x`** (ví dụ: `1.0.1`, `1.0.2`, `1.0.3`).

Xem chi tiết lịch sử thay đổi tại [CHANGELOG.md](./CHANGELOG.md).

---

## Tự biên dịch từ mã nguồn

Yêu cầu **MinGW-w64 (`g++` & `windres`)** hỗ trợ C++17 trên Windows:

```powershell
# Biên dịch bản local (mặc định dùng phiên bản trong src/version.h)
.\build.ps1

# Biên dịch bản deploy 1 file .exe với phiên bản release tùy chỉ định
.\build.ps1 -Version "1.0" -Output ".\dist\WslyTelex.exe"
```
