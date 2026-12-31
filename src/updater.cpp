#include "updater.h"
#include "version.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cwctype>
#include <fstream>
#include <vector>
#include <windows.h>
#include <winhttp.h>

namespace wsly {

namespace {

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::array<int, 3> parse_version_parts(const std::wstring& raw) {
    std::array<int, 3> parts = {0, 0, 0};
    std::wstring s = normalize_version(raw);
    size_t idx = 0;
    int part_idx = 0;
    while (idx < s.size() && part_idx < 3) {
        if (!std::iswdigit(s[idx])) break;
        int val = 0;
        while (idx < s.size() && std::iswdigit(s[idx])) {
            val = val * 10 + (s[idx] - L'0');
            ++idx;
        }
        parts[part_idx++] = val;
        if (idx < s.size() && s[idx] == L'.') {
            ++idx;
        } else {
            break;
        }
    }
    return parts;
}

// Trích xuất chuỗi JSON theo tên khóa đầu tiên tìm thấy kể từ vị trí pos
bool extract_json_string(const std::string& json, const std::string& key, size_t start_pos,
                         std::string& out_val, size_t* out_next_pos = nullptr) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle, start_pos);
    if (pos == std::string::npos) return false;
    pos += needle.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) ++pos;
    if (pos >= json.size() || json[pos] != ':') return false;
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) ++pos;
    if (pos >= json.size() || json[pos] != '"') return false;
    ++pos;

    std::string val;
    while (pos < json.size()) {
        char c = json[pos++];
        if (c == '"') {
            out_val = std::move(val);
            if (out_next_pos) *out_next_pos = pos;
            return true;
        }
        if (c == '\\' && pos < json.size()) {
            char esc = json[pos++];
            switch (esc) {
                case '"': val.push_back('"'); break;
                case '\\': val.push_back('\\'); break;
                case '/': val.push_back('/'); break;
                case 'n': val.push_back('\n'); break;
                case 'r': val.push_back('\r'); break;
                case 't': val.push_back('\t'); break;
                case 'u':
                    if (pos + 4 <= json.size()) {
                        unsigned int code = 0;
                        bool ok = true;
                        for (int i = 0; i < 4; ++i) {
                            char h = json[pos + i];
                            code <<= 4;
                            if (h >= '0' && h <= '9') code |= static_cast<unsigned int>(h - '0');
                            else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned int>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned int>(h - 'A' + 10);
                            else { ok = false; break; }
                        }
                        if (ok) {
                            pos += 4;
                            if (code < 0x80) {
                                val.push_back(static_cast<char>(code));
                            } else if (code < 0x800) {
                                val.push_back(static_cast<char>(0xC0 | (code >> 6)));
                                val.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                            } else {
                                val.push_back(static_cast<char>(0xE0 | (code >> 12)));
                                val.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                                val.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                            }
                        }
                    }
                    break;
                default:
                    val.push_back(esc);
                    break;
            }
        } else {
            val.push_back(c);
        }
    }
    return false;
}

std::string find_exe_download_url(const std::string& json) {
    size_t assets_pos = json.find("\"assets\"");
    if (assets_pos == std::string::npos) return {};

    size_t cursor = assets_pos;
    std::string url;
    while (extract_json_string(json, "browser_download_url", cursor, url, &cursor)) {
        std::string lower = url;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".exe") == 0) {
            return url;
        }
    }
    return {};
}

bool http_get_to_string(const std::wstring& host, const std::wstring& path,
                        std::string& out_body, DWORD& out_status, std::wstring& out_error) {
    out_body.clear();
    out_status = 0;

    std::wstring ua = std::wstring(L"WslyTelex/") + WSLY_VERSION_WSTR;
    HINTERNET hSession = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        out_error = L"Không thể khởi tạo phiên kết nối WinHTTP.";
        return false;
    }

    WinHttpSetTimeouts(hSession, 8000, 8000, 10000, 15000);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        out_error = L"Không thể kết nối tới GitHub.";
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        out_error = L"Không thể tạo yêu cầu kiểm tra cập nhật.";
        return false;
    }

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
    BOOL sent = WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1),
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (!sent || !WinHttpReceiveResponse(hRequest, nullptr)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        out_error = L"Không nhận được phản hồi từ GitHub (kiểm tra kết nối mạng).";
        return false;
    }

    DWORD status_sz = sizeof(out_status);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &out_status, &status_sz, WINHTTP_NO_HEADER_INDEX);

    char buffer[8192];
    DWORD bytes_avail = 0;
    while (WinHttpQueryDataAvailable(hRequest, &bytes_avail) && bytes_avail > 0) {
        DWORD to_read = (bytes_avail < sizeof(buffer)) ? bytes_avail : sizeof(buffer);
        DWORD read_bytes = 0;
        if (!WinHttpReadData(hRequest, buffer, to_read, &read_bytes) || read_bytes == 0) {
            break;
        }
        out_body.append(buffer, read_bytes);
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return true;
}

} // namespace

std::wstring normalize_version(const std::wstring& v) {
    size_t start = 0;
    while (start < v.size() && (v[start] == L' ' || v[start] == L'\t' || v[start] == L'v' || v[start] == L'V')) {
        ++start;
    }
    size_t end = v.size();
    while (end > start && (v[end - 1] == L' ' || v[end - 1] == L'\t' || v[end - 1] == L'\r' || v[end - 1] == L'\n')) {
        --end;
    }
    return v.substr(start, end - start);
}

int compare_versions(const std::wstring& a, const std::wstring& b) {
    auto pa = parse_version_parts(a);
    auto pb = parse_version_parts(b);
    for (int i = 0; i < 3; ++i) {
        if (pa[i] != pb[i]) return (pa[i] > pb[i]) ? 1 : -1;
    }
    return 0;
}

UpdateInfo check_github_latest_release(const std::wstring& current_version) {
    UpdateInfo info{};
    info.current_version = normalize_version(current_version);

    std::wstring path = std::wstring(L"/repos/") + WSLY_GITHUB_OWNER + L"/" + WSLY_GITHUB_REPO + L"/releases/latest";
    std::string body;
    DWORD status = 0;
    std::wstring err;
    if (!http_get_to_string(L"api.github.com", path, body, status, err)) {
        info.error_message = err;
        return info;
    }

    if (status == 404) {
        info.ok = true;
        info.has_update = false;
        info.error_message = L"Chưa có bản phát hành (Release) nào trên GitHub.";
        return info;
    }
    if (status != 200) {
        info.error_message = L"GitHub API trả về mã lỗi HTTP " + std::to_wstring(status) + L".";
        return info;
    }

    std::string tag, name, notes, html_url;
    if (!extract_json_string(body, "tag_name", 0, tag)) {
        info.error_message = L"Không đọc được thông tin phiên bản từ GitHub.";
        return info;
    }
    extract_json_string(body, "name", 0, name);
    extract_json_string(body, "body", 0, notes);
    extract_json_string(body, "html_url", 0, html_url);
    std::string dl_url = find_exe_download_url(body);

    info.ok = true;
    info.tag_name = utf8_to_wide(tag);
    info.latest_version = normalize_version(info.tag_name);
    info.release_title = name.empty() ? info.tag_name : utf8_to_wide(name);
    info.release_notes = utf8_to_wide(notes);
    info.html_url = utf8_to_wide(html_url);
    info.download_url = utf8_to_wide(dl_url);
    info.has_update = (compare_versions(info.latest_version, info.current_version) > 0);
    return info;
}

bool download_update_file(const std::wstring& download_url,
                          const std::wstring& dest_path,
                          std::function<void(int)> on_progress,
                          std::wstring& out_error) {
    if (download_url.empty()) {
        out_error = L"Bản phát hành trên GitHub chưa đính kèm tệp .exe để tải trực tiếp.";
        return false;
    }

    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host_buf[256] = {};
    wchar_t path_buf[2048] = {};
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = ARRAYSIZE(host_buf);
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = ARRAYSIZE(path_buf);

    if (!WinHttpCrackUrl(download_url.c_str(), static_cast<DWORD>(download_url.size()), 0, &uc)) {
        out_error = L"Đường dẫn tải bản cập nhật không hợp lệ.";
        return false;
    }

    std::wstring ua = std::wstring(L"WslyTelex/") + WSLY_VERSION_WSTR;
    HINTERNET hSession = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        out_error = L"Không thể khởi tạo WinHTTP để tải bản cập nhật.";
        return false;
    }

    WinHttpSetTimeouts(hSession, 10000, 10000, 15000, 60000);
    DWORD redirect_policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &redirect_policy, sizeof(redirect_policy));

    HINTERNET hConnect = WinHttpConnect(hSession, host_buf, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        out_error = L"Không thể kết nối tới máy chủ tải tệp.";
        return false;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path_buf, nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        out_error = L"Không thể tạo yêu cầu tải bản cập nhật.";
        return false;
    }

    BOOL sent = WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (!sent || !WinHttpReceiveResponse(hRequest, nullptr)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        out_error = L"Tải bản cập nhật thất bại (lỗi kết nối).";
        return false;
    }

    DWORD status = 0;
    DWORD status_sz = sizeof(status);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz, WINHTTP_NO_HEADER_INDEX);
    if (status != 200) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        out_error = L"Tải bản cập nhật thất bại (HTTP " + std::to_wstring(status) + L").";
        return false;
    }

    wchar_t len_buf[64] = {};
    DWORD len_sz = sizeof(len_buf);
    uint64_t total_len = 0;
    if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH,
                            WINHTTP_HEADER_NAME_BY_INDEX, len_buf, &len_sz, WINHTTP_NO_HEADER_INDEX)) {
        total_len = _wcstoui64(len_buf, nullptr, 10);
    }

    HANDLE hFile = CreateFileW(dest_path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        out_error = L"Không thể ghi tệp bản cập nhật (kiểm tra quyền ghi thư mục).";
        return false;
    }

    std::vector<char> buf(16384);
    uint64_t downloaded = 0;
    char magic[2] = {0, 0};
    DWORD bytes_avail = 0;
    bool write_ok = true;

    while (WinHttpQueryDataAvailable(hRequest, &bytes_avail) && bytes_avail > 0) {
        DWORD to_read = (bytes_avail < buf.size()) ? bytes_avail : static_cast<DWORD>(buf.size());
        DWORD read_bytes = 0;
        if (!WinHttpReadData(hRequest, buf.data(), to_read, &read_bytes) || read_bytes == 0) {
            break;
        }
        if (downloaded == 0 && read_bytes >= 2) {
            magic[0] = buf[0];
            magic[1] = buf[1];
        }
        DWORD written = 0;
        if (!WriteFile(hFile, buf.data(), read_bytes, &written, nullptr) || written != read_bytes) {
            write_ok = false;
            break;
        }
        downloaded += read_bytes;
        if (on_progress && total_len > 0) {
            int pct = static_cast<int>((downloaded * 100) / total_len);
            if (pct > 100) pct = 100;
            on_progress(pct);
        }
    }

    CloseHandle(hFile);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    // Xác thực cơ bản tệp PE (.exe) hợp lệ
    if (!write_ok || downloaded < 100 * 1024 || magic[0] != 'M' || magic[1] != 'Z') {
        DeleteFileW(dest_path.c_str());
        out_error = L"Tệp tải về không phải tệp thực thi Windows (.exe) hợp lệ.";
        return false;
    }
    if (on_progress) on_progress(100);
    return true;
}

bool launch_self_replace_and_restart(const std::wstring& current_exe_path,
                                     const std::wstring& downloaded_exe_path,
                                     std::wstring& out_error) {
    wchar_t temp_dir[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, temp_dir) == 0) {
        out_error = L"Không truy cập được thư mục tạm của Windows.";
        return false;
    }

    std::wstring script_path = std::wstring(temp_dir) + L"wslytelex_updater.ps1";
    DWORD pid = GetCurrentProcessId();

    auto escape_ps = [](const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c == L'\'') out += L"''";
            else out.push_back(c);
        }
        return out;
    };

    // Script PowerShell chờ PID cũ thoát hẳn, thay thế file exe mới, khởi động lại app và tự xóa script tạm!
    std::wstring ps =
        L"$oldPid = " + std::to_wstring(pid) + L"\r\n"
        L"for ($i = 0; $i -lt 50; $i++) {\r\n"
        L"    if (-not (Get-Process -Id $oldPid -ErrorAction SilentlyContinue)) { break }\r\n"
        L"    Start-Sleep -Milliseconds 150\r\n"
        L"}\r\n"
        L"Start-Sleep -Milliseconds 250\r\n"
        L"$src = '" + escape_ps(downloaded_exe_path) + L"'\r\n"
        L"$dst = '" + escape_ps(current_exe_path) + L"'\r\n"
        L"for ($i = 0; $i -lt 10; $i++) {\r\n"
        L"    try {\r\n"
        L"        Move-Item -LiteralPath $src -Destination $dst -Force\r\n"
        L"        break\r\n"
        L"    } catch {\r\n"
        L"        Start-Sleep -Milliseconds 300\r\n"
        L"    }\r\n"
        L"}\r\n"
        L"Start-Process -FilePath $dst\r\n"
        L"Remove-Item -LiteralPath $PSCommandPath -Force -ErrorAction SilentlyContinue\r\n";

    // Ghi UTF-8 có BOM để PowerShell 5.1 đọc đúng 100% đường dẫn tiếng Việt Unicode
    int u8_len = WideCharToMultiByte(CP_UTF8, 0, ps.data(), static_cast<int>(ps.size()), nullptr, 0, nullptr, nullptr);
    std::string u8(static_cast<size_t>(u8_len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ps.data(), static_cast<int>(ps.size()), u8.data(), u8_len, nullptr, nullptr);

    HANDLE hFile = CreateFileW(script_path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        out_error = L"Không thể tạo trình thay thế cập nhật tạm thời.";
        return false;
    }
    const BYTE bom[3] = {0xEF, 0xBB, 0xBF};
    DWORD written = 0;
    WriteFile(hFile, bom, 3, &written, nullptr);
    WriteFile(hFile, u8.data(), static_cast<DWORD>(u8.size()), &written, nullptr);
    CloseHandle(hFile);

    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script_path + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmd_mut(cmd.begin(), cmd.end());
    cmd_mut.push_back(L'\0');

    if (!CreateProcessW(nullptr, cmd_mut.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        out_error = L"Không thể khởi chạy tiến trình hoàn tất cập nhật.";
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace wsly
