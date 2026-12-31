#pragma once

#include <functional>
#include <string>

namespace wsly {

struct UpdateInfo {
    bool ok = false;
    bool has_update = false;
    std::wstring current_version;
    std::wstring latest_version;  // vd: L"1.1" (đã chuẩn hóa bỏ chữ 'v')
    std::wstring tag_name;        // vd: L"v1.1"
    std::wstring release_title;
    std::wstring release_notes;
    std::wstring html_url;
    std::wstring download_url;    // link tải trực tiếp file .exe trong GitHub Release assets
    std::wstring error_message;
};

// So sánh hai chuỗi phiên bản (vd "1.1" vs "1.0.3" -> >0, "1.0" vs "1.0.3" -> <0).
int compare_versions(const std::wstring& a, const std::wstring& b);

// Chuẩn hóa chuỗi version (bỏ tiền tố 'v'/'V' và khoảng trắng).
std::wstring normalize_version(const std::wstring& v);

// Gọi GitHub Releases API để kiểm tra bản phát hành mới nhất (blocking — hãy gọi từ worker thread).
UpdateInfo check_github_latest_release(const std::wstring& current_version);

// Tải file .exe mới về <current_exe>.update (gọi on_progress(percent) từ 0..100).
bool download_update_file(const std::wstring& download_url,
                          const std::wstring& dest_path,
                          std::function<void(int)> on_progress,
                          std::wstring& out_error);

// Tạo script ẩn chờ tiến trình hiện tại đóng, thay thế file exe mới và tự khởi chạy lại WslyTelex.
bool launch_self_replace_and_restart(const std::wstring& current_exe_path,
                                     const std::wstring& downloaded_exe_path,
                                     std::wstring& out_error);

} // namespace wsly
