#include "tray_app.h"
#include "version.h"

#include <algorithm>
#include <cmath>
#include <commctrl.h>
#include <commdlg.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dwmapi.h>
#include <gdiplus.h>
#include <memory>
#include <psapi.h>
#include <thread>
#include <uxtheme.h>
#include <vector>

namespace wsly {

namespace {

constexpr UINT kWmTrayIcon = WM_APP + 1;
constexpr UINT kWmUpdateIcon = WM_APP + 2;
constexpr UINT kWmUpdateCheckDone = WM_APP + 3;
constexpr UINT kWmUpdateProgress = WM_APP + 4;
constexpr UINT kWmUpdateDownloadDone = WM_APP + 5;
constexpr UINT_PTR kTimerResourceStats = 1;
constexpr UINT_PTR kTimerAutoCheckUpdate = 2;
constexpr UINT_PTR kTimerTraySubMenuClose = 3;
constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaWindowCornerPreference = 33;
constexpr DWORD kDwmwaBorderColor = 34;
constexpr DWORD kDwmwcpRound = 2;

// Kích thước phần nội dung (client area) của cửa sổ chính (thanh tiêu đề dùng native Windows theme!)
constexpr int kClientWidth = 616;
constexpr int kClientHeightExpanded = 534;
constexpr int kClientHeightCompact = 188;

// Kích thước phần nội dung cửa sổ Bảng tự sửa lỗi & gõ tắt
constexpr int kAcWidth = 516;
constexpr int kAcHeight = 408;

// Kích thước hộp thoại Cập nhật
constexpr int kUpdWidth = 468;
constexpr int kUpdHeight = 318;

// Kích thước menu chuột phải khay hệ thống (gọn nhẹ, đồng bộ Dark/Light Theme)
constexpr int kTrayMenuWidth = 256;
constexpr int kTrayMenuHeight = 244;
constexpr int kTraySubMenuWidth = 152;
constexpr int kTraySubMenuHeight = 112;

const wchar_t* kAutoCorrectClassName = L"WslyTelexAutoCorrectWindowClass";
const wchar_t* kUpdateDialogClassName = L"WslyTelexUpdateDialogClass";
const wchar_t* kTrayMenuClassName = L"WslyTelexTrayMenuClass";
const wchar_t* kTraySubMenuClassName = L"WslyTelexTraySubMenuClass";

enum TrayMenuHit : int {
    kTmNone = -1,
    kTmOpenPanel = 0,
    kTmToggleVi = 1,
    kTmShortcutMenu = 2,
    kTmStartup = 3,
    kTmCheckUpdate = 4,
    kTmExit = 5,
};

enum TraySubMenuHit : int {
    kTsmNone = -1,
    kTsmCtrlShift = 0,
    kTsmWinSpace = 1,
    kTsmAltZ = 2,
};
const wchar_t* kStartupRegPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* kStartupValueName = L"WslyTelex";

const wchar_t* kLogoShortNames[kLogoCount] = {
    L"Rainbow",
    L"BW",
    L"Teal",
    L"Gray",
};

enum ControlId : UINT {
    // Tray menu IDs
    kMenuOpenPanel = 1000,
    kMenuToggleVi = 1001,
    kMenuShortcutCtrlShift = 1002,
    kMenuShortcutWinSpace = 1003,
    kMenuShortcutAltZ = 1004,
    kMenuToneClassic = 1005,
    kMenuToneModern = 1006,
    kMenuAllowW = 1007,
    kMenuAutoRestoreEn = 1008,
    kMenuKeepBuffer = 1009,
    kMenuFixBrowserUrl = 1010,
    kMenuAutoCorrect = 1011,
    kMenuManageAutoCorrect = 1012,
    kMenuRunAtStartup = 1013,
    kMenuIconWindows = 1014,
    kMenuIconBadge = 1015,
    kMenuIconCustom = 1019,
    kMenuThemeSystem = 1016,
    kMenuThemeLight = 1017,
    kMenuThemeDark = 1018,
    kMenuLogo0 = 1020,
    kMenuLogo1 = 1021,
    kMenuLogo2 = 1022,
    kMenuLogo3 = 1023,
    kMenuCheckUpdate = 1024,
    kMenuExit = 1099,

    // Main window controls (owner-drawn)
    kCtrlToggleMode = 2002,
    kCtrlPassiveBadge = 2003,
    kCtrlRadCtrlShift = 2004,
    kCtrlRadWinSpace = 2005,
    kCtrlRadAltZ = 2006,
    kCtrlRadToneClassic = 2007,
    kCtrlRadToneModern = 2008,

    kCtrlBtnCloseHide = 2009,
    kCtrlBtnExitApp = 2010,
    kCtrlBtnExpandToggle = 2011,

    kCtrlChkStartup = 2012,
    kCtrlChkStartMinimized = 2013,
    kCtrlChkStartVi = 2014,
    kCtrlChkKeepBuffer = 2015,
    kCtrlChkAutoUpdate = 2016,

    kCtrlChkAutoRestore = 2017,
    kCtrlChkAllowW = 2018,
    kCtrlChkFixUrl = 2019,
    kCtrlChkElectronSafe = 2020,
    kCtrlChkAutoCorrect = 2021,

    kCtrlRadThemeLight = 2022,
    kCtrlRadThemeDark = 2023,
    kCtrlRadThemeSystem = 2024,

    kCtrlRadTrayText = 2025,
    kCtrlRadTrayBadge = 2026,
    kCtrlRadTrayCustom = 2027,
    kCtrlBtnPickViImg = 2028,
    kCtrlBtnPickEnImg = 2029,
    kCtrlBtnClearCustomImg = 2034,

    kCtrlBtnLogo0 = 2030,
    kCtrlBtnLogo1 = 2031,
    kCtrlBtnLogo2 = 2032,
    kCtrlBtnLogo3 = 2033,

    kCtrlBtnManageAc = 2040,
    kCtrlBtnCheckUpdate = 2043,
    kCtrlBtnAbout = 2041,
    kCtrlBtnDefaults = 2042,

    // Auto-correct modal controls
    kAcListBox = 3001,
    kAcEditFrom = 3002,
    kAcEditTo = 3003,
    kAcBtnAdd = 3004,
    kAcBtnDelete = 3005,
    kAcBtnSamples = 3006,
    kAcBtnClose = 3007,

    // Update modal controls
    kUpdEditNotes = 4001,
    kUpdBtnSkip = 4002,
    kUpdBtnLater = 4003,
    kUpdBtnInstall = 4004,
};

enum class UiIcon {
    CheckCircle, // Đóng (vòng tròn + tích dày xanh lá)
    LogOut,      // Kết thúc (khung cửa + mũi tên thoát đỏ)
    ChevronUp,   // Thu nhỏ (mũi tên gập lên dày xanh)
    ChevronDown, // Mở rộng (mũi tên gập xuống dày xanh)
    ChevronRight,// Mũi tên mở submenu bên cạnh
    Keyboard,    // Biểu tượng phím tắt (bàn phím bo góc nét dày)
    Refresh,     // Kiểm tra cập nhật (2 cung mũi tên xoay vòng dày xanh)
    Reset,       // Đặt lại ảnh tùy chỉnh (cung quay ngược dày)
    CloseX,      // Xóa mục chọn (dấu X đậm bo đầu tròn đỏ)
    Sparkles,    // Nạp mẫu sửa lỗi (ngôi sao 4 cánh sắc nét xanh)
    CheckMark,   // Dấu tích mượt anti-aliased
};

void draw_vector_icon(HDC hdc, UiIcon icon, int cx, int cy, int size, COLORREF color, float dpi_scale) {
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

    const float s = static_cast<float>(size) / 16.0f;
    const float ox = static_cast<float>(cx) - static_cast<float>(size) * 0.5f;
    const float oy = static_cast<float>(cy) - static_cast<float>(size) * 0.5f;
    auto pt = [&](float x, float y) { return Gdiplus::PointF(ox + x * s, oy + y * s); };

    Gdiplus::Color col(255, GetRValue(color), GetGValue(color), GetBValue(color));
    float stroke = std::max(1.85f, 2.15f * dpi_scale);
    Gdiplus::Pen pen(col, stroke);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);

    switch (icon) {
        case UiIcon::CheckCircle: {
            float r = 6.2f * s;
            g.DrawEllipse(&pen, ox + 8.0f * s - r, oy + 8.0f * s - r, r * 2.0f, r * 2.0f);
            Gdiplus::PointF ck[3] = {pt(5.2f, 8.2f), pt(7.2f, 10.3f), pt(11.1f, 5.9f)};
            g.DrawLines(&pen, ck, 3);
            break;
        }
        case UiIcon::LogOut: {
            // Khung cửa bên trái
            Gdiplus::PointF door[4] = {pt(6.8f, 2.6f), pt(3.2f, 2.6f), pt(3.2f, 13.4f), pt(6.8f, 13.4f)};
            g.DrawLines(&pen, door, 4);
            // Mũi tên thoát hướng sang phải
            g.DrawLine(&pen, pt(6.8f, 8.0f), pt(13.4f, 8.0f));
            Gdiplus::PointF arr[3] = {pt(10.3f, 4.9f), pt(13.4f, 8.0f), pt(10.3f, 11.1f)};
            g.DrawLines(&pen, arr, 3);
            break;
        }
        case UiIcon::ChevronUp: {
            Gdiplus::Pen thick(col, std::max(2.0f, 2.35f * dpi_scale));
            thick.SetStartCap(Gdiplus::LineCapRound);
            thick.SetEndCap(Gdiplus::LineCapRound);
            thick.SetLineJoin(Gdiplus::LineJoinRound);
            Gdiplus::PointF ch[3] = {pt(3.4f, 10.2f), pt(8.0f, 5.4f), pt(12.6f, 10.2f)};
            g.DrawLines(&thick, ch, 3);
            break;
        }
        case UiIcon::ChevronDown: {
            Gdiplus::Pen thick(col, std::max(2.0f, 2.35f * dpi_scale));
            thick.SetStartCap(Gdiplus::LineCapRound);
            thick.SetEndCap(Gdiplus::LineCapRound);
            thick.SetLineJoin(Gdiplus::LineJoinRound);
            Gdiplus::PointF ch[3] = {pt(3.4f, 5.8f), pt(8.0f, 10.6f), pt(12.6f, 5.8f)};
            g.DrawLines(&thick, ch, 3);
            break;
        }
        case UiIcon::ChevronRight: {
            Gdiplus::Pen thick(col, std::max(1.8f, 2.1f * dpi_scale));
            thick.SetStartCap(Gdiplus::LineCapRound);
            thick.SetEndCap(Gdiplus::LineCapRound);
            thick.SetLineJoin(Gdiplus::LineJoinRound);
            Gdiplus::PointF ch[3] = {pt(5.8f, 3.6f), pt(10.6f, 8.0f), pt(5.8f, 12.4f)};
            g.DrawLines(&thick, ch, 3);
            break;
        }
        case UiIcon::Keyboard: {
            // Khung bàn phím bo góc + các phím gọn sắc nét
            float x = ox + 1.8f * s;
            float y = oy + 3.4f * s;
            float w = 12.4f * s;
            float h = 9.2f * s;
            float r = 2.0f * s;
            Gdiplus::GraphicsPath path;
            path.AddArc(x, y, r * 2, r * 2, 180.0f, 90.0f);
            path.AddArc(x + w - r * 2, y, r * 2, r * 2, 270.0f, 90.0f);
            path.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0.0f, 90.0f);
            path.AddArc(x, y + h - r * 2, r * 2, r * 2, 90.0f, 90.0f);
            path.CloseFigure();
            Gdiplus::Pen kpen(col, std::max(1.55f, 1.8f * dpi_scale));
            kpen.SetStartCap(Gdiplus::LineCapRound);
            kpen.SetEndCap(Gdiplus::LineCapRound);
            kpen.SetLineJoin(Gdiplus::LineJoinRound);
            g.DrawPath(&kpen, &path);
            // Hàng phím trên (3 chấm tròn rõ nét) + thanh Space dưới
            Gdiplus::SolidBrush dot_br(col);
            float d = std::max(1.6f, 1.85f * s);
            g.FillEllipse(&dot_br, ox + 4.3f * s - d * 0.5f, oy + 6.7f * s - d * 0.5f, d, d);
            g.FillEllipse(&dot_br, ox + 8.0f * s - d * 0.5f, oy + 6.7f * s - d * 0.5f, d, d);
            g.FillEllipse(&dot_br, ox + 11.7f * s - d * 0.5f, oy + 6.7f * s - d * 0.5f, d, d);
            g.DrawLine(&kpen, pt(5.0f, 10.1f), pt(11.0f, 10.1f));
            break;
        }
        case UiIcon::Refresh: {
            float r = 5.4f * s;
            float rx = ox + 8.0f * s - r;
            float ry = oy + 8.0f * s - r;
            // Hai cung tròn xoay vòng + 2 đầu mũi tên rõ nét
            g.DrawArc(&pen, rx, ry, r * 2.0f, r * 2.0f, 205.0f, 130.0f);
            g.DrawArc(&pen, rx, ry, r * 2.0f, r * 2.0f, 25.0f, 130.0f);
            Gdiplus::PointF a1[3] = {pt(11.3f, 2.7f), pt(13.3f, 5.3f), pt(10.1f, 5.9f)};
            g.DrawLines(&pen, a1, 3);
            Gdiplus::PointF a2[3] = {pt(4.7f, 13.3f), pt(2.7f, 10.7f), pt(5.9f, 10.1f)};
            g.DrawLines(&pen, a2, 3);
            break;
        }
        case UiIcon::Reset: {
            float r = 5.4f * s;
            float rx = ox + 8.0f * s - r;
            float ry = oy + 8.0f * s - r;
            g.DrawArc(&pen, rx, ry, r * 2.0f, r * 2.0f, -135.0f, 275.0f);
            Gdiplus::PointF a[3] = {pt(3.1f, 2.8f), pt(3.2f, 6.2f), pt(6.6f, 5.8f)};
            g.DrawLines(&pen, a, 3);
            break;
        }
        case UiIcon::CloseX: {
            g.DrawLine(&pen, pt(4.2f, 4.2f), pt(11.8f, 11.8f));
            g.DrawLine(&pen, pt(11.8f, 4.2f), pt(4.2f, 11.8f));
            break;
        }
        case UiIcon::Sparkles: {
            Gdiplus::SolidBrush br(col);
            Gdiplus::PointF star[8] = {
                pt(8.0f, 2.0f), pt(9.5f, 6.5f), pt(14.0f, 8.0f), pt(9.5f, 9.5f),
                pt(8.0f, 14.0f), pt(6.5f, 9.5f), pt(2.0f, 8.0f), pt(6.5f, 6.5f)
            };
            g.FillPolygon(&br, star, 8);
            break;
        }
        case UiIcon::CheckMark: {
            Gdiplus::Pen thick(col, std::max(1.9f, 2.2f * dpi_scale));
            thick.SetStartCap(Gdiplus::LineCapRound);
            thick.SetEndCap(Gdiplus::LineCapRound);
            thick.SetLineJoin(Gdiplus::LineJoinRound);
            Gdiplus::PointF ck[3] = {pt(3.2f, 8.4f), pt(6.6f, 11.8f), pt(13.0f, 4.4f)};
            g.DrawLines(&thick, ck, 3);
            break;
        }
    }
}

std::wstring u16_to_wide(const std::u16string& s) {
    return std::wstring(s.begin(), s.end());
}

std::u16string wide_to_u16(const std::wstring& s) {
    return std::u16string(s.begin(), s.end());
}

std::wstring trim_wide(const std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == L' ' || s[start] == L'\t' || s[start] == L'\r' || s[start] == L'\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == L' ' || s[end - 1] == L'\t' || s[end - 1] == L'\r' || s[end - 1] == L'\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

std::wstring get_window_text_wide(HWND hwnd) {
    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(len + 1), L'\0');
    GetWindowTextW(hwnd, buf.data(), len + 1);
    buf.resize(static_cast<size_t>(len));
    return buf;
}

bool read_personalize_dword(const wchar_t* value_name, DWORD default_val) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return default_val != 0;
    }
    DWORD val = default_val;
    DWORD size = sizeof(val);
    LONG res = RegQueryValueExW(hKey, value_name, nullptr, nullptr,
                                reinterpret_cast<LPBYTE>(&val), &size);
    RegCloseKey(hKey);
    return (res == ERROR_SUCCESS) ? (val != 0) : (default_val != 0);
}

} // namespace

TrayApp::TrayApp() = default;

TrayApp::~TrayApp() {
    hook_manager_.uninstall();
    remove_tray_icon();
    destroy_tray_icons();
    destroy_app_logos();
    destroy_theme_brushes();
    if (font_normal_) DeleteObject(font_normal_);
    if (font_bold_) DeleteObject(font_bold_);
    if (font_small_) DeleteObject(font_small_);
    if (gdiplus_token_ != 0) {
        Gdiplus::GdiplusShutdown(gdiplus_token_);
        gdiplus_token_ = 0;
    }
}

int TrayApp::scale(int px) const {
    return MulDiv(px, dpi_, 96);
}

bool TrayApp::is_system_light_theme() {
    return read_personalize_dword(L"SystemUsesLightTheme", 0);
}

bool TrayApp::is_apps_light_theme() {
    return read_personalize_dword(L"AppsUseLightTheme", 1);
}

bool TrayApp::is_dark_theme_active() const {
    if (app_theme_ == AppTheme::Dark) return true;
    if (app_theme_ == AppTheme::Light) return false;
    return !is_apps_light_theme();
}

void TrayApp::destroy_theme_brushes() {
    if (hbr_bg_) {
        DeleteObject(hbr_bg_);
        hbr_bg_ = nullptr;
    }
    if (hbr_card_) {
        DeleteObject(hbr_card_);
        hbr_card_ = nullptr;
    }
    if (hbr_input_) {
        DeleteObject(hbr_input_);
        hbr_input_ = nullptr;
    }
}

void TrayApp::apply_window_theme(HWND target, bool dark) {
    if (!target) return;
    // Thanh tiêu đề dùng hoàn toàn màu của Windows Theme (theo Dark/Light của hệ thống hoặc app)
    BOOL use_dark = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(target, kDwmwaUseImmersiveDarkMode, &use_dark, sizeof(use_dark));
    DWORD corner = kDwmwcpRound;
    DwmSetWindowAttribute(target, kDwmwaWindowCornerPreference, &corner, sizeof(corner));
}

void TrayApp::apply_theme() {
    dark_active_ = is_dark_theme_active();
    if (dark_active_) {
        col_bg_ = RGB(22, 25, 34);          // #161922 Window Body
        col_card_ = RGB(30, 34, 46);        // #1E222E Elevated Card
        col_input_ = RGB(17, 20, 28);       // #11141C Recessed Input
        col_header_bg_ = RGB(37, 43, 59);   // #252B3B Table Header
        col_pill_bg_ = RGB(38, 43, 58);     // #262B3A Subtle Pill
        col_sel_bg_ = RGB(36, 50, 77);      // #24324D Selected Row
        col_text_ = RGB(241, 245, 249);     // #F1F5F9 Off-white
        col_muted_ = RGB(148, 163, 184);    // #94A3B8 Muted Slate
        col_border_ = RGB(46, 52, 70);      // #2E3446 Crisp 1px Border
        col_accent_ = RGB(59, 130, 246);    // #3B82F6 Electric Blue
        col_btn_bg_ = RGB(30, 34, 46);      // #1E222E Button Fill
        col_btn_hover_ = RGB(46, 52, 70);   // #2E3446 Button Pressed
    } else {
        col_bg_ = RGB(245, 247, 251);       // #F5F7FB Soft Canvas
        col_card_ = RGB(255, 255, 255);     // #FFFFFF Card
        col_input_ = RGB(255, 255, 255);    // #FFFFFF Input
        col_header_bg_ = RGB(238, 242, 249);// #EEF2F9 Table Header
        col_pill_bg_ = RGB(236, 240, 248);  // #ECF0F8 Pill
        col_sel_bg_ = RGB(232, 241, 255);   // #E8F1FF Selected Row
        col_text_ = RGB(30, 41, 59);        // #1E293B Dark Slate
        col_muted_ = RGB(100, 116, 139);    // #64748B Muted Gray
        col_border_ = RGB(214, 222, 234);   // #D6DEEA Soft Border
        col_accent_ = RGB(29, 78, 216);     // #1D4ED8 Primary Blue
        col_btn_bg_ = RGB(255, 255, 255);   // #FFFFFF Button Fill
        col_btn_hover_ = RGB(238, 242, 250);// #EEF2FA Button Pressed
    }

    destroy_theme_brushes();
    hbr_bg_ = CreateSolidBrush(col_bg_);
    hbr_card_ = CreateSolidBrush(col_card_);
    hbr_input_ = CreateSolidBrush(col_input_);

    // Thanh tiêu đề tuân theo đúng Windows theme hiện tại của người dùng!
    bool title_dark = (app_theme_ == AppTheme::System) ? !is_apps_light_theme() : dark_active_;
    const wchar_t* scroll_theme = dark_active_ ? L"DarkMode_Explorer" : L"Explorer";

    if (hwnd_) {
        apply_window_theme(hwnd_, title_dark);
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    if (ac_hwnd_) {
        apply_window_theme(ac_hwnd_, title_dark);
        if (ac_list_) {
            SetWindowTheme(ac_list_, scroll_theme, nullptr);
        }
        RedrawWindow(ac_hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    if (upd_hwnd_) {
        apply_window_theme(upd_hwnd_, title_dark);
        if (upd_edit_notes_) {
            SetWindowTheme(upd_edit_notes_, scroll_theme, nullptr);
        }
        RedrawWindow(upd_hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}

void TrayApp::load_app_logos() {
    destroy_app_logos();
    int small_sz = GetSystemMetrics(SM_CXSMICON);
    int large_sz = scale(36);
    if (small_sz < 16) small_sz = 16;
    if (large_sz < 32) large_sz = 32;

    for (int i = 0; i < kLogoCount; ++i) {
        UINT res_id = kResLogoBase + static_cast<UINT>(i);
        logo_icons_small_[i] = static_cast<HICON>(LoadImageW(
            hInstance_, MAKEINTRESOURCEW(res_id), IMAGE_ICON, small_sz, small_sz, LR_DEFAULTCOLOR));
        logo_icons_large_[i] = static_cast<HICON>(LoadImageW(
            hInstance_, MAKEINTRESOURCEW(res_id), IMAGE_ICON, large_sz, large_sz, LR_DEFAULTCOLOR));
    }
}

void TrayApp::destroy_app_logos() {
    for (int i = 0; i < kLogoCount; ++i) {
        if (logo_icons_small_[i]) {
            DestroyIcon(logo_icons_small_[i]);
            logo_icons_small_[i] = nullptr;
        }
        if (logo_icons_large_[i]) {
            DestroyIcon(logo_icons_large_[i]);
            logo_icons_large_[i] = nullptr;
        }
    }
}

void TrayApp::update_window_logo_icons() {
    int idx = std::clamp(selected_logo_, 0, kLogoCount - 1);
    HICON sm = logo_icons_small_[idx];
    HICON lg = logo_icons_large_[idx];

    if (hwnd_) {
        if (sm) SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(sm));
        if (lg) SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(lg));
    }
    if (ac_hwnd_) {
        if (sm) SendMessageW(ac_hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(sm));
        if (lg) SendMessageW(ac_hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(lg));
    }
    if (upd_hwnd_) {
        if (sm) SendMessageW(upd_hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(sm));
        if (lg) SendMessageW(upd_hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(lg));
    }
    for (HWND b : btn_logos_) {
        if (b) InvalidateRect(b, nullptr, FALSE);
    }
}

std::wstring TrayApp::get_ini_path() const {
    wchar_t exe_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::wstring path(exe_path);
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        path = path.substr(0, slash + 1);
    } else {
        path.clear();
    }
    return path + L"WslyTelex.ini";
}

void TrayApp::ensure_utf16_ini(const std::wstring& ini_path) const {
    HANDLE hFile = CreateFileW(ini_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        BYTE bom[2] = {};
        DWORD read = 0;
        bool has_bom = (ReadFile(hFile, bom, 2, &read, nullptr) && read == 2 && bom[0] == 0xFF && bom[1] == 0xFE);
        CloseHandle(hFile);
        if (has_bom) return;
    }

    hFile = CreateFileW(ini_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        const BYTE bom[2] = {0xFF, 0xFE};
        DWORD written = 0;
        WriteFile(hFile, bom, 2, &written, nullptr);
        CloseHandle(hFile);
    }
}

void TrayApp::load_settings() {
    std::wstring ini = get_ini_path();

    EngineConfig ecfg;
    int tone = GetPrivateProfileIntW(L"Settings", L"ToneStyle", 0, ini.c_str());
    ecfg.tone_style = (tone == 1) ? TonePlacementStyle::Modern : TonePlacementStyle::Classic;
    ecfg.allow_w_as_u_horn = GetPrivateProfileIntW(L"Settings", L"AllowWAsUHorn", 1, ini.c_str()) != 0;
    ecfg.auto_restore_english = GetPrivateProfileIntW(L"Settings", L"AutoRestoreEnglish", 1, ini.c_str()) != 0;
    ecfg.keep_buffer_on_switch = GetPrivateProfileIntW(L"Settings", L"KeepBufferOnSwitch", 1, ini.c_str()) != 0;
    ecfg.enable_auto_correct = GetPrivateProfileIntW(L"Settings", L"EnableAutoCorrect", 0, ini.c_str()) != 0;

    std::vector<wchar_t> sec_buf(32768, L'\0');
    DWORD sec_len = GetPrivateProfileSectionW(L"AutoCorrect", sec_buf.data(),
                                              static_cast<DWORD>(sec_buf.size()), ini.c_str());
    if (sec_len > 0) {
        const wchar_t* p = sec_buf.data();
        while (*p != L'\0') {
            std::wstring entry(p);
            size_t eq = entry.find(L'=');
            if (eq != std::wstring::npos && eq > 0) {
                std::wstring key = trim_wide(entry.substr(0, eq));
                std::wstring val = trim_wide(entry.substr(eq + 1));
                if (!key.empty() && !val.empty()) {
                    ecfg.auto_correct_rules.push_back({wide_to_u16(key), wide_to_u16(val)});
                }
            }
            p += entry.size() + 1;
        }
    }
    hook_manager_.set_engine_config(ecfg);

    HookConfig hcfg;
    int sc = GetPrivateProfileIntW(L"Settings", L"Shortcut", 0, ini.c_str());
    if (sc == 1) hcfg.shortcut = SwitchShortcut::WinSpace;
    else if (sc == 2) hcfg.shortcut = SwitchShortcut::AltZ;
    else hcfg.shortcut = SwitchShortcut::CtrlShift;
    hcfg.fix_browser_url_autocomplete = GetPrivateProfileIntW(L"Settings", L"FixBrowserUrl", 1, ini.c_str()) != 0;
    hcfg.electron_safe_send = GetPrivateProfileIntW(L"Settings", L"ElectronSafeSend", 0, ini.c_str()) != 0;
    hook_manager_.set_hook_config(hcfg);

    start_minimized_ = GetPrivateProfileIntW(L"Settings", L"StartMinimized", 0, ini.c_str()) != 0;
    default_start_vi_ = GetPrivateProfileIntW(L"Settings", L"DefaultStartVietnamese", 1, ini.c_str()) != 0;
    auto_check_updates_ = GetPrivateProfileIntW(L"Settings", L"AutoCheckUpdates", 1, ini.c_str()) != 0;
    wchar_t skip_buf[64] = {};
    if (GetPrivateProfileStringW(L"Settings", L"SkippedUpdateVersion", L"", skip_buf,
                                 static_cast<DWORD>(ARRAYSIZE(skip_buf)), ini.c_str()) > 0) {
        skipped_update_version_ = normalize_version(skip_buf);
    } else {
        skipped_update_version_.clear();
    }
    // Mặc định mở cửa sổ ở dạng thu gọn kiểu UniKey!
    expanded_ = false;

    int ic = GetPrivateProfileIntW(L"Settings", L"TrayIconStyle", 0, ini.c_str());
    if (ic == 1) icon_style_ = TrayIconStyle::ColorBadge;
    else if (ic == 2) icon_style_ = TrayIconStyle::CustomImage;
    else icon_style_ = TrayIconStyle::WindowsText;

    wchar_t path_buf[MAX_PATH * 2] = {};
    if (GetPrivateProfileStringW(L"Settings", L"CustomTrayViPath", L"", path_buf,
                                 static_cast<DWORD>(ARRAYSIZE(path_buf)), ini.c_str()) > 0) {
        custom_tray_vi_path_ = path_buf;
    } else {
        custom_tray_vi_path_.clear();
    }
    if (GetPrivateProfileStringW(L"Settings", L"CustomTrayEnPath", L"", path_buf,
                                 static_cast<DWORD>(ARRAYSIZE(path_buf)), ini.c_str()) > 0) {
        custom_tray_en_path_ = path_buf;
    } else {
        custom_tray_en_path_.clear();
    }

    int th = GetPrivateProfileIntW(L"Settings", L"AppTheme", 0, ini.c_str());
    if (th == 1) app_theme_ = AppTheme::Light;
    else if (th == 2) app_theme_ = AppTheme::Dark;
    else app_theme_ = AppTheme::System;

    int logo = GetPrivateProfileIntW(L"Settings", L"AppLogo", 0, ini.c_str());
    selected_logo_ = std::clamp(logo, 0, kLogoCount - 1);

    hook_manager_.set_vietnamese_mode(default_start_vi_, false);
}

void TrayApp::save_settings() {
    std::wstring ini = get_ini_path();
    ensure_utf16_ini(ini);

    const EngineConfig& ecfg = hook_manager_.engine_config();
    const HookConfig& hcfg = hook_manager_.hook_config();

    WritePrivateProfileStringW(L"Settings", L"DefaultStartVietnamese",
                               default_start_vi_ ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"StartMinimized",
                               start_minimized_ ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"AutoCheckUpdates",
                               auto_check_updates_ ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"SkippedUpdateVersion",
                               skipped_update_version_.c_str(), ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"ToneStyle",
                               ecfg.tone_style == TonePlacementStyle::Modern ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"AllowWAsUHorn",
                               ecfg.allow_w_as_u_horn ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"AutoRestoreEnglish",
                               ecfg.auto_restore_english ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"KeepBufferOnSwitch",
                               ecfg.keep_buffer_on_switch ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"EnableAutoCorrect",
                               ecfg.enable_auto_correct ? L"1" : L"0", ini.c_str());

    const wchar_t* sc_val = L"0";
    if (hcfg.shortcut == SwitchShortcut::WinSpace) sc_val = L"1";
    else if (hcfg.shortcut == SwitchShortcut::AltZ) sc_val = L"2";
    WritePrivateProfileStringW(L"Settings", L"Shortcut", sc_val, ini.c_str());

    WritePrivateProfileStringW(L"Settings", L"FixBrowserUrl",
                               hcfg.fix_browser_url_autocomplete ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"ElectronSafeSend",
                               hcfg.electron_safe_send ? L"1" : L"0", ini.c_str());
    const wchar_t* ic_val = L"0";
    if (icon_style_ == TrayIconStyle::ColorBadge) ic_val = L"1";
    else if (icon_style_ == TrayIconStyle::CustomImage) ic_val = L"2";
    WritePrivateProfileStringW(L"Settings", L"TrayIconStyle", ic_val, ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"CustomTrayViPath", custom_tray_vi_path_.c_str(), ini.c_str());
    WritePrivateProfileStringW(L"Settings", L"CustomTrayEnPath", custom_tray_en_path_.c_str(), ini.c_str());

    const wchar_t* th_val = L"0";
    if (app_theme_ == AppTheme::Light) th_val = L"1";
    else if (app_theme_ == AppTheme::Dark) th_val = L"2";
    WritePrivateProfileStringW(L"Settings", L"AppTheme", th_val, ini.c_str());

    std::wstring logo_val = std::to_wstring(std::clamp(selected_logo_, 0, kLogoCount - 1));
    WritePrivateProfileStringW(L"Settings", L"AppLogo", logo_val.c_str(), ini.c_str());

    WritePrivateProfileSectionW(L"AutoCorrect", L"", ini.c_str());
    for (const auto& rule : ecfg.auto_correct_rules) {
        std::wstring key = u16_to_wide(rule.trigger);
        std::wstring val = u16_to_wide(rule.replacement);
        if (!key.empty() && !val.empty()) {
            WritePrivateProfileStringW(L"AutoCorrect", key.c_str(), val.c_str(), ini.c_str());
        }
    }
}

bool TrayApp::is_startup_enabled() const {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRegPath, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    LONG res = RegQueryValueExW(hKey, kStartupValueName, nullptr, &type, nullptr, &size);
    RegCloseKey(hKey);
    return (res == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > 0);
}

void TrayApp::set_startup_enabled(bool enabled) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRegPath, 0, KEY_WRITE, &hKey) != ERROR_SUCCESS) {
        return;
    }
    if (enabled) {
        wchar_t exe_path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
        std::wstring cmd = std::wstring(L"\"") + exe_path + L"\" --minimized";
        RegSetValueExW(hKey, kStartupValueName, 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(cmd.c_str()),
                       static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(hKey, kStartupValueName);
    }
    RegCloseKey(hKey);
}

HICON TrayApp::create_text_tray_icon(const wchar_t* text, COLORREF text_color, int icon_size) {
    if (icon_size < 16) icon_size = 16;
    constexpr int kSS = 4;
    const int hi = icon_size * kSS;

    BITMAPINFO hi_bmi{};
    hi_bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    hi_bmi.bmiHeader.biWidth = hi;
    hi_bmi.bmiHeader.biHeight = -hi;
    hi_bmi.bmiHeader.biPlanes = 1;
    hi_bmi.bmiHeader.biBitCount = 32;
    hi_bmi.bmiHeader.biCompression = BI_RGB;

    void* hi_bits = nullptr;
    HDC screen_dc = GetDC(nullptr);
    HBITMAP hi_bmp = CreateDIBSection(screen_dc, &hi_bmi, DIB_RGB_COLORS, &hi_bits, nullptr, 0);
    HDC hi_dc = CreateCompatibleDC(screen_dc);
    HGDIOBJ old_hi = SelectObject(hi_dc, hi_bmp);

    ZeroMemory(hi_bits, static_cast<size_t>(hi) * hi * 4);

    const int len = static_cast<int>(wcslen(text));
    const int font_h = -static_cast<int>(hi * 0.88f);

    HFONT probe_font = CreateFontW(
        font_h, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ old_font = SelectObject(hi_dc, probe_font);

    SIZE ext{};
    GetTextExtentPoint32W(hi_dc, text, len, &ext);

    HFONT draw_font = probe_font;
    if (ext.cx > hi && ext.cx > 0) {
        TEXTMETRICW tm{};
        GetTextMetricsW(hi_dc, &tm);
        int target_w = std::max(1, static_cast<int>(tm.tmAveCharWidth * (static_cast<float>(hi) / ext.cx)));
        draw_font = CreateFontW(
            font_h, target_w, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        SelectObject(hi_dc, draw_font);
        DeleteObject(probe_font);
    }

    SetBkMode(hi_dc, TRANSPARENT);
    SetTextColor(hi_dc, RGB(255, 255, 255));
    RECT rc{0, 0, hi, hi};
    DrawTextW(hi_dc, text, len, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);

    SelectObject(hi_dc, old_font);
    DeleteObject(draw_font);
    GdiFlush();

    const auto* raw_src = static_cast<const uint32_t*>(hi_bits);
    int min_x = hi, max_x = -1, min_y = hi, max_y = -1;
    for (int y = 0; y < hi; ++y) {
        for (int x = 0; x < hi; ++x) {
            if ((raw_src[y * hi + x] & 0xFFu) > 8) {
                if (x < min_x) min_x = x;
                if (x > max_x) max_x = x;
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
            }
        }
    }
    int shift_x = 0;
    int shift_y = 0;
    if (max_x >= min_x && max_y >= min_y) {
        shift_x = (hi / 2) - ((min_x + max_x) / 2);
        shift_y = (hi / 2) - ((min_y + max_y) / 2);
    }

    BITMAPINFO out_bmi{};
    out_bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    out_bmi.bmiHeader.biWidth = icon_size;
    out_bmi.bmiHeader.biHeight = -icon_size;
    out_bmi.bmiHeader.biPlanes = 1;
    out_bmi.bmiHeader.biBitCount = 32;
    out_bmi.bmiHeader.biCompression = BI_RGB;

    void* out_bits = nullptr;
    HBITMAP out_bmp = CreateDIBSection(screen_dc, &out_bmi, DIB_RGB_COLORS, &out_bits, nullptr, 0);

    auto* dst = static_cast<uint32_t*>(out_bits);
    const uint8_t tr = GetRValue(text_color);
    const uint8_t tg = GetGValue(text_color);
    const uint8_t tb = GetBValue(text_color);

    for (int y = 0; y < icon_size; ++y) {
        for (int x = 0; x < icon_size; ++x) {
            uint32_t sum = 0;
            for (int sy = 0; sy < kSS; ++sy) {
                int src_y = y * kSS + sy - shift_y;
                if (src_y < 0 || src_y >= hi) continue;
                const uint32_t* row = raw_src + src_y * hi;
                for (int sx = 0; sx < kSS; ++sx) {
                    int src_x = x * kSS + sx - shift_x;
                    if (src_x < 0 || src_x >= hi) continue;
                    sum += (row[src_x] & 0xFFu);
                }
            }
            float avg = static_cast<float>(sum) / (kSS * kSS);
            int alpha_i = static_cast<int>(avg * 1.25f + 0.5f);
            if (alpha_i > 255) alpha_i = 255;
            uint8_t a = static_cast<uint8_t>(alpha_i);
            uint8_t r = static_cast<uint8_t>((tr * a + 127) / 255);
            uint8_t g = static_cast<uint8_t>((tg * a + 127) / 255);
            uint8_t b = static_cast<uint8_t>((tb * a + 127) / 255);
            dst[y * icon_size + x] =
                (static_cast<uint32_t>(a) << 24) |
                (static_cast<uint32_t>(r) << 16) |
                (static_cast<uint32_t>(g) << 8) | b;
        }
    }

    SelectObject(hi_dc, old_hi);
    DeleteDC(hi_dc);
    DeleteObject(hi_bmp);

    HBITMAP mask_bmp = CreateBitmap(icon_size, icon_size, 1, 1, nullptr);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask_bmp;
    ii.hbmColor = out_bmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(mask_bmp);
    DeleteObject(out_bmp);
    ReleaseDC(nullptr, screen_dc);
    return icon;
}

HICON TrayApp::create_badge_icon(wchar_t letter, COLORREF bg_color) {
    constexpr int kSize = 32;
    constexpr float kRadius = 7.0f;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kSize;
    bmi.bmiHeader.biHeight = -kSize;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HDC screen_dc = GetDC(nullptr);
    HBITMAP color_bmp = CreateDIBSection(screen_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    HGDIOBJ old_bmp = SelectObject(mem_dc, color_bmp);

    HBRUSH bg_brush = CreateSolidBrush(bg_color);
    RECT rc{0, 0, kSize, kSize};
    FillRect(mem_dc, &rc, bg_brush);
    DeleteObject(bg_brush);

    HFONT font = CreateFontW(
        25, 0, 0, 0, FW_EXTRABOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ old_font = SelectObject(mem_dc, font);
    SetBkMode(mem_dc, TRANSPARENT);
    SetTextColor(mem_dc, RGB(255, 255, 255));

    wchar_t text[2] = {letter, L'\0'};
    RECT text_rc{0, -1, kSize, kSize};
    DrawTextW(mem_dc, text, 1, &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(mem_dc, old_font);
    DeleteObject(font);
    GdiFlush();

    auto* pixels = static_cast<uint32_t*>(bits);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            float dx = 0.0f;
            float dy = 0.0f;
            if (x < kRadius) dx = kRadius - (x + 0.5f);
            else if (x >= kSize - kRadius) dx = (x + 0.5f) - (kSize - kRadius);

            if (y < kRadius) dy = kRadius - (y + 0.5f);
            else if (y >= kSize - kRadius) dy = (y + 0.5f) - (kSize - kRadius);

            float dist = std::sqrt(dx * dx + dy * dy);
            uint32_t& px = pixels[y * kSize + x];
            if (dist > kRadius) {
                px = 0x00000000;
            } else if (dist > kRadius - 1.0f) {
                float cov = kRadius - dist;
                uint8_t a = static_cast<uint8_t>(cov * 255.0f);
                uint8_t r = static_cast<uint8_t>(((px >> 16) & 0xFF) * cov);
                uint8_t g = static_cast<uint8_t>(((px >> 8) & 0xFF) * cov);
                uint8_t b = static_cast<uint8_t>((px & 0xFF) * cov);
                px = (static_cast<uint32_t>(a) << 24) |
                     (static_cast<uint32_t>(r) << 16) |
                     (static_cast<uint32_t>(g) << 8) | b;
            } else {
                px = (px & 0x00FFFFFFu) | 0xFF000000u;
            }
        }
    }

    SelectObject(mem_dc, old_bmp);
    DeleteDC(mem_dc);

    HBITMAP mask_bmp = CreateBitmap(kSize, kSize, 1, 1, nullptr);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask_bmp;
    ii.hbmColor = color_bmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(mask_bmp);
    DeleteObject(color_bmp);
    ReleaseDC(nullptr, screen_dc);
    return icon;
}

HICON TrayApp::create_image_tray_icon(const std::wstring& image_path, int icon_size) {
    if (image_path.empty()) return nullptr;
    if (icon_size < 16) icon_size = 16;

    std::unique_ptr<Gdiplus::Bitmap> src(Gdiplus::Bitmap::FromFile(image_path.c_str(), FALSE));
    if (!src || src->GetLastStatus() != Gdiplus::Ok) {
        return nullptr;
    }

    const UINT sw = src->GetWidth();
    const UINT sh = src->GetHeight();
    if (sw == 0 || sh == 0) return nullptr;

    // Center-crop hình vuông (cover) để ảnh lấp đầy tối đa kích thước ô icon khay hệ thống
    const UINT side = (sw < sh) ? sw : sh;
    const INT sx = static_cast<INT>((sw - side) / 2);
    const INT sy = static_cast<INT>((sh - side) / 2);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = icon_size;
    bmi.bmiHeader.biHeight = -icon_size;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HDC screen_dc = GetDC(nullptr);
    HBITMAP color_bmp = CreateDIBSection(screen_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    HGDIOBJ old_bmp = SelectObject(mem_dc, color_bmp);
    ZeroMemory(bits, static_cast<size_t>(icon_size) * icon_size * 4);

    {
        Gdiplus::Graphics g(mem_dc);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);

        Gdiplus::ImageAttributes attr;
        attr.SetWrapMode(Gdiplus::WrapModeTileFlipXY);

        Gdiplus::Rect dst_rect(0, 0, icon_size, icon_size);
        g.DrawImage(src.get(), dst_rect, sx, sy, static_cast<INT>(side), static_cast<INT>(side),
                    Gdiplus::UnitPixel, &attr);
    }
    GdiFlush();

    // Bo nhẹ 4 góc với anti-aliasing mượt (radius ~22% kích thước icon)
    const float radius = static_cast<float>(icon_size) * 0.22f;
    auto* pixels = static_cast<uint32_t*>(bits);
    for (int y = 0; y < icon_size; ++y) {
        for (int x = 0; x < icon_size; ++x) {
            float dx = 0.0f;
            float dy = 0.0f;
            if (x < radius) dx = radius - (x + 0.5f);
            else if (x >= icon_size - radius) dx = (x + 0.5f) - (icon_size - radius);

            if (y < radius) dy = radius - (y + 0.5f);
            else if (y >= icon_size - radius) dy = (y + 0.5f) - (icon_size - radius);

            float dist = std::sqrt(dx * dx + dy * dy);
            uint32_t& px = pixels[y * icon_size + x];
            if (dist > radius) {
                px = 0x00000000u;
            } else if (dist > radius - 1.0f) {
                float cov = radius - dist;
                uint8_t a = static_cast<uint8_t>(((px >> 24) & 0xFFu) * cov);
                uint8_t r = static_cast<uint8_t>(((px >> 16) & 0xFFu) * cov);
                uint8_t g = static_cast<uint8_t>(((px >> 8) & 0xFFu) * cov);
                uint8_t b = static_cast<uint8_t>((px & 0xFFu) * cov);
                px = (static_cast<uint32_t>(a) << 24) |
                     (static_cast<uint32_t>(r) << 16) |
                     (static_cast<uint32_t>(g) << 8) | b;
            }
        }
    }

    SelectObject(mem_dc, old_bmp);
    DeleteDC(mem_dc);

    HBITMAP mask_bmp = CreateBitmap(icon_size, icon_size, 1, 1, nullptr);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask_bmp;
    ii.hbmColor = color_bmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(mask_bmp);
    DeleteObject(color_bmp);
    ReleaseDC(nullptr, screen_dc);
    return icon;
}

void TrayApp::create_tray_icons() {
    destroy_tray_icons();

    int sm_size = GetSystemMetrics(SM_CXSMICON);
    if (sm_size < 16) sm_size = 16;
    int prev_size = scale(28);
    if (prev_size < 24) prev_size = 24;
    COLORREF text_col = is_system_light_theme() ? RGB(20, 20, 20) : RGB(255, 255, 255);

    // Tạo sẵn preview bo góc cho 2 ảnh tùy chỉnh (nếu người dùng đã chọn)
    if (!custom_tray_vi_path_.empty()) {
        preview_custom_vi_ = create_image_tray_icon(custom_tray_vi_path_, prev_size);
    }
    if (!custom_tray_en_path_.empty()) {
        preview_custom_en_ = create_image_tray_icon(custom_tray_en_path_, prev_size);
    }

    if (icon_style_ == TrayIconStyle::ColorBadge) {
        icon_vi_ = create_badge_icon(L'V', RGB(217, 48, 37));
        icon_en_ = create_badge_icon(L'E', RGB(26, 115, 232));
    } else if (icon_style_ == TrayIconStyle::CustomImage) {
        icon_vi_ = create_image_tray_icon(custom_tray_vi_path_, sm_size);
        icon_en_ = create_image_tray_icon(custom_tray_en_path_, sm_size);
        // Nếu chế độ nào chưa chọn ảnh hoặc file đã bị xóa -> fallback mượt về chữ V / E
        if (!icon_vi_) icon_vi_ = create_text_tray_icon(L"V", text_col, sm_size);
        if (!icon_en_) icon_en_ = create_text_tray_icon(L"E", text_col, sm_size);
    } else {
        icon_vi_ = create_text_tray_icon(L"V", text_col, sm_size);
        icon_en_ = create_text_tray_icon(L"E", text_col, sm_size);
    }
}

void TrayApp::destroy_tray_icons() {
    if (icon_vi_) {
        DestroyIcon(icon_vi_);
        icon_vi_ = nullptr;
    }
    if (icon_en_) {
        DestroyIcon(icon_en_);
        icon_en_ = nullptr;
    }
    if (preview_custom_vi_) {
        DestroyIcon(preview_custom_vi_);
        preview_custom_vi_ = nullptr;
    }
    if (preview_custom_en_) {
        DestroyIcon(preview_custom_en_);
        preview_custom_en_ = nullptr;
    }
}

void TrayApp::pick_custom_tray_image(bool for_vietnamese) {
    wchar_t file_buf[MAX_PATH * 2] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"Ảnh biểu tượng (*.png;*.jpg;*.jpeg;*.bmp;*.ico;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.ico;*.gif\0Tất cả tệp (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = static_cast<DWORD>(ARRAYSIZE(file_buf));
    ofn.lpstrTitle = for_vietnamese
        ? L"Chọn ảnh biểu tượng khay cho chế độ Tiếng Việt (V)"
        : L"Chọn ảnh biểu tượng khay cho chế độ Tiếng Anh (E)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetOpenFileNameW(&ofn)) {
        return;
    }

    // Kiểm tra ảnh có mở được bằng GDI+ không trước khi lưu
    HICON test = create_image_tray_icon(file_buf, 24);
    if (!test) {
        MessageBoxW(hwnd_, L"Không thể đọc tệp ảnh này. Vui lòng chọn ảnh PNG, JPG, BMP hoặc ICO hợp lệ.",
                    L"WslyTelex", MB_ICONWARNING | MB_OK);
        return;
    }
    DestroyIcon(test);

    if (for_vietnamese) {
        custom_tray_vi_path_ = file_buf;
    } else {
        custom_tray_en_path_ = file_buf;
    }
    icon_style_ = TrayIconStyle::CustomImage;
    create_tray_icons();
    save_settings();
    update_tray_icon();
}

void TrayApp::clear_custom_tray_images() {
    custom_tray_vi_path_.clear();
    custom_tray_en_path_.clear();
    if (icon_style_ == TrayIconStyle::CustomImage) {
        icon_style_ = TrayIconStyle::WindowsText;
    }
    create_tray_icons();
    save_settings();
    update_tray_icon();
}

void TrayApp::add_tray_icon() {
    ZeroMemory(&nid_, sizeof(nid_));
    nid_.cbSize = sizeof(nid_);
    nid_.hWnd = hwnd_;
    nid_.uID = 1;
    nid_.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid_.uCallbackMessage = kWmTrayIcon;

    bool vi = hook_manager_.is_vietnamese_mode();
    nid_.hIcon = vi ? icon_vi_ : icon_en_;
    wcsncpy(nid_.szTip,
            vi ? L"WslyTelex - Tiếng Việt (V) • Click đúp mở Bảng điều khiển"
               : L"WslyTelex - Tiếng Anh (E) • Click đúp mở Bảng điều khiển",
            ARRAYSIZE(nid_.szTip) - 1);

    tray_added_ = (Shell_NotifyIconW(NIM_ADD, &nid_) == TRUE);
}

void TrayApp::update_tray_icon() {
    bool vi = hook_manager_.is_vietnamese_mode();
    if (tray_added_) {
        nid_.hIcon = vi ? icon_vi_ : icon_en_;
        wcsncpy(nid_.szTip,
                vi ? L"WslyTelex - Tiếng Việt (V) • Click đúp mở Bảng điều khiển"
                   : L"WslyTelex - Tiếng Anh (E) • Click đúp mở Bảng điều khiển",
                ARRAYSIZE(nid_.szTip) - 1);
        Shell_NotifyIconW(NIM_MODIFY, &nid_);
    }
    update_window_logo_icons();
    sync_ui_from_state();
}

void TrayApp::remove_tray_icon() {
    if (!tray_added_) return;
    Shell_NotifyIconW(NIM_DELETE, &nid_);
    tray_added_ = false;
}

void TrayApp::paint_main_window(HDC hdc) {
    RECT client{};
    GetClientRect(hwnd_, &client);
    FillRect(hdc, &client, hbr_bg_);

    HGDIOBJ old_font = SelectObject(hdc, font_bold_);
    SetBkMode(hdc, TRANSPARENT);

    auto draw_card = [&](int x, int y, int w, int h, const wchar_t* heading) {
        RECT cr{scale(x), scale(y), scale(x + w), scale(y + h)};
        HBRUSH cbr = CreateSolidBrush(col_card_);
        HPEN cpen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ ob = SelectObject(hdc, cbr);
        HGDIOBJ op = SelectObject(hdc, cpen);
        RoundRect(hdc, cr.left, cr.top, cr.right, cr.bottom, scale(8), scale(8));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(cbr);
        DeleteObject(cpen);

        if (heading && *heading) {
            SelectObject(hdc, font_bold_);
            SIZE sz{};
            GetTextExtentPoint32W(hdc, heading, static_cast<int>(wcslen(heading)), &sz);
            RECT hbg{cr.left + scale(10), cr.top - sz.cy / 2 - 1,
                     cr.left + scale(10) + sz.cx + scale(10), cr.top + sz.cy / 2 + 2};
            RECT top_half{hbg.left, hbg.top, hbg.right, cr.top + 1};
            RECT bot_half{hbg.left, cr.top + 1, hbg.right, hbg.bottom};
            FillRect(hdc, &top_half, hbr_bg_);
            FillRect(hdc, &bot_half, hbr_card_);

            SetTextColor(hdc, col_text_);
            RECT htxt{cr.left + scale(15), hbg.top, hbg.right, hbg.bottom};
            DrawTextW(hdc, heading, -1, &htxt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
    };

    // Card Điều khiển (luôn hiện)
    draw_card(16, 18, 434, 118, L"Điều khiển");
    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, col_muted_);
    RECT r1{scale(28), scale(36), scale(110), scale(60)};
    DrawTextW(hdc, L"Chế độ gõ:", -1, &r1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT r2{scale(28), scale(66), scale(110), scale(86)};
    DrawTextW(hdc, L"Phím chuyển:", -1, &r2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT r3{scale(28), scale(90), scale(110), scale(110)};
    DrawTextW(hdc, L"Đặt dấu:", -1, &r3, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Các Card mở rộng
    if (expanded_) {
        draw_card(16, 150, 286, 148, L"Hệ thống");
        draw_card(314, 150, 286, 148, L"Tùy chọn gõ & Chính tả");
        draw_card(16, 312, 584, 168, L"Giao diện & Logo");

        SelectObject(hdc, font_normal_);
        SetTextColor(hdc, col_muted_);
        RECT rt{scale(30), scale(340), scale(160), scale(358)};
        DrawTextW(hdc, L"Chủ đề (Theme):", -1, &rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT rl{scale(304), scale(322), scale(440), scale(338)};
        DrawTextW(hdc, L"Logo ứng dụng:", -1, &rl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // Đường kẻ phân tầng bên trong card Giao diện & Logo cho phần Biểu tượng khay hệ thống
        HPEN sub_pen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ osp = SelectObject(hdc, sub_pen);
        MoveToEx(hdc, scale(30), scale(408), nullptr);
        LineTo(hdc, scale(586), scale(408));
        SelectObject(hdc, osp);
        DeleteObject(sub_pen);

        RECT rtray{scale(30), scale(418), scale(260), scale(436)};
        DrawTextW(hdc, L"Biểu tượng khay hệ thống:", -1, &rtray, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // Đường phân cách Footer + thông số % CPU & RAM của chính tiến trình WslyTelex
    int footer_top = expanded_ ? scale(490) : scale(146);
    HPEN div_pen = CreatePen(PS_SOLID, 1, col_border_);
    HGDIOBJ old_pen = SelectObject(hdc, div_pen);
    MoveToEx(hdc, scale(16), footer_top, nullptr);
    LineTo(hdc, client.right - scale(16), footer_top);
    SelectObject(hdc, old_pen);
    DeleteObject(div_pen);

    SelectObject(hdc, font_small_);
    SetTextColor(hdc, col_muted_);
    RECT stats_rc{scale(348), footer_top + scale(9), client.right - scale(18), footer_top + scale(35)};
    DrawTextW(hdc, stats_text_.c_str(), -1, &stats_rc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, old_font);
}

void TrayApp::paint_autocorrect_window(HDC hdc) {
    RECT client{};
    GetClientRect(ac_hwnd_, &client);
    FillRect(hdc, &client, hbr_bg_);

    HGDIOBJ old_font = SelectObject(hdc, font_small_);
    SetBkMode(hdc, TRANSPARENT);

    // 1. Card nhập liệu phía trên (Obsidian Utility Panel style)
    RECT top_card{scale(14), scale(14), scale(kAcWidth - 14), scale(88)};
    {
        HBRUSH cbr = CreateSolidBrush(col_card_);
        HPEN cpen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ ob = SelectObject(hdc, cbr);
        HGDIOBJ op = SelectObject(hdc, cpen);
        RoundRect(hdc, top_card.left, top_card.top, top_card.right, top_card.bottom, scale(8), scale(8));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(cbr);
        DeleteObject(cpen);
    }

    SetTextColor(hdc, col_muted_);
    RECT lf{scale(26), scale(22), scale(178), scale(38)};
    DrawTextW(hdc, L"Từ gõ sai / viết tắt:", -1, &lf, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT lt{scale(190), scale(22), scale(374), scale(38)};
    DrawTextW(hdc, L"Tự sửa thành:", -1, &lt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Khung bo góc hiện đại quanh 2 ô EDIT (thay viền ClientEdge cổ điển)
    auto draw_input_frame = [&](int x, int y, int w, int h) {
        RECT ir{scale(x), scale(y), scale(x + w), scale(y + h)};
        HBRUSH ibr = CreateSolidBrush(col_input_);
        HPEN ipen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ ob = SelectObject(hdc, ibr);
        HGDIOBJ op = SelectObject(hdc, ipen);
        RoundRect(hdc, ir.left, ir.top, ir.right, ir.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(ibr);
        DeleteObject(ipen);
    };
    draw_input_frame(26, 42, 152, 30);
    draw_input_frame(190, 42, 186, 30);

    // 2. Card Bảng danh sách (Header tối/sáng đồng bộ 100%, không bị trắng chói!)
    RECT tbl_card{scale(14), scale(100), scale(kAcWidth - 14), scale(350)};
    {
        HBRUSH cbr = CreateSolidBrush(col_card_);
        HPEN cpen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ ob = SelectObject(hdc, cbr);
        HGDIOBJ op = SelectObject(hdc, cpen);
        RoundRect(hdc, tbl_card.left, tbl_card.top, tbl_card.right, tbl_card.bottom, scale(8), scale(8));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(cbr);
        DeleteObject(cpen);
    }

    // Header của bảng bên trong Card
    RECT hdr{tbl_card.left + 1, tbl_card.top + 1, tbl_card.right - 1, tbl_card.top + scale(30)};
    HBRUSH hbr_hdr = CreateSolidBrush(col_header_bg_);
    FillRect(hdc, &hdr, hbr_hdr);
    DeleteObject(hbr_hdr);

    // Đường kẻ dưới Header + đường phân cách 2 cột
    HPEN hpen = CreatePen(PS_SOLID, 1, col_border_);
    HGDIOBJ ohp = SelectObject(hdc, hpen);
    MoveToEx(hdc, tbl_card.left + 1, hdr.bottom, nullptr);
    LineTo(hdc, tbl_card.right - 1, hdr.bottom);
    int col_split = tbl_card.left + scale(178);
    MoveToEx(hdc, col_split, tbl_card.top + 1, nullptr);
    LineTo(hdc, col_split, hdr.bottom);
    SelectObject(hdc, ohp);
    DeleteObject(hpen);

    SelectObject(hdc, font_bold_);
    SetTextColor(hdc, col_muted_);
    RECT c0{tbl_card.left + scale(12), hdr.top, col_split - scale(6), hdr.bottom};
    DrawTextW(hdc, L"Từ gõ sai / Gõ tắt", -1, &c0, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT c1{col_split + scale(12), hdr.top, tbl_card.right - scale(10), hdr.bottom};
    DrawTextW(hdc, L"Tự sửa thành", -1, &c1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // 3. Nhãn đếm số quy tắc ở giữa thanh hành động đáy
    size_t count = hook_manager_.engine_config().auto_correct_rules.size();
    std::wstring count_str = std::to_wstring(count) + L" quy tắc";
    SelectObject(hdc, font_small_);
    SetTextColor(hdc, col_muted_);
    RECT cnt_rc{scale(282), scale(362), scale(396), scale(392)};
    DrawTextW(hdc, count_str.c_str(), -1, &cnt_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, old_font);
}

void TrayApp::draw_autocorrect_item(const DRAWITEMSTRUCT* dis) {
    if (!dis) return;
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    const auto& rules = hook_manager_.engine_config().auto_correct_rules;

    // Nếu bảng trống, vẽ dòng hướng dẫn nhẹ nhàng
    if (dis->itemID == static_cast<UINT>(-1) || rules.empty()) {
        FillRect(hdc, &rc, hbr_card_);
        if (rules.empty()) {
            HGDIOBJ of = SelectObject(hdc, font_normal_);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, col_muted_);
            DrawTextW(hdc, L"Chưa có quy tắc nào — nhập ở trên hoặc bấm 'Nạp mẫu sửa lỗi'",
                      -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, of);
        }
        return;
    }

    if (dis->itemID >= rules.size()) return;
    bool selected = (dis->itemState & ODS_SELECTED) != 0;

    HBRUSH bg_br = CreateSolidBrush(selected ? col_sel_bg_ : col_card_);
    FillRect(hdc, &rc, bg_br);
    DeleteObject(bg_br);

    // Thanh accent bên trái khi chọn dòng
    if (selected) {
        RECT bar{rc.left, rc.top + 1, rc.left + scale(3), rc.bottom - 1};
        HBRUSH abr = CreateSolidBrush(col_accent_);
        FillRect(hdc, &bar, abr);
        DeleteObject(abr);
    }

    // Đường kẻ chia dòng và chia 2 cột
    int col_split = scale(177);
    HPEN pen = CreatePen(PS_SOLID, 1, col_border_);
    HGDIOBJ op = SelectObject(hdc, pen);
    MoveToEx(hdc, rc.left, rc.bottom - 1, nullptr);
    LineTo(hdc, rc.right, rc.bottom - 1);
    MoveToEx(hdc, col_split, rc.top, nullptr);
    LineTo(hdc, col_split, rc.bottom);
    SelectObject(hdc, op);
    DeleteObject(pen);

    std::wstring from = u16_to_wide(rules[dis->itemID].trigger);
    std::wstring to = u16_to_wide(rules[dis->itemID].replacement);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ of = SelectObject(hdc, font_bold_);
    SetTextColor(hdc, selected ? col_accent_ : col_text_);
    RECT r0{rc.left + scale(12), rc.top, col_split - scale(8), rc.bottom - 1};
    DrawTextW(hdc, from.c_str(), -1, &r0, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, col_text_);
    RECT r1{col_split + scale(12), rc.top, rc.right - scale(10), rc.bottom - 1};
    DrawTextW(hdc, to.c_str(), -1, &r1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, of);
}

void TrayApp::draw_custom_check(HDC hdc, const RECT& rc, const wchar_t* text, bool checked, bool pressed) {
    FillRect(hdc, &rc, hbr_card_);

    int box = scale(15);
    int bx = rc.left + 1;
    int by = rc.top + ((rc.bottom - rc.top) - box) / 2;

    COLORREF fill = checked ? col_accent_ : (pressed ? col_btn_hover_ : col_card_);
    COLORREF border = checked ? col_accent_ : (dark_active_ ? RGB(92, 104, 128) : RGB(178, 188, 204));

    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(hdc, br);
    HGDIOBJ op = SelectObject(hdc, pen);
    RoundRect(hdc, bx, by, bx + box, by + box, scale(4), scale(4));
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(br);
    DeleteObject(pen);

    if (checked) {
        HPEN ck = CreatePen(PS_SOLID, std::max(2, scale(2)), RGB(255, 255, 255));
        HGDIOBJ ock = SelectObject(hdc, ck);
        MoveToEx(hdc, bx + scale(3), by + box / 2, nullptr);
        LineTo(hdc, bx + scale(6), by + box - scale(4));
        LineTo(hdc, bx + box - scale(3), by + scale(4));
        SelectObject(hdc, ock);
        DeleteObject(ck);
    }

    HGDIOBJ of = SelectObject(hdc, font_normal_);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, col_text_);
    RECT tr{bx + box + scale(7), rc.top, rc.right, rc.bottom};
    DrawTextW(hdc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, of);
}

void TrayApp::draw_custom_radio(HDC hdc, const RECT& rc, const wchar_t* text, bool checked, bool pressed) {
    FillRect(hdc, &rc, hbr_card_);

    int dia = scale(15);
    int rx = rc.left + 1;
    int ry = rc.top + ((rc.bottom - rc.top) - dia) / 2;

    COLORREF fill = checked ? col_accent_ : (pressed ? col_btn_hover_ : col_card_);
    COLORREF border = checked ? col_accent_ : (dark_active_ ? RGB(92, 104, 128) : RGB(178, 188, 204));

    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(hdc, br);
    HGDIOBJ op = SelectObject(hdc, pen);
    Ellipse(hdc, rx, ry, rx + dia, ry + dia);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(br);
    DeleteObject(pen);

    if (checked) {
        int inner = std::max(5, scale(5));
        int ix = rx + (dia - inner) / 2;
        int iy = ry + (dia - inner) / 2;
        HBRUSH wb = CreateSolidBrush(RGB(255, 255, 255));
        HPEN wp = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        HGDIOBJ owb = SelectObject(hdc, wb);
        HGDIOBJ owp = SelectObject(hdc, wp);
        Ellipse(hdc, ix, iy, ix + inner, iy + inner);
        SelectObject(hdc, owb);
        SelectObject(hdc, owp);
        DeleteObject(wb);
        DeleteObject(wp);
    }

    HGDIOBJ of = SelectObject(hdc, font_normal_);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, col_text_);
    RECT tr{rx + dia + scale(6), rc.top, rc.right, rc.bottom};
    DrawTextW(hdc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, of);
}

void TrayApp::draw_owner_button(const DRAWITEMSTRUCT* dis) {
    if (!dis) return;
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    const UINT id = dis->CtlID;

    // 1. Nút trong cửa sổ Bảng tự sửa lỗi (Auto-Correct Modal) & Hộp thoại Cập nhật
    if (id == kAcBtnAdd || id == kAcBtnDelete || id == kAcBtnSamples || id == kAcBtnClose ||
        id == kUpdBtnSkip || id == kUpdBtnLater || id == kUpdBtnInstall) {
        bool in_card = (id == kAcBtnAdd);
        FillRect(hdc, &rc, in_card ? hbr_card_ : hbr_bg_);

        bool primary = (id == kAcBtnAdd || id == kUpdBtnInstall);
        bool disabled = (dis->itemState & ODS_DISABLED) != 0;
        COLORREF fill = primary
            ? (disabled ? col_pill_bg_ : (pressed ? RGB(37, 99, 235) : col_accent_))
            : (pressed ? col_btn_hover_ : col_btn_bg_);
        COLORREF border = (primary && !disabled) ? col_accent_ : col_border_;

        HBRUSH br = CreateSolidBrush(fill);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of = SelectObject(hdc, primary ? font_bold_ : font_normal_);
        std::wstring txt = get_window_text_wide(dis->hwndItem);
        if (id == kAcBtnDelete) {
            draw_vector_icon(hdc, UiIcon::CloseX, rc.left + scale(16), (rc.top + rc.bottom) / 2,
                             scale(13), RGB(239, 68, 68), static_cast<float>(dpi_) / 96.0f);
            SetTextColor(hdc, col_text_);
            RECT tr{rc.left + scale(28), rc.top, rc.right - scale(6), rc.bottom};
            DrawTextW(hdc, txt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else if (id == kAcBtnSamples) {
            draw_vector_icon(hdc, UiIcon::Sparkles, rc.left + scale(16), (rc.top + rc.bottom) / 2,
                             scale(14), col_accent_, static_cast<float>(dpi_) / 96.0f);
            SetTextColor(hdc, col_text_);
            RECT tr{rc.left + scale(28), rc.top, rc.right - scale(6), rc.bottom};
            DrawTextW(hdc, txt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else {
            COLORREF tcol = disabled ? col_muted_ : (primary ? RGB(255, 255, 255) : col_text_);
            SetTextColor(hdc, tcol);
            DrawTextW(hdc, txt.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        SelectObject(hdc, of);
        return;
    }

    // 2. Nút chuyển chế độ gõ (Tiếng Việt = xanh accent đồng bộ với các nút tích chọn; Tiếng Anh = trung tính)
    if (id == kCtrlToggleMode) {
        FillRect(hdc, &rc, hbr_card_);
        const bool vi = hook_manager_.is_vietnamese_mode();
        COLORREF fill = vi
            ? (pressed ? (dark_active_ ? RGB(37, 99, 235) : RGB(24, 64, 180)) : col_accent_)
            : (pressed ? col_btn_hover_ : col_pill_bg_);
        COLORREF border = vi ? fill : col_border_;
        HBRUSH br = CreateSolidBrush(fill);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        HGDIOBJ of = SelectObject(hdc, font_bold_);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, vi ? RGB(255, 255, 255) : col_text_);
        DrawTextW(hdc, vi ? L"Tiếng Việt (V)" : L"Tiếng Anh (E)", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        return;
    }

    // 3. Badge Passive Buffer
    if (id == kCtrlPassiveBadge) {
        FillRect(hdc, &rc, hbr_card_);
        bool active = hook_manager_.engine_config().keep_buffer_on_switch;
        COLORREF bg = col_pill_bg_;
        COLORREF border = active ? col_border_ : col_card_;
        HBRUSH br = CreateSolidBrush(bg);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        HGDIOBJ of = SelectObject(hdc, font_small_);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, active ? col_text_ : col_muted_);
        DrawTextW(hdc, active ? L"Passive Buffer" : L"Buffer: Tắt", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        return;
    }

    // 4. 3 nút hành động cột phải + 4 nút Footer
    if (id == kCtrlBtnCloseHide || id == kCtrlBtnExitApp || id == kCtrlBtnExpandToggle ||
        id == kCtrlBtnManageAc || id == kCtrlBtnCheckUpdate || id == kCtrlBtnAbout || id == kCtrlBtnDefaults) {
        FillRect(hdc, &rc, hbr_bg_);
        bool is_expand = (id == kCtrlBtnExpandToggle);
        COLORREF bg = pressed ? col_btn_hover_ : col_btn_bg_;
        COLORREF border = is_expand ? col_accent_ : col_border_;

        HBRUSH br = CreateSolidBrush(bg);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        SetBkMode(hdc, TRANSPARENT);
        if (id == kCtrlBtnCloseHide || id == kCtrlBtnExitApp || id == kCtrlBtnExpandToggle) {
            UiIcon ico = UiIcon::CheckCircle;
            const wchar_t* text = L"Đóng";
            COLORREF gcol = RGB(34, 197, 94); // #22C55E xanh lá nổi bật
            if (id == kCtrlBtnExitApp) {
                ico = UiIcon::LogOut;
                text = L"Kết thúc";
                gcol = dark_active_ ? RGB(248, 113, 113) : RGB(220, 38, 38);
            } else if (id == kCtrlBtnExpandToggle) {
                ico = expanded_ ? UiIcon::ChevronUp : UiIcon::ChevronDown;
                text = expanded_ ? L"Thu nhỏ" : L"Mở rộng";
                gcol = col_accent_;
            }

            draw_vector_icon(hdc, ico, rc.left + scale(26), (rc.top + rc.bottom) / 2,
                             scale(16), gcol, static_cast<float>(dpi_) / 96.0f);

            HGDIOBJ of = SelectObject(hdc, font_bold_);
            SetTextColor(hdc, is_expand ? col_accent_ : col_text_);
            RECT tr{rc.left + scale(44), rc.top, rc.right - scale(8), rc.bottom};
            DrawTextW(hdc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, of);
        } else {
            std::wstring label;
            if (id == kCtrlBtnManageAc) {
                label = L"Bảng sửa lỗi (" + std::to_wstring(hook_manager_.engine_config().auto_correct_rules.size()) + L")...";
            } else if (id == kCtrlBtnCheckUpdate) {
                label = update_checking_.load() ? L"Đang check..." : L"Cập nhật";
            } else if (id == kCtrlBtnAbout) {
                label = L"Thông tin";
            } else {
                label = L"Mặc định";
            }
            HGDIOBJ of = SelectObject(hdc, font_small_);
            SetTextColor(hdc, col_text_);
            DrawTextW(hdc, label.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(hdc, of);
        }
        return;
    }

    // 5. 4 thẻ chọn Logo ứng dụng
    if (id >= kCtrlBtnLogo0 && id < kCtrlBtnLogo0 + kLogoCount) {
        FillRect(hdc, &rc, hbr_card_);
        int idx = static_cast<int>(id - kCtrlBtnLogo0);
        bool selected = (selected_logo_ == idx);

        COLORREF bg = selected
            ? (dark_active_ ? RGB(36, 52, 82) : RGB(236, 244, 255))
            : (pressed ? col_btn_hover_ : col_card_);
        COLORREF border = selected ? col_accent_ : col_border_;
        int pen_w = selected ? std::max(2, scale(2)) : 1;

        HBRUSH br = CreateSolidBrush(bg);
        HPEN pen = CreatePen(PS_SOLID, pen_w, border);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1, scale(7), scale(7));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        int ico_sz = scale(28);
        int ix = rc.left + ((rc.right - rc.left) - ico_sz) / 2;
        int iy = rc.top + scale(6);
        if (logo_icons_large_[idx]) {
            DrawIconEx(hdc, ix, iy, logo_icons_large_[idx], ico_sz, ico_sz, 0, nullptr, DI_NORMAL);
        }

        RECT txt_rc{rc.left + 2, iy + ico_sz + scale(1), rc.right - 2, rc.bottom - scale(3)};
        HGDIOBJ of = SelectObject(hdc, selected ? font_bold_ : font_small_);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, selected ? col_accent_ : col_text_);
        DrawTextW(hdc, kLogoShortNames[idx], -1, &txt_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        return;
    }

    // 5b. 2 thẻ chọn ảnh biểu tượng khay tùy chỉnh (Tiếng Việt / Tiếng Anh) + nút đặt lại
    if (id == kCtrlBtnPickViImg || id == kCtrlBtnPickEnImg) {
        FillRect(hdc, &rc, hbr_card_);
        const bool is_vi = (id == kCtrlBtnPickViImg);
        HICON prev_icon = is_vi ? preview_custom_vi_ : preview_custom_en_;
        const bool has_img = (prev_icon != nullptr);
        const bool active = (icon_style_ == TrayIconStyle::CustomImage) && has_img;

        COLORREF bg = active
            ? (dark_active_ ? RGB(36, 52, 82) : RGB(236, 244, 255))
            : (pressed ? col_btn_hover_ : col_btn_bg_);
        COLORREF border = active ? col_accent_ : col_border_;

        HBRUSH br = CreateSolidBrush(bg);
        HPEN pen = CreatePen(PS_SOLID, active ? std::max(1, scale(1)) : 1, border);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, scale(7), scale(7));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        // Khung ảnh xem trước 26x26 bo góc ở bên trái
        int psize = scale(26);
        int px = rc.left + scale(8);
        int py = rc.top + ((rc.bottom - rc.top) - psize) / 2;
        if (prev_icon) {
            DrawIconEx(hdc, px, py, prev_icon, psize, psize, 0, nullptr, DI_NORMAL);
        } else {
            HBRUSH ph_br = CreateSolidBrush(col_pill_bg_);
            HPEN ph_pen = CreatePen(PS_SOLID, 1, col_border_);
            HGDIOBJ ophb = SelectObject(hdc, ph_br);
            HGDIOBJ ophp = SelectObject(hdc, ph_pen);
            RoundRect(hdc, px, py, px + psize, py + psize, scale(5), scale(5));
            SelectObject(hdc, ophb);
            SelectObject(hdc, ophp);
            DeleteObject(ph_br);
            DeleteObject(ph_pen);

            HGDIOBJ of = SelectObject(hdc, font_bold_);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, col_muted_);
            RECT prc{px, py, px + psize, py + psize};
            DrawTextW(hdc, L"+", -1, &prc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, of);
        }

        // Nhãn bên phải
        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ of1 = SelectObject(hdc, font_bold_);
        SetTextColor(hdc, active ? col_accent_ : col_text_);
        RECT t1{px + psize + scale(7), rc.top + scale(6), rc.right - scale(4), rc.top + scale(22)};
        DrawTextW(hdc, is_vi ? L"Ảnh Việt" : L"Ảnh Anh", -1, &t1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, font_small_);
        SetTextColor(hdc, col_muted_);
        RECT t2{px + psize + scale(7), rc.top + scale(21), rc.right - scale(4), rc.bottom - scale(4)};
        DrawTextW(hdc, has_img ? L"Đổi ảnh..." : L"Chọn ảnh...", -1, &t2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of1);
        return;
    }

    if (id == kCtrlBtnClearCustomImg) {
        FillRect(hdc, &rc, hbr_card_);
        COLORREF bg = pressed ? col_btn_hover_ : col_btn_bg_;
        HBRUSH br = CreateSolidBrush(bg);
        HPEN pen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, scale(7), scale(7));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);

        draw_vector_icon(hdc, UiIcon::Reset, (rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2,
                         scale(15), col_text_, static_cast<float>(dpi_) / 96.0f);
        return;
    }

    // 6. Custom RadioButtons & CheckBoxes
    const EngineConfig& ecfg = hook_manager_.engine_config();
    const HookConfig& hcfg = hook_manager_.hook_config();
    std::wstring txt = get_window_text_wide(dis->hwndItem);

    switch (id) {
        case kCtrlRadCtrlShift:
            draw_custom_radio(hdc, rc, txt.c_str(), hcfg.shortcut == SwitchShortcut::CtrlShift, pressed);
            return;
        case kCtrlRadWinSpace:
            draw_custom_radio(hdc, rc, txt.c_str(), hcfg.shortcut == SwitchShortcut::WinSpace, pressed);
            return;
        case kCtrlRadAltZ:
            draw_custom_radio(hdc, rc, txt.c_str(), hcfg.shortcut == SwitchShortcut::AltZ, pressed);
            return;
        case kCtrlRadToneClassic:
            draw_custom_radio(hdc, rc, txt.c_str(), ecfg.tone_style == TonePlacementStyle::Classic, pressed);
            return;
        case kCtrlRadToneModern:
            draw_custom_radio(hdc, rc, txt.c_str(), ecfg.tone_style == TonePlacementStyle::Modern, pressed);
            return;
        case kCtrlRadThemeLight:
            draw_custom_radio(hdc, rc, txt.c_str(), app_theme_ == AppTheme::Light, pressed);
            return;
        case kCtrlRadThemeDark:
            draw_custom_radio(hdc, rc, txt.c_str(), app_theme_ == AppTheme::Dark, pressed);
            return;
        case kCtrlRadThemeSystem:
            draw_custom_radio(hdc, rc, txt.c_str(), app_theme_ == AppTheme::System, pressed);
            return;
        case kCtrlRadTrayText:
            draw_custom_radio(hdc, rc, txt.c_str(), icon_style_ == TrayIconStyle::WindowsText, pressed);
            return;
        case kCtrlRadTrayBadge:
            draw_custom_radio(hdc, rc, txt.c_str(), icon_style_ == TrayIconStyle::ColorBadge, pressed);
            return;
        case kCtrlRadTrayCustom:
            draw_custom_radio(hdc, rc, txt.c_str(), icon_style_ == TrayIconStyle::CustomImage, pressed);
            return;
        case kCtrlChkStartup:
            draw_custom_check(hdc, rc, txt.c_str(), is_startup_enabled(), pressed);
            return;
        case kCtrlChkStartMinimized:
            draw_custom_check(hdc, rc, txt.c_str(), start_minimized_, pressed);
            return;
        case kCtrlChkStartVi:
            draw_custom_check(hdc, rc, txt.c_str(), default_start_vi_, pressed);
            return;
        case kCtrlChkKeepBuffer:
            draw_custom_check(hdc, rc, txt.c_str(), ecfg.keep_buffer_on_switch, pressed);
            return;
        case kCtrlChkAutoUpdate:
            draw_custom_check(hdc, rc, txt.c_str(), auto_check_updates_, pressed);
            return;
        case kCtrlChkAutoRestore:
            draw_custom_check(hdc, rc, txt.c_str(), ecfg.auto_restore_english, pressed);
            return;
        case kCtrlChkAllowW:
            draw_custom_check(hdc, rc, txt.c_str(), ecfg.allow_w_as_u_horn, pressed);
            return;
        case kCtrlChkFixUrl:
            draw_custom_check(hdc, rc, txt.c_str(), hcfg.fix_browser_url_autocomplete, pressed);
            return;
        case kCtrlChkElectronSafe:
            draw_custom_check(hdc, rc, txt.c_str(), hcfg.electron_safe_send, pressed);
            return;
        case kCtrlChkAutoCorrect:
            draw_custom_check(hdc, rc, txt.c_str(), ecfg.enable_auto_correct, pressed);
            return;
        default:
            break;
    }
}

void TrayApp::create_main_controls() {
    expanded_controls_.clear();

    auto make_owner_btn = [&](const wchar_t* text, int x, int y, int w, int h, UINT id, bool collapsible = false) -> HWND {
        HWND c = CreateWindowExW(
            0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            scale(x), scale(y), scale(w), scale(h),
            hwnd_, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), hInstance_, nullptr);
        if (collapsible && c) {
            expanded_controls_.push_back(c);
        }
        return c;
    };

    // Hàng 1 - Card Điều khiển
    btn_toggle_mode_ = make_owner_btn(L"Tiếng Việt (V)", 114, 35, 118, 26, kCtrlToggleMode);
    btn_passive_badge_ = make_owner_btn(L"Passive Buffer", 240, 36, 102, 24, kCtrlPassiveBadge);

    rad_ctrl_shift_ = make_owner_btn(L"Ctrl + Shift", 114, 65, 96, 20, kCtrlRadCtrlShift);
    rad_win_space_ = make_owner_btn(L"Win + Space", 216, 65, 106, 20, kCtrlRadWinSpace);
    rad_alt_z_ = make_owner_btn(L"Alt + Z", 328, 65, 78, 20, kCtrlRadAltZ);

    rad_tone_classic_ = make_owner_btn(L"hòa, thúy, khỏe (Kiểu cũ)", 114, 89, 224, 20, kCtrlRadToneClassic);
    rad_tone_modern_ = make_owner_btn(L"hoà, thuý, khoẻ (Kiểu mới)", 114, 110, 224, 20, kCtrlRadToneModern);

    // Hàng 1 - 3 nút hành động cột phải
    btn_close_hide_ = make_owner_btn(L"Đóng", 464, 18, 136, 34, kCtrlBtnCloseHide);
    btn_exit_app_ = make_owner_btn(L"Kết thúc", 464, 60, 136, 34, kCtrlBtnExitApp);
    btn_expand_toggle_ = make_owner_btn(L"Mở rộng", 464, 102, 136, 34, kCtrlBtnExpandToggle);

    // Hàng 2 - Card Hệ thống (trái)
    chk_startup_ = make_owner_btn(L"Khởi động cùng Windows", 28, 169, 260, 22, kCtrlChkStartup, true);
    chk_start_minimized_ = make_owner_btn(L"Khởi động thu nhỏ xuống khay", 28, 194, 260, 22, kCtrlChkStartMinimized, true);
    chk_start_vi_ = make_owner_btn(L"Bật Tiếng Việt khi khởi động", 28, 219, 260, 22, kCtrlChkStartVi, true);
    chk_keep_buffer_ = make_owner_btn(L"Giữ từ đang gõ khi chuyển E → V", 28, 244, 260, 22, kCtrlChkKeepBuffer, true);
    chk_auto_update_ = make_owner_btn(L"Tự động kiểm tra cập nhật khi mở", 28, 269, 260, 22, kCtrlChkAutoUpdate, true);

    // Hàng 2 - Card Tùy chọn gõ & Chính tả (phải)
    chk_auto_restore_ = make_owner_btn(L"Kiểm tra chính tả & khôi phục từ tiếng Anh", 326, 169, 264, 22, kCtrlChkAutoRestore, true);
    chk_allow_w_ = make_owner_btn(L"Cho phép gõ 'w' thành 'ư' ở đầu từ", 326, 194, 264, 22, kCtrlChkAllowW, true);
    chk_fix_url_ = make_owner_btn(L"Sửa lỗi gợi ý thanh URL trình duyệt", 326, 219, 264, 22, kCtrlChkFixUrl, true);
    chk_electron_safe_ = make_owner_btn(L"Tương thích cao cho Discord / Electron", 326, 244, 264, 22, kCtrlChkElectronSafe, true);
    chk_auto_correct_ = make_owner_btn(L"Tự sửa lỗi & gõ tắt (Space / dấu câu)", 326, 269, 264, 22, kCtrlChkAutoCorrect, true);

    // Hàng 3 - Card Giao diện & Logo
    rad_theme_light_ = make_owner_btn(L"Light", 30, 362, 66, 20, kCtrlRadThemeLight, true);
    rad_theme_dark_ = make_owner_btn(L"Dark", 104, 362, 66, 20, kCtrlRadThemeDark, true);
    rad_theme_system_ = make_owner_btn(L"Auto", 178, 362, 66, 20, kCtrlRadThemeSystem, true);

    for (int i = 0; i < kLogoCount; ++i) {
        btn_logos_[i] = make_owner_btn(
            kLogoShortNames[i], 304 + i * 71, 342, 64, 54,
            static_cast<UINT>(kCtrlBtnLogo0 + i), true);
    }

    // Hàng 3 (tầng dưới) - Biểu tượng khay hệ thống (Chữ V/E, Nền màu, hoặc 2 Ảnh tùy chỉnh bo góc)
    rad_tray_text_ = make_owner_btn(L"Chữ V/E", 30, 442, 74, 20, kCtrlRadTrayText, true);
    rad_tray_badge_ = make_owner_btn(L"Nền màu", 108, 442, 76, 20, kCtrlRadTrayBadge, true);
    rad_tray_custom_ = make_owner_btn(L"Ảnh riêng", 188, 442, 92, 20, kCtrlRadTrayCustom, true);

    btn_pick_vi_img_ = make_owner_btn(L"Ảnh Việt", 304, 422, 118, 44, kCtrlBtnPickViImg, true);
    btn_pick_en_img_ = make_owner_btn(L"Ảnh Anh", 428, 422, 118, 44, kCtrlBtnPickEnImg, true);
    btn_clear_custom_img_ = make_owner_btn(L"↺", 552, 422, 32, 44, kCtrlBtnClearCustomImg, true);

    // Footer buttons
    btn_manage_ac_ = make_owner_btn(L"Bảng sửa lỗi (0)...", 16, 155, 122, 26, kCtrlBtnManageAc);
    btn_check_update_ = make_owner_btn(L"Cập nhật", 144, 155, 76, 26, kCtrlBtnCheckUpdate);
    btn_about_ = make_owner_btn(L"Thông tin", 226, 155, 72, 26, kCtrlBtnAbout);
    btn_defaults_ = make_owner_btn(L"Mặc định", 304, 155, 72, 26, kCtrlBtnDefaults);
}

void TrayApp::update_layout_for_expand_state() {
    if (!hwnd_) return;

    for (HWND c : expanded_controls_) {
        if (c) ShowWindow(c, expanded_ ? SW_SHOW : SW_HIDE);
    }

    int footer_btn_y = expanded_ ? scale(499) : scale(155);
    SetWindowPos(btn_manage_ac_, nullptr, scale(16), footer_btn_y, scale(122), scale(26), SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(btn_check_update_, nullptr, scale(144), footer_btn_y, scale(76), scale(26), SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(btn_about_, nullptr, scale(226), footer_btn_y, scale(72), scale(26), SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(btn_defaults_, nullptr, scale(304), footer_btn_y, scale(72), scale(26), SWP_NOZORDER | SWP_NOACTIVATE);

    DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
    DWORD ex_style = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_EXSTYLE));
    RECT wr{0, 0, scale(kClientWidth), expanded_ ? scale(kClientHeightExpanded) : scale(kClientHeightCompact)};
    AdjustWindowRectEx(&wr, style, FALSE, ex_style);

    SetWindowPos(hwnd_, nullptr, 0, 0, wr.right - wr.left, wr.bottom - wr.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void TrayApp::sync_ui_from_state() {
    if (!hwnd_) return;
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void TrayApp::update_resource_stats() {
    auto ft_to_u64 = [](const FILETIME& ft) -> uint64_t {
        return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    };

    HANDLE self = GetCurrentProcess();

    // 1. Đo RAM (Private Working Set / Commit của chính WslyTelex.exe)
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(self, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        SIZE_T bytes = (pmc.PrivateUsage > 0) ? pmc.PrivateUsage : pmc.WorkingSetSize;
        ram_mb_ = static_cast<double>(bytes) / (1024.0 * 1024.0);
    }

    // 2. Đo % CPU của tiến trình (cùng công thức tổng thời gian các core như Task Manager)
    FILETIME ft_create{}, ft_exit{}, ft_pkernel{}, ft_puser{};
    FILETIME ft_sidle{}, ft_skernel{}, ft_suser{};
    if (GetProcessTimes(self, &ft_create, &ft_exit, &ft_pkernel, &ft_puser) &&
        GetSystemTimes(&ft_sidle, &ft_skernel, &ft_suser)) {
        uint64_t proc_now = ft_to_u64(ft_pkernel) + ft_to_u64(ft_puser);
        uint64_t sys_now = ft_to_u64(ft_skernel) + ft_to_u64(ft_suser);
        if (prev_sys_time_ != 0 && sys_now > prev_sys_time_) {
            uint64_t proc_delta = (proc_now >= prev_proc_time_) ? (proc_now - prev_proc_time_) : 0;
            uint64_t sys_delta = sys_now - prev_sys_time_;
            cpu_percent_ = (static_cast<double>(proc_delta) * 100.0) / static_cast<double>(sys_delta);
            if (cpu_percent_ < 0.0) cpu_percent_ = 0.0;
            if (cpu_percent_ > 100.0) cpu_percent_ = 100.0;
        }
        prev_proc_time_ = proc_now;
        prev_sys_time_ = sys_now;
    }

    wchar_t buf[64] = {};
    swprintf(buf, ARRAYSIZE(buf), L"CPU %.1f%%  •  RAM %.1f MB", cpu_percent_, ram_mb_);
    stats_text_ = buf;

    if (hwnd_ && IsWindowVisible(hwnd_)) {
        int footer_top = expanded_ ? scale(490) : scale(146);
        RECT stats_rc{scale(382), footer_top + scale(4), scale(kClientWidth - 14), footer_top + scale(38)};
        InvalidateRect(hwnd_, &stats_rc, FALSE);
    }
}

void TrayApp::show_main_window() {
    if (!hwnd_) return;
    if (!IsWindowVisible(hwnd_)) {
        // Mỗi lần mở lại từ khay hệ thống (sau khi đã minimize/đóng), luôn ở dạng thu gọn
        expanded_ = false;
    }
    update_layout_for_expand_state();
    apply_theme();
    update_resource_stats();
    SetTimer(hwnd_, kTimerResourceStats, 1000, nullptr);
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd_);
}

void TrayApp::hide_main_window() {
    if (hwnd_) {
        KillTimer(hwnd_, kTimerResourceStats);
    }
    if (ac_hwnd_) {
        DestroyWindow(ac_hwnd_);
        ac_hwnd_ = nullptr;
    }
    expanded_ = false;
    if (hwnd_) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void TrayApp::show_about_dialog() {
#if WSLY_IS_RELEASE
    std::wstring ver_header = std::wstring(L"WslyTelex v") + WSLY_VERSION_WSTR;
#else
    std::wstring ver_header = std::wstring(L"WslyTelex v") + WSLY_VERSION_WSTR + L" (Dev)";
#endif
    std::wstring msg =
        ver_header + L" — Bộ gõ Tiếng Việt Telex Zero-Latency\n\n"
        L"• Passive Buffer: giữ từ đang gõ khi chuyển E → V (vd: 'la' → 'lắm')\n"
        L"• Space-Backspace Recall: gõ 'lai ', xóa cách rồi bấm 'j' → 'lại'\n"
        L"• Zero-Latency Pass-Through: giữ nguyên gợi ý thanh URL (y + Enter → YouTube)\n"
        L"• Minimal-Diff Unicode: ổn định trên Discord, Electron, trình duyệt\n"
        L"• Kiểm tra chính tả, bảng tự sửa lỗi & cập nhật tự động từ GitHub\n\n"
        L"GitHub: " + WSLY_GITHUB_URL;
    MessageBoxW(hwnd_, msg.c_str(), L"Thông tin — WslyTelex", MB_ICONINFORMATION | MB_OK);
}

void TrayApp::start_update_check(bool manual) {
    if (update_checking_.exchange(true)) {
        return;
    }
    sync_ui_from_state();

    HWND target_hwnd = hwnd_;
    std::wstring cur_ver = WSLY_VERSION_WSTR;
    std::thread([this, target_hwnd, cur_ver, manual]() {
        UpdateInfo* info = new UpdateInfo(check_github_latest_release(cur_ver));
        update_checking_.store(false);
        if (target_hwnd && IsWindow(target_hwnd)) {
            PostMessageW(target_hwnd, kWmUpdateCheckDone, manual ? 1 : 0, reinterpret_cast<LPARAM>(info));
        } else {
            delete info;
        }
    }).detach();
}

void TrayApp::paint_update_window(HDC hdc) {
    RECT client{};
    GetClientRect(upd_hwnd_, &client);
    FillRect(hdc, &client, hbr_bg_);

    int logo_idx = std::clamp(selected_logo_, 0, kLogoCount - 1);
    int ico_sz = scale(34);
    if (logo_icons_large_[logo_idx]) {
        DrawIconEx(hdc, scale(16), scale(14), logo_icons_large_[logo_idx], ico_sz, ico_sz, 0, nullptr, DI_NORMAL);
    }

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ of = SelectObject(hdc, font_bold_);
    SetTextColor(hdc, col_text_);
    std::wstring heading = L"Có phiên bản mới: v" + pending_update_.latest_version;
    RECT r_head{scale(60), scale(14), scale(kUpdWidth - 16), scale(33)};
    DrawTextW(hdc, heading.c_str(), -1, &r_head, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, font_small_);
    SetTextColor(hdc, col_muted_);
    std::wstring sub = L"Phiên bản hiện tại: v" + pending_update_.current_version +
                       L"   →   Mới nhất: v" + pending_update_.latest_version;
    RECT r_sub{scale(60), scale(33), scale(kUpdWidth - 16), scale(49)};
    DrawTextW(hdc, sub.c_str(), -1, &r_sub, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // Khung card cho Release Notes
    RECT note_card{scale(16), scale(62), scale(kUpdWidth - 16), scale(232)};
    HBRUSH cbr = CreateSolidBrush(col_card_);
    HPEN cpen = CreatePen(PS_SOLID, 1, col_border_);
    HGDIOBJ ob = SelectObject(hdc, cbr);
    HGDIOBJ op = SelectObject(hdc, cpen);
    RoundRect(hdc, note_card.left, note_card.top, note_card.right, note_card.bottom, scale(8), scale(8));
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(cbr);
    DeleteObject(cpen);

    // Thanh tiến độ & trạng thái tải (nếu đang tải)
    if (update_progress_ >= 0) {
        RECT st_rc{scale(16), scale(239), scale(kUpdWidth - 16), scale(255)};
        SetTextColor(hdc, col_muted_);
        DrawTextW(hdc, update_status_text_.c_str(), -1, &st_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        RECT bar_bg{scale(16), scale(259), scale(kUpdWidth - 16), scale(267)};
        HBRUSH bbg = CreateSolidBrush(col_pill_bg_);
        HPEN bpen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ ob2 = SelectObject(hdc, bbg);
        HGDIOBJ op2 = SelectObject(hdc, bpen);
        RoundRect(hdc, bar_bg.left, bar_bg.top, bar_bg.right, bar_bg.bottom, scale(4), scale(4));
        SelectObject(hdc, ob2);
        SelectObject(hdc, op2);
        DeleteObject(bbg);
        DeleteObject(bpen);

        int pct = std::clamp(update_progress_, 0, 100);
        int fill_w = ((bar_bg.right - bar_bg.left) * pct) / 100;
        if (fill_w > 2) {
            RECT bar_fg{bar_bg.left, bar_bg.top, bar_bg.left + fill_w, bar_bg.bottom};
            HBRUSH bfg = CreateSolidBrush(col_accent_);
            HPEN fpen = CreatePen(PS_SOLID, 1, col_accent_);
            HGDIOBJ ob3 = SelectObject(hdc, bfg);
            HGDIOBJ op3 = SelectObject(hdc, fpen);
            RoundRect(hdc, bar_fg.left, bar_fg.top, bar_fg.right, bar_fg.bottom, scale(4), scale(4));
            SelectObject(hdc, ob3);
            SelectObject(hdc, op3);
            DeleteObject(bfg);
            DeleteObject(fpen);
        }
    } else {
        RECT st_rc{scale(16), scale(242), scale(kUpdWidth - 16), scale(264)};
        SetTextColor(hdc, col_muted_);
        DrawTextW(hdc, L"Bạn có muốn tải và cập nhật ngay bây giờ không?",
                  -1, &st_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    SelectObject(hdc, of);
}

void TrayApp::open_update_dialog(const UpdateInfo& info) {
    pending_update_ = info;
    update_progress_ = -1;
    update_status_text_.clear();

    if (upd_hwnd_ && IsWindow(upd_hwnd_)) {
        ShowWindow(upd_hwnd_, SW_SHOWNORMAL);
        SetForegroundWindow(upd_hwnd_);
        InvalidateRect(upd_hwnd_, nullptr, TRUE);
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = UpdateDialogProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kUpdateDialogClassName;
    RegisterClassExW(&wc);

    RECT wr{0, 0, scale(kUpdWidth), scale(kUpdHeight)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);
    int win_w = wr.right - wr.left;
    int win_h = wr.bottom - wr.top;

    RECT work{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    int x = work.left + ((work.right - work.left) - win_w) / 2;
    int y = work.top + ((work.bottom - work.top) - win_h) / 2;

    upd_hwnd_ = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kUpdateDialogClassName,
        L"Cập nhật WslyTelex",
        style, x, y, win_w, win_h, hwnd_, nullptr, hInstance_, this);
    if (!upd_hwnd_) return;

    auto make_u = [&](const wchar_t* cls, const wchar_t* text, DWORD st,
                      int cx, int cy, int cw, int ch, UINT id, HFONT font) -> HWND {
        HWND c = CreateWindowExW(
            0, cls, text, WS_CHILD | WS_VISIBLE | st,
            scale(cx), scale(cy), scale(cw), scale(ch),
            upd_hwnd_, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), hInstance_, nullptr);
        if (c && font) {
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
        return c;
    };

    // Chuyển đổi \n -> \r\n để EDIT multiline hiển thị xuống dòng chuẩn Win32
    std::wstring notes = pending_update_.release_notes;
    if (notes.empty()) {
        notes = L"Bản phát hành " + pending_update_.release_title + L" đã sẵn sàng để tải về từ GitHub.";
    } else {
        std::wstring formatted;
        formatted.reserve(notes.size() + 32);
        for (size_t i = 0; i < notes.size(); ++i) {
            if (notes[i] == L'\n' && (i == 0 || notes[i - 1] != L'\r')) {
                formatted += L"\r\n";
            } else {
                formatted.push_back(notes[i]);
            }
        }
        notes = std::move(formatted);
    }

    upd_edit_notes_ = make_u(L"EDIT", notes.c_str(),
                             ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                             24, 70, kUpdWidth - 48, 154, kUpdEditNotes, font_normal_);

    upd_btn_skip_ = make_u(L"BUTTON", L"Bỏ qua bản này", BS_OWNERDRAW | WS_TABSTOP,
                           16, 276, 118, 30, kUpdBtnSkip, font_normal_);
    upd_btn_later_ = make_u(L"BUTTON", L"Nhắc sau", BS_OWNERDRAW | WS_TABSTOP,
                            234, 276, 94, 30, kUpdBtnLater, font_normal_);
    upd_btn_install_ = make_u(L"BUTTON", L"Cập nhật ngay", BS_OWNERDRAW | BS_DEFPUSHBUTTON | WS_TABSTOP,
                              336, 276, 116, 30, kUpdBtnInstall, font_bold_);

    update_window_logo_icons();
    apply_theme();
    ShowWindow(upd_hwnd_, SW_SHOWNORMAL);
    UpdateWindow(upd_hwnd_);
    SetForegroundWindow(upd_hwnd_);
}

void TrayApp::start_update_download() {
    if (update_downloading_.exchange(true)) return;

    // Nếu release chưa có file .exe trực tiếp -> mở trang GitHub Releases trên trình duyệt
    if (pending_update_.download_url.empty()) {
        update_downloading_.store(false);
        if (!pending_update_.html_url.empty()) {
            ShellExecuteW(nullptr, L"open", pending_update_.html_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (upd_hwnd_) DestroyWindow(upd_hwnd_);
        return;
    }

    update_progress_ = 0;
    update_status_text_ = L"Đang tải bản cập nhật v" + pending_update_.latest_version + L"... 0%";
    if (upd_btn_skip_) EnableWindow(upd_btn_skip_, FALSE);
    if (upd_btn_later_) EnableWindow(upd_btn_later_, FALSE);
    if (upd_btn_install_) EnableWindow(upd_btn_install_, FALSE);
    if (upd_hwnd_) InvalidateRect(upd_hwnd_, nullptr, TRUE);

    wchar_t exe_buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::wstring current_exe = exe_buf;
    std::wstring download_dest = current_exe + L".update";
    std::wstring url = pending_update_.download_url;
    HWND main_hwnd = hwnd_;

    std::thread([this, main_hwnd, url, current_exe, download_dest]() {
        std::wstring err;
        bool ok = download_update_file(
            url, download_dest,
            [main_hwnd](int pct) {
                if (main_hwnd && IsWindow(main_hwnd)) {
                    PostMessageW(main_hwnd, kWmUpdateProgress, static_cast<WPARAM>(pct), 0);
                }
            },
            err);

        if (ok) {
            ok = launch_self_replace_and_restart(current_exe, download_dest, err);
        }

        update_downloading_.store(false);
        if (main_hwnd && IsWindow(main_hwnd)) {
            std::wstring* err_ptr = ok ? nullptr : new std::wstring(err);
            PostMessageW(main_hwnd, kWmUpdateDownloadDone, ok ? 1 : 0, reinterpret_cast<LPARAM>(err_ptr));
        }
    }).detach();
}

void TrayApp::reset_to_defaults() {
    EngineConfig ecfg = hook_manager_.engine_config();
    ecfg.tone_style = TonePlacementStyle::Classic;
    ecfg.allow_w_as_u_horn = true;
    ecfg.auto_restore_english = true;
    ecfg.keep_buffer_on_switch = true;
    ecfg.enable_auto_correct = false;
    hook_manager_.set_engine_config(ecfg);

    HookConfig hcfg;
    hcfg.shortcut = SwitchShortcut::CtrlShift;
    hcfg.fix_browser_url_autocomplete = true;
    hcfg.electron_safe_send = false;
    hook_manager_.set_hook_config(hcfg);

    start_minimized_ = false;
    default_start_vi_ = true;
    auto_check_updates_ = true;
    skipped_update_version_.clear();
    expanded_ = false;
    icon_style_ = TrayIconStyle::WindowsText;
    app_theme_ = AppTheme::System;
    selected_logo_ = 0;

    create_tray_icons();
    hook_manager_.set_vietnamese_mode(true, true);

    save_settings();
    update_layout_for_expand_state();
    apply_theme();
    update_tray_icon();
}

void TrayApp::open_autocorrect_window() {
    if (ac_hwnd_ && IsWindow(ac_hwnd_)) {
        ShowWindow(ac_hwnd_, SW_SHOWNORMAL);
        SetForegroundWindow(ac_hwnd_);
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = AutoCorrectProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kAutoCorrectClassName;
    RegisterClassExW(&wc);

    RECT wr{0, 0, scale(kAcWidth), scale(kAcHeight)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);
    int win_w = wr.right - wr.left;
    int win_h = wr.bottom - wr.top;

    // Luôn căn theo khung kích thước MỞ RỘNG của cửa sổ chính để vị trí cửa sổ viết tắt
    // khi menu thu gọn trùng khớp hoàn toàn với lúc menu mở rộng (kể cả khi kéo cửa sổ đi nơi khác).
    RECT main_rc{};
    GetWindowRect(hwnd_, &main_rc);
    DWORD main_style = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
    DWORD main_ex_style = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_EXSTYLE));
    RECT exp_rc{0, 0, scale(kClientWidth), scale(kClientHeightExpanded)};
    AdjustWindowRectEx(&exp_rc, main_style, FALSE, main_ex_style);
    int exp_w = exp_rc.right - exp_rc.left;
    int exp_h = exp_rc.bottom - exp_rc.top;

    int x = main_rc.left + (exp_w - win_w) / 2;
    int y = main_rc.top + (exp_h - win_h) / 2;

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromRect(&main_rc, MONITOR_DEFAULTTONEAREST);
    if (GetMonitorInfoW(mon, &mi)) {
        const RECT& work = mi.rcWork;
        if (x + win_w > work.right) x = work.right - win_w;
        if (x < work.left) x = work.left;
        if (y + win_h > work.bottom) y = work.bottom - win_h;
        if (y < work.top) y = work.top;
    }

    ac_hwnd_ = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kAutoCorrectClassName,
        L"Bảng tự sửa lỗi & gõ tắt — WslyTelex",
        style, x, y, win_w, win_h, hwnd_, nullptr, hInstance_, this);
    if (!ac_hwnd_) return;

    auto make_ac = [&](const wchar_t* cls, const wchar_t* text, DWORD st,
                       int cx, int cy, int cw, int ch, UINT id, HFONT font) -> HWND {
        HWND c = CreateWindowExW(
            0, cls, text, WS_CHILD | WS_VISIBLE | st,
            scale(cx), scale(cy), scale(cw), scale(ch),
            ac_hwnd_, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), hInstance_, nullptr);
        if (c && font) {
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
        return c;
    };

    // 2 ô nhập nằm gọn trong khung bo góc custom vẽ ở paint_autocorrect_window
    ac_edit_from_ = make_ac(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP,
                            33, 49, 138, 18, kAcEditFrom, font_normal_);
    SendMessageW(ac_edit_from_, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(L"vd: ko, dc, trog"));

    ac_edit_to_ = make_ac(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP,
                          197, 49, 172, 18, kAcEditTo, font_normal_);
    SendMessageW(ac_edit_to_, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(L"vd: không, được, trong"));

    ac_btn_add_ = make_ac(L"BUTTON", L"Thêm / Lưu", BS_OWNERDRAW | BS_DEFPUSHBUTTON | WS_TABSTOP,
                          388, 42, 102, 30, kAcBtnAdd, font_bold_);

    // Bảng danh sách Custom Owner-Draw LISTBOX (hỗ trợ Ctrl+Click chọn nhiều, Shift+Click, Ctrl+A chọn tất, Delete xóa)
    ac_list_ = make_ac(L"LISTBOX", L"",
                       LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOTIFY | LBS_EXTENDEDSEL |
                           LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP,
                       15, 131, kAcWidth - 30, 218, kAcListBox, font_normal_);
    SendMessageW(ac_list_, LB_SETITEMHEIGHT, 0, scale(28));
    SetWindowSubclass(ac_list_, AutoCorrectListProc, 1, reinterpret_cast<DWORD_PTR>(this));

    ac_btn_delete_ = make_ac(L"BUTTON", L"Xóa mục chọn", BS_OWNERDRAW | WS_TABSTOP,
                             14, 362, 122, 30, kAcBtnDelete, font_normal_);
    ac_btn_samples_ = make_ac(L"BUTTON", L"Nạp mẫu sửa lỗi", BS_OWNERDRAW | WS_TABSTOP,
                              144, 362, 136, 30, kAcBtnSamples, font_normal_);
    ac_btn_close_ = make_ac(L"BUTTON", L"Đóng", BS_OWNERDRAW | WS_TABSTOP,
                            404, 362, 98, 30, kAcBtnClose, font_normal_);

    update_window_logo_icons();
    apply_theme();
    refresh_autocorrect_list();
    ShowWindow(ac_hwnd_, SW_SHOWNORMAL);
    UpdateWindow(ac_hwnd_);
    SetFocus(ac_edit_from_);
}

void TrayApp::refresh_autocorrect_list() {
    if (!ac_list_) return;
    SendMessageW(ac_list_, LB_RESETCONTENT, 0, 0);
    const auto& rules = hook_manager_.engine_config().auto_correct_rules;
    if (rules.empty()) {
        // Thêm 1 mục placeholder để hiển thị dòng thông báo trống gọn gàng
        SendMessageW(ac_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L""));
    } else {
        for (const auto& rule : rules) {
            std::wstring label = u16_to_wide(rule.trigger);
            SendMessageW(ac_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
    }
    if (ac_hwnd_) {
        InvalidateRect(ac_hwnd_, nullptr, TRUE);
    }
    sync_ui_from_state();
}

void TrayApp::add_or_update_autocorrect_from_inputs() {
    std::wstring from = trim_wide(get_window_text_wide(ac_edit_from_));
    std::wstring to = trim_wide(get_window_text_wide(ac_edit_to_));
    if (from.empty() || to.empty()) {
        MessageBoxW(ac_hwnd_, L"Vui lòng nhập đầy đủ cả 'Từ gõ sai' và 'Tự sửa thành'.",
                    L"WslyTelex", MB_ICONINFORMATION | MB_OK);
        return;
    }

    EngineConfig ecfg = hook_manager_.engine_config();
    std::u16string from_u16 = wide_to_u16(from);
    std::u16string to_u16 = wide_to_u16(to);

    bool updated = false;
    for (auto& rule : ecfg.auto_correct_rules) {
        if (rule.trigger == from_u16) {
            rule.replacement = to_u16;
            updated = true;
            break;
        }
    }
    if (!updated) {
        ecfg.auto_correct_rules.push_back({from_u16, to_u16});
    }
    ecfg.enable_auto_correct = true;
    hook_manager_.set_engine_config(ecfg);
    save_settings();

    SetWindowTextW(ac_edit_from_, L"");
    SetWindowTextW(ac_edit_to_, L"");
    refresh_autocorrect_list();
    SetFocus(ac_edit_from_);
}

void TrayApp::delete_selected_autocorrect() {
    if (!ac_list_) return;
    LRESULT sel_count = SendMessageW(ac_list_, LB_GETSELCOUNT, 0, 0);
    if (sel_count == LB_ERR || sel_count <= 0) return;

    std::vector<int> indices(static_cast<size_t>(sel_count));
    LRESULT got = SendMessageW(ac_list_, LB_GETSELITEMS, static_cast<WPARAM>(sel_count),
                               reinterpret_cast<LPARAM>(indices.data()));
    if (got == LB_ERR || got <= 0) return;
    indices.resize(static_cast<size_t>(got));

    EngineConfig ecfg = hook_manager_.engine_config();
    std::sort(indices.rbegin(), indices.rend());
    bool changed = false;
    for (int idx : indices) {
        if (idx >= 0 && static_cast<size_t>(idx) < ecfg.auto_correct_rules.size()) {
            ecfg.auto_correct_rules.erase(ecfg.auto_correct_rules.begin() + idx);
            changed = true;
        }
    }
    if (changed) {
        hook_manager_.set_engine_config(ecfg);
        save_settings();
        refresh_autocorrect_list();
    }
}

void TrayApp::load_sample_autocorrect_rules() {
    static const std::pair<const wchar_t*, const wchar_t*> kSamples[] = {
        {L"ko", L"không"},
        {L"dc", L"được"},
        {L"đc", L"được"},
        {L"trog", L"trong"},
        {L"nhug", L"nhưng"},
        {L"ngta", L"người ta"},
        {L"bt", L"bình thường"},
        {L"vn", L"Việt Nam"},
        {L"hn", L"Hà Nội"},
        {L"hcm", L"Hồ Chí Minh"},
    };

    EngineConfig ecfg = hook_manager_.engine_config();
    for (const auto& s : kSamples) {
        std::u16string trig = wide_to_u16(s.first);
        std::u16string rep = wide_to_u16(s.second);
        bool exists = false;
        for (const auto& r : ecfg.auto_correct_rules) {
            if (r.trigger == trig) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            ecfg.auto_correct_rules.push_back({trig, rep});
        }
    }
    ecfg.enable_auto_correct = true;
    hook_manager_.set_engine_config(ecfg);
    save_settings();
    refresh_autocorrect_list();
}

void TrayApp::close_shortcut_submenu() {
    if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
        KillTimer(tray_menu_hwnd_, kTimerTraySubMenuClose);
    }
    if (tray_submenu_hwnd_ && IsWindow(tray_submenu_hwnd_)) {
        DestroyWindow(tray_submenu_hwnd_);
    }
    tray_submenu_hwnd_ = nullptr;
    tray_submenu_hover_ = kTsmNone;
    tray_submenu_tracking_ = false;
    if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
        InvalidateRect(tray_menu_hwnd_, nullptr, FALSE);
    }
}

void TrayApp::close_tray_menu() {
    close_shortcut_submenu();
    if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
        DestroyWindow(tray_menu_hwnd_);
    }
    tray_menu_hwnd_ = nullptr;
    tray_menu_hover_ = kTmNone;
    tray_menu_tracking_ = false;
}

int TrayApp::hit_test_tray_menu(int x, int y) const {
    auto in_rect = [&](int rx, int ry, int rw, int rh) {
        return x >= scale(rx) && x < scale(rx + rw) && y >= scale(ry) && y < scale(ry + rh);
    };
    if (in_rect(8, 8, kTrayMenuWidth - 16, 32)) return kTmOpenPanel;
    if (in_rect(8, 42, kTrayMenuWidth - 16, 32)) return kTmToggleVi;
    if (in_rect(8, 86, kTrayMenuWidth - 16, 32)) return kTmShortcutMenu;
    if (in_rect(8, 130, kTrayMenuWidth - 16, 30)) return kTmStartup;
    if (in_rect(8, 162, kTrayMenuWidth - 16, 30)) return kTmCheckUpdate;
    if (in_rect(8, 204, kTrayMenuWidth - 16, 32)) return kTmExit;
    return kTmNone;
}

int TrayApp::hit_test_tray_submenu(int x, int y) const {
    auto in_rect = [&](int rx, int ry, int rw, int rh) {
        return x >= scale(rx) && x < scale(rx + rw) && y >= scale(ry) && y < scale(ry + rh);
    };
    if (in_rect(6, 6, kTraySubMenuWidth - 12, 32)) return kTsmCtrlShift;
    if (in_rect(6, 40, kTraySubMenuWidth - 12, 32)) return kTsmWinSpace;
    if (in_rect(6, 74, kTraySubMenuWidth - 12, 32)) return kTsmAltZ;
    return kTsmNone;
}

void TrayApp::show_shortcut_submenu() {
    if (!tray_menu_hwnd_ || !IsWindow(tray_menu_hwnd_)) return;
    KillTimer(tray_menu_hwnd_, kTimerTraySubMenuClose);

    if (tray_submenu_hwnd_ && IsWindow(tray_submenu_hwnd_)) {
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = TraySubMenuProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kTraySubMenuClassName;
    RegisterClassExW(&wc);

    RECT prc{};
    GetWindowRect(tray_menu_hwnd_, &prc);

    const int sw = scale(kTraySubMenuWidth);
    const int sh = scale(kTraySubMenuHeight);
    const int gap = scale(3);

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromRect(&prc, MONITOR_DEFAULTTONEAREST);
    RECT work{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (GetMonitorInfoW(mon, &mi)) {
        work = mi.rcWork;
    }

    // Ưu tiên mở sang phải; nếu sát mép phải màn hình (gần khay hệ thống) thì tự mở sang trái!
    int sx = prc.right + gap;
    if (sx + sw > work.right - scale(4)) {
        sx = prc.left - sw - gap;
    }
    if (sx < work.left + scale(4)) {
        sx = work.left + scale(4);
    }

    int sy = prc.top + scale(86) - scale(6);
    if (sy + sh > work.bottom - scale(4)) {
        sy = work.bottom - sh - scale(4);
    }
    if (sy < work.top + scale(4)) {
        sy = work.top + scale(4);
    }

    tray_submenu_hover_ = kTsmNone;
    tray_submenu_tracking_ = false;
    tray_submenu_hwnd_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        kTraySubMenuClassName, L"",
        WS_POPUP | WS_CLIPCHILDREN,
        sx, sy, sw, sh, tray_menu_hwnd_, nullptr, hInstance_, this);
    if (!tray_submenu_hwnd_) return;

    DWORD corner = kDwmwcpRound;
    DwmSetWindowAttribute(tray_submenu_hwnd_, kDwmwaWindowCornerPreference, &corner, sizeof(corner));
    COLORREF bdr = col_border_;
    DwmSetWindowAttribute(tray_submenu_hwnd_, kDwmwaBorderColor, &bdr, sizeof(bdr));

    ShowWindow(tray_submenu_hwnd_, SW_SHOWNOACTIVATE);
    UpdateWindow(tray_submenu_hwnd_);
    InvalidateRect(tray_menu_hwnd_, nullptr, FALSE);
}

void TrayApp::paint_tray_submenu(HDC target_dc) {
    RECT client{};
    GetClientRect(tray_submenu_hwnd_, &client);
    const int cw = client.right;
    const int ch = client.bottom;

    HDC hdc = CreateCompatibleDC(target_dc);
    HBITMAP bmp = CreateCompatibleBitmap(target_dc, cw, ch);
    HGDIOBJ old_bmp = SelectObject(hdc, bmp);

    const COLORREF menu_bg = dark_active_ ? RGB(30, 34, 46) : RGB(255, 255, 255);
    const COLORREF hover_bg = dark_active_ ? RGB(44, 52, 72) : RGB(238, 242, 250);
    const COLORREF active_bg = dark_active_ ? RGB(36, 50, 77) : RGB(232, 241, 255);

    HBRUSH bg_br = CreateSolidBrush(menu_bg);
    FillRect(hdc, &client, bg_br);
    DeleteObject(bg_br);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ old_font = SelectObject(hdc, font_normal_);

    auto draw_item_bg = [&](int x, int y, int w, int h, COLORREF fill) {
        RECT r{scale(x), scale(y), scale(x + w), scale(y + h)};
        HBRUSH br = CreateSolidBrush(fill);
        HPEN pen = CreatePen(PS_SOLID, 1, fill);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, r.left, r.top, r.right, r.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);
    };

    const SwitchShortcut cur_sc = hook_manager_.hook_config().shortcut;
    struct SubItem { int y; SwitchShortcut sc; int hit; const wchar_t* label; };
    const SubItem items[3] = {
        {6,  SwitchShortcut::CtrlShift, kTsmCtrlShift, L"Ctrl + Shift"},
        {40, SwitchShortcut::WinSpace,  kTsmWinSpace,  L"Win + Space"},
        {74, SwitchShortcut::AltZ,      kTsmAltZ,      L"Alt + Z"},
    };

    for (const auto& it : items) {
        const bool active = (cur_sc == it.sc);
        const bool hov = (tray_submenu_hover_ == it.hit);
        if (hov) {
            draw_item_bg(6, it.y, kTraySubMenuWidth - 12, 32, active ? active_bg : hover_bg);
        } else if (active) {
            draw_item_bg(6, it.y, kTraySubMenuWidth - 12, 32, active_bg);
        }

        if (active) {
            draw_vector_icon(hdc, UiIcon::CheckMark, scale(21), scale(it.y + 16),
                             scale(13), col_accent_, static_cast<float>(dpi_) / 96.0f);
        }

        SelectObject(hdc, active ? font_bold_ : font_normal_);
        SetTextColor(hdc, active ? col_accent_ : col_text_);
        RECT tr{scale(36), scale(it.y), cw - scale(12), scale(it.y + 32)};
        DrawTextW(hdc, it.label, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    // Viền mảnh quanh submenu
    HPEN fpen = CreatePen(PS_SOLID, 1, col_border_);
    HGDIOBJ ofp = SelectObject(hdc, fpen);
    HGDIOBJ onb = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, 0, 0, cw, ch);
    SelectObject(hdc, ofp);
    SelectObject(hdc, onb);
    DeleteObject(fpen);

    SelectObject(hdc, old_font);

    BitBlt(target_dc, 0, 0, cw, ch, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(hdc);
}

void TrayApp::paint_tray_menu(HDC target_dc) {
    RECT client{};
    GetClientRect(tray_menu_hwnd_, &client);
    const int cw = client.right;
    const int ch = client.bottom;

    // Double-buffering để rê chuột mượt tuyệt đối, không nhấp nháy
    HDC hdc = CreateCompatibleDC(target_dc);
    HBITMAP bmp = CreateCompatibleBitmap(target_dc, cw, ch);
    HGDIOBJ old_bmp = SelectObject(hdc, bmp);

    const COLORREF menu_bg = dark_active_ ? RGB(30, 34, 46) : RGB(255, 255, 255);
    const COLORREF hover_bg = dark_active_ ? RGB(44, 52, 72) : RGB(238, 242, 250);
    const COLORREF exit_hover_bg = dark_active_ ? RGB(64, 30, 38) : RGB(254, 226, 226);
    const COLORREF exit_col = dark_active_ ? RGB(248, 113, 113) : RGB(220, 38, 38);
    const COLORREF pill_bg = dark_active_ ? RGB(22, 25, 34) : RGB(241, 245, 249);

    HBRUSH bg_br = CreateSolidBrush(menu_bg);
    FillRect(hdc, &client, bg_br);
    DeleteObject(bg_br);

    SetBkMode(hdc, TRANSPARENT);

    auto draw_row_bg = [&](int x, int y, int w, int h, COLORREF fill, COLORREF border, bool has_border = false) {
        RECT r{scale(x), scale(y), scale(x + w), scale(y + h)};
        HBRUSH br = CreateSolidBrush(fill);
        HPEN pen = CreatePen(PS_SOLID, 1, has_border ? border : fill);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, r.left, r.top, r.right, r.bottom, scale(6), scale(6));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);
    };

    auto draw_divider = [&](int y) {
        HPEN pen = CreatePen(PS_SOLID, 1, col_border_);
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, scale(12), scale(y), nullptr);
        LineTo(hdc, cw - scale(12), scale(y));
        SelectObject(hdc, op);
        DeleteObject(pen);
    };

    HGDIOBJ old_font = SelectObject(hdc, font_bold_);

    // 1. Bảng điều khiển WslyTelex...
    if (tray_menu_hover_ == kTmOpenPanel) {
        draw_row_bg(8, 8, kTrayMenuWidth - 16, 32, hover_bg, hover_bg);
    }
    int logo_idx = std::clamp(selected_logo_, 0, kLogoCount - 1);
    int ico_sz = scale(18);
    if (logo_icons_small_[logo_idx]) {
        DrawIconEx(hdc, scale(16), scale(8) + (scale(32) - ico_sz) / 2,
                   logo_icons_small_[logo_idx], ico_sz, ico_sz, 0, nullptr, DI_NORMAL);
    }
    SetTextColor(hdc, col_text_);
    RECT r_open{scale(40), scale(8), cw - scale(14), scale(40)};
    DrawTextW(hdc, L"Bảng điều khiển WslyTelex...", -1, &r_open, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // 2. Chế độ Tiếng Việt (V) / Tiếng Anh (E)
    const bool vi = hook_manager_.is_vietnamese_mode();
    if (tray_menu_hover_ == kTmToggleVi) {
        draw_row_bg(8, 42, kTrayMenuWidth - 16, 32, hover_bg, hover_bg);
    }
    draw_row_bg(15, 49, 20, 18, vi ? col_accent_ : col_pill_bg_, col_border_, !vi);
    SelectObject(hdc, font_small_);
    SetTextColor(hdc, vi ? RGB(255, 255, 255) : col_text_);
    RECT r_badge{scale(15), scale(49), scale(35), scale(67)};
    DrawTextW(hdc, vi ? L"V" : L"E", -1, &r_badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, col_text_);
    RECT r_mode{scale(40), scale(42), cw - scale(32), scale(74)};
    DrawTextW(hdc, vi ? L"Chế độ Tiếng Việt" : L"Chế độ Tiếng Anh", -1, &r_mode,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (vi) {
        draw_vector_icon(hdc, UiIcon::CheckMark, cw - scale(22), scale(58),
                         scale(14), col_accent_, static_cast<float>(dpi_) / 96.0f);
    }

    draw_divider(80);

    // 3. Phím chuyển (1 dòng gọn + badge phím đang chọn + mũi tên mở tab con bên cạnh)
    const bool sc_open = (tray_submenu_hwnd_ != nullptr && IsWindow(tray_submenu_hwnd_));
    const bool sc_hov = (tray_menu_hover_ == kTmShortcutMenu) || sc_open;
    if (sc_hov) {
        draw_row_bg(8, 86, kTrayMenuWidth - 16, 32, hover_bg, hover_bg);
    }
    draw_vector_icon(hdc, UiIcon::Keyboard, scale(24), scale(102),
                     scale(15), col_accent_, static_cast<float>(dpi_) / 96.0f);

    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, col_text_);
    RECT r_sc_lbl{scale(40), scale(86), scale(134), scale(118)};
    DrawTextW(hdc, L"Phím chuyển", -1, &r_sc_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    const SwitchShortcut cur_sc = hook_manager_.hook_config().shortcut;
    const wchar_t* cur_sc_text = L"Ctrl+Shift";
    if (cur_sc == SwitchShortcut::WinSpace) cur_sc_text = L"Win+Space";
    else if (cur_sc == SwitchShortcut::AltZ) cur_sc_text = L"Alt+Z";

    SelectObject(hdc, font_small_);
    SIZE badge_sz{};
    GetTextExtentPoint32W(hdc, cur_sc_text, static_cast<int>(wcslen(cur_sc_text)), &badge_sz);
    int pill_w_px = badge_sz.cx + scale(14);
    int pill_h_px = scale(20);
    int pill_right_px = cw - scale(28);
    int pill_left_px = pill_right_px - pill_w_px;
    int pill_top_px = scale(86) + (scale(32) - pill_h_px) / 2;
    {
        HBRUSH pbr = CreateSolidBrush(sc_hov ? col_sel_bg_ : pill_bg);
        HPEN ppen = CreatePen(PS_SOLID, 1, sc_hov ? col_accent_ : col_border_);
        HGDIOBJ ob = SelectObject(hdc, pbr);
        HGDIOBJ op = SelectObject(hdc, ppen);
        RoundRect(hdc, pill_left_px, pill_top_px, pill_right_px, pill_top_px + pill_h_px, scale(5), scale(5));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pbr);
        DeleteObject(ppen);

        SetTextColor(hdc, sc_hov ? col_accent_ : col_muted_);
        RECT pr{pill_left_px, pill_top_px, pill_right_px, pill_top_px + pill_h_px};
        DrawTextW(hdc, cur_sc_text, -1, &pr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    draw_vector_icon(hdc, UiIcon::ChevronRight, cw - scale(17), scale(102),
                     scale(11), sc_hov ? col_accent_ : col_muted_, static_cast<float>(dpi_) / 96.0f);

    draw_divider(124);

    // 4. Khởi động cùng Windows
    const bool startup = is_startup_enabled();
    if (tray_menu_hover_ == kTmStartup) {
        draw_row_bg(8, 130, kTrayMenuWidth - 16, 30, hover_bg, hover_bg);
    }
    int cbox = scale(14);
    int cbx = scale(17);
    int cby = scale(130) + (scale(30) - cbox) / 2;
    {
        HBRUSH cbr = CreateSolidBrush(startup ? col_accent_ : menu_bg);
        HPEN cpen = CreatePen(PS_SOLID, 1, startup ? col_accent_ : col_muted_);
        HGDIOBJ ob = SelectObject(hdc, cbr);
        HGDIOBJ op = SelectObject(hdc, cpen);
        RoundRect(hdc, cbx, cby, cbx + cbox, cby + cbox, scale(4), scale(4));
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(cbr);
        DeleteObject(cpen);
        if (startup) {
            HPEN ck = CreatePen(PS_SOLID, std::max(2, scale(2)), RGB(255, 255, 255));
            HGDIOBJ ock = SelectObject(hdc, ck);
            MoveToEx(hdc, cbx + scale(3), cby + cbox / 2, nullptr);
            LineTo(hdc, cbx + scale(5), cby + cbox - scale(4));
            LineTo(hdc, cbx + cbox - scale(3), cby + scale(4));
            SelectObject(hdc, ock);
            DeleteObject(ck);
        }
    }
    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, col_text_);
    RECT r_st{scale(40), scale(130), cw - scale(14), scale(160)};
    DrawTextW(hdc, L"Khởi động cùng Windows", -1, &r_st, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // 5. Kiểm tra cập nhật...
    if (tray_menu_hover_ == kTmCheckUpdate) {
        draw_row_bg(8, 162, kTrayMenuWidth - 16, 30, hover_bg, hover_bg);
    }
    draw_vector_icon(hdc, UiIcon::Refresh, scale(24), scale(177),
                     scale(15), col_accent_, static_cast<float>(dpi_) / 96.0f);
    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, col_text_);
    RECT r_upd{scale(40), scale(162), cw - scale(14), scale(192)};
    DrawTextW(hdc, update_checking_.load() ? L"Đang kiểm tra cập nhật..." : L"Kiểm tra cập nhật...",
              -1, &r_upd, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    draw_divider(198);

    // 6. Kết thúc WslyTelex
    const bool exit_hov = (tray_menu_hover_ == kTmExit);
    if (exit_hov) {
        draw_row_bg(8, 204, kTrayMenuWidth - 16, 32, exit_hover_bg, exit_hover_bg);
    }
    draw_vector_icon(hdc, UiIcon::LogOut, scale(24), scale(220),
                     scale(15), exit_col, static_cast<float>(dpi_) / 96.0f);
    SelectObject(hdc, font_normal_);
    SetTextColor(hdc, exit_hov ? exit_col : col_text_);
    RECT r_ex{scale(40), scale(204), cw - scale(14), scale(236)};
    DrawTextW(hdc, L"Kết thúc WslyTelex", -1, &r_ex, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // Viền mảnh bo quanh menu
    HPEN fpen = CreatePen(PS_SOLID, 1, col_border_);
    HGDIOBJ ofp = SelectObject(hdc, fpen);
    HGDIOBJ onb = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, 0, 0, cw, ch);
    SelectObject(hdc, ofp);
    SelectObject(hdc, onb);
    DeleteObject(fpen);

    SelectObject(hdc, old_font);

    BitBlt(target_dc, 0, 0, cw, ch, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(hdc);
}

LRESULT CALLBACK TrayApp::TraySubMenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayApp* app = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<TrayApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    } else {
        app = reinterpret_cast<TrayApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (app) return app->handle_tray_submenu_message(hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TrayApp::handle_tray_submenu_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            // Không cướp focus khỏi menu cha khi click chọn phím tắt
            return MA_NOACTIVATE;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_tray_submenu(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
                KillTimer(tray_menu_hwnd_, kTimerTraySubMenuClose);
            }
            if (!tray_submenu_tracking_) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                tray_submenu_tracking_ = true;
            }
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            int hit = hit_test_tray_submenu(x, y);
            if (hit != tray_submenu_hover_) {
                tray_submenu_hover_ = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            tray_submenu_tracking_ = false;
            if (tray_submenu_hover_ != kTsmNone) {
                tray_submenu_hover_ = kTsmNone;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
                SetTimer(tray_menu_hwnd_, kTimerTraySubMenuClose, 180, nullptr);
            }
            return 0;

        case WM_LBUTTONUP: {
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            int hit = hit_test_tray_submenu(x, y);
            close_tray_menu();

            if (hit == kTsmCtrlShift) {
                PostMessageW(hwnd_, WM_COMMAND, kMenuShortcutCtrlShift, 0);
            } else if (hit == kTsmWinSpace) {
                PostMessageW(hwnd_, WM_COMMAND, kMenuShortcutWinSpace, 0);
            } else if (hit == kTsmAltZ) {
                PostMessageW(hwnd_, WM_COMMAND, kMenuShortcutAltZ, 0);
            }
            return 0;
        }

        case WM_DESTROY:
            tray_submenu_hwnd_ = nullptr;
            tray_submenu_hover_ = kTsmNone;
            tray_submenu_tracking_ = false;
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK TrayApp::TrayMenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayApp* app = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<TrayApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    } else {
        app = reinterpret_cast<TrayApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (app) return app->handle_tray_menu_message(hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TrayApp::handle_tray_menu_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_tray_menu(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!tray_menu_tracking_) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                tray_menu_tracking_ = true;
            }
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            int hit = hit_test_tray_menu(x, y);
            if (hit == kTmShortcutMenu) {
                KillTimer(hwnd, kTimerTraySubMenuClose);
                show_shortcut_submenu();
            } else if (tray_submenu_hwnd_ && IsWindow(tray_submenu_hwnd_)) {
                // Giữ độ trễ nhẹ 120ms để người dùng rê chuột chéo sang tab con mượt mà
                SetTimer(hwnd, kTimerTraySubMenuClose, 120, nullptr);
            }
            if (hit != tray_menu_hover_) {
                tray_menu_hover_ = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            tray_menu_tracking_ = false;
            if (tray_menu_hover_ != kTmNone) {
                tray_menu_hover_ = kTmNone;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (tray_submenu_hwnd_ && IsWindow(tray_submenu_hwnd_)) {
                SetTimer(hwnd, kTimerTraySubMenuClose, 180, nullptr);
            }
            return 0;

        case WM_TIMER:
            if (wParam == kTimerTraySubMenuClose) {
                KillTimer(hwnd, kTimerTraySubMenuClose);
                // Chỉ đóng tab con nếu con trỏ chuột thực sự không nằm trên tab con hay dòng Phím chuyển
                POINT pt{};
                GetCursorPos(&pt);
                bool on_sub = false;
                if (tray_submenu_hwnd_ && IsWindow(tray_submenu_hwnd_)) {
                    RECT src{};
                    GetWindowRect(tray_submenu_hwnd_, &src);
                    on_sub = PtInRect(&src, pt) != FALSE;
                }
                bool on_trigger = false;
                if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
                    POINT cpt = pt;
                    ScreenToClient(tray_menu_hwnd_, &cpt);
                    on_trigger = (hit_test_tray_menu(cpt.x, cpt.y) == kTmShortcutMenu);
                }
                if (!on_sub && !on_trigger) {
                    close_shortcut_submenu();
                }
                return 0;
            }
            break;

        case WM_LBUTTONUP: {
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            int hit = hit_test_tray_menu(x, y);
            if (hit == kTmShortcutMenu) {
                show_shortcut_submenu();
                return 0;
            }
            close_tray_menu();

            switch (hit) {
                case kTmOpenPanel:
                    PostMessageW(hwnd_, WM_COMMAND, kMenuOpenPanel, 0);
                    break;
                case kTmToggleVi:
                    PostMessageW(hwnd_, WM_COMMAND, kMenuToggleVi, 0);
                    break;
                case kTmStartup:
                    PostMessageW(hwnd_, WM_COMMAND, kMenuRunAtStartup, 0);
                    break;
                case kTmCheckUpdate:
                    PostMessageW(hwnd_, WM_COMMAND, kMenuCheckUpdate, 0);
                    break;
                case kTmExit:
                    PostMessageW(hwnd_, WM_COMMAND, kMenuExit, 0);
                    break;
                default:
                    break;
            }
            return 0;
        }

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                if (tray_submenu_hwnd_ && IsWindow(tray_submenu_hwnd_)) {
                    close_shortcut_submenu();
                } else {
                    close_tray_menu();
                }
                return 0;
            }
            break;

        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                HWND activating = reinterpret_cast<HWND>(lParam);
                if (activating != nullptr && activating == tray_submenu_hwnd_) {
                    return 0;
                }
                close_tray_menu();
                return 0;
            }
            break;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerTraySubMenuClose);
            tray_menu_hwnd_ = nullptr;
            tray_menu_hover_ = kTmNone;
            tray_menu_tracking_ = false;
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void TrayApp::show_context_menu() {
    if (tray_menu_hwnd_ && IsWindow(tray_menu_hwnd_)) {
        close_tray_menu();
        return;
    }

    // Đảm bảo màu menu luôn đồng bộ 100% với Dark/Light/Auto Theme hiện tại của app
    apply_theme();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = TrayMenuProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kTrayMenuClassName;
    RegisterClassExW(&wc);

    POINT pt{};
    GetCursorPos(&pt);

    const int mw = scale(kTrayMenuWidth);
    const int mh = scale(kTrayMenuHeight);

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    RECT work{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (GetMonitorInfoW(mon, &mi)) {
        work = mi.rcWork;
    }

    // Đặt menu gọn gàng ngay phía trên con trỏ chuột (không tràn khỏi cạnh phải hay thanh Taskbar)
    int x = pt.x - mw / 2;
    int y = pt.y - mh - scale(8);
    if (x + mw > work.right - scale(6)) x = work.right - mw - scale(6);
    if (x < work.left + scale(6)) x = work.left + scale(6);
    if (y + mh > work.bottom - scale(6)) y = work.bottom - mh - scale(6);
    if (y < work.top + scale(6)) y = work.top + scale(6);

    tray_menu_hover_ = kTmNone;
    tray_menu_tracking_ = false;
    tray_menu_hwnd_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        kTrayMenuClassName, L"",
        WS_POPUP | WS_CLIPCHILDREN,
        x, y, mw, mh, hwnd_, nullptr, hInstance_, this);
    if (!tray_menu_hwnd_) return;

    DWORD corner = kDwmwcpRound;
    DwmSetWindowAttribute(tray_menu_hwnd_, kDwmwaWindowCornerPreference, &corner, sizeof(corner));
    COLORREF bdr = col_border_;
    DwmSetWindowAttribute(tray_menu_hwnd_, kDwmwaBorderColor, &bdr, sizeof(bdr));

    ShowWindow(tray_menu_hwnd_, SW_SHOW);
    SetForegroundWindow(tray_menu_hwnd_);
    UpdateWindow(tray_menu_hwnd_);
}

LRESULT CALLBACK TrayApp::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayApp* app = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<TrayApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    } else {
        app = reinterpret_cast<TrayApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (app) return app->handle_message(hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK TrayApp::AutoCorrectProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayApp* app = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<TrayApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    } else {
        app = reinterpret_cast<TrayApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (app) return app->handle_autocorrect_message(hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK TrayApp::AutoCorrectListProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                              UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    auto* app = reinterpret_cast<TrayApp*>(dwRefData);
    if (app && msg == WM_KEYDOWN) {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (ctrl && wParam == 'A') {
            if (!app->hook_manager_.engine_config().auto_correct_rules.empty()) {
                SendMessageW(hwnd, LB_SETSEL, TRUE, -1);
            }
            return 0;
        }
        if (wParam == VK_DELETE) {
            app->delete_selected_autocorrect();
            return 0;
        }
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, AutoCorrectListProc, uIdSubclass);
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK TrayApp::UpdateDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TrayApp* app = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<TrayApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    } else {
        app = reinterpret_cast<TrayApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (app) return app->handle_update_message(hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TrayApp::handle_update_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_update_window(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, col_text_);
            SetBkColor(hdc, col_card_);
            return reinterpret_cast<LRESULT>(hbr_card_);
        }
        case WM_DRAWITEM:
            draw_owner_button(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
            return TRUE;
        case WM_CLOSE:
            if (update_downloading_.load()) return 0; // Đang tải không đóng ngang
            if (hwnd_ && IsWindow(hwnd_) && IsWindowVisible(hwnd_)) {
                if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
                SetWindowPos(hwnd_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                SetForegroundWindow(hwnd_);
                SetActiveWindow(hwnd_);
            }
            DestroyWindow(hwnd);
            return 0;
        case WM_COMMAND: {
            UINT id = LOWORD(wParam);
            if (id == kUpdBtnInstall || id == IDOK) {
                start_update_download();
                return 0;
            } else if (id == kUpdBtnLater || id == IDCANCEL) {
                if (!update_downloading_.load()) {
                    SendMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                return 0;
            } else if (id == kUpdBtnSkip) {
                if (!update_downloading_.load()) {
                    skipped_update_version_ = pending_update_.latest_version;
                    save_settings();
                    SendMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                return 0;
            }
            break;
        }
        case WM_DESTROY:
            upd_hwnd_ = nullptr;
            upd_edit_notes_ = nullptr;
            upd_btn_skip_ = nullptr;
            upd_btn_later_ = nullptr;
            upd_btn_install_ = nullptr;
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TrayApp::handle_autocorrect_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_autocorrect_window(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, col_text_);
            SetBkColor(hdc, col_input_);
            return reinterpret_cast<LRESULT>(hbr_input_);
        }

        case WM_CTLCOLORLISTBOX: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, col_card_);
            return reinterpret_cast<LRESULT>(hbr_card_);
        }

        case WM_DRAWITEM: {
            const auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
            if (dis && dis->CtlID == kAcListBox) {
                draw_autocorrect_item(dis);
                return TRUE;
            }
            draw_owner_button(dis);
            return TRUE;
        }

        case WM_COMMAND: {
            UINT id = LOWORD(wParam);
            UINT code = HIWORD(wParam);
            if (id == kAcListBox && code == LBN_SELCHANGE) {
                LRESULT sel_count = SendMessageW(ac_list_, LB_GETSELCOUNT, 0, 0);
                const auto& rules = hook_manager_.engine_config().auto_correct_rules;
                if (sel_count == 1) {
                    int sel_idx = -1;
                    if (SendMessageW(ac_list_, LB_GETSELITEMS, 1, reinterpret_cast<LPARAM>(&sel_idx)) == 1 &&
                        sel_idx >= 0 && static_cast<size_t>(sel_idx) < rules.size()) {
                        SetWindowTextW(ac_edit_from_, u16_to_wide(rules[sel_idx].trigger).c_str());
                        SetWindowTextW(ac_edit_to_, u16_to_wide(rules[sel_idx].replacement).c_str());
                    }
                }
                return 0;
            }
            if (id == kAcBtnAdd || id == IDOK) {
                add_or_update_autocorrect_from_inputs();
                return 0;
            } else if (id == kAcBtnDelete) {
                delete_selected_autocorrect();
                return 0;
            } else if (id == kAcBtnSamples) {
                load_sample_autocorrect_rules();
                return 0;
            } else if (id == kAcBtnClose || id == IDCANCEL) {
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        }

        case WM_CLOSE:
            // Kích hoạt và đưa cửa sổ chính lên trước TRƯỚC khi hủy cửa sổ con
            // để tránh lỗi Win32 đẩy cửa sổ cha xuống sau các app khác sau khi Alt+Tab.
            if (hwnd_ && IsWindow(hwnd_) && IsWindowVisible(hwnd_)) {
                if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
                SetWindowPos(hwnd_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                SetForegroundWindow(hwnd_);
                SetActiveWindow(hwnd_);
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            ac_hwnd_ = nullptr;
            ac_list_ = nullptr;
            ac_edit_from_ = nullptr;
            ac_edit_to_ = nullptr;
            ac_btn_add_ = nullptr;
            ac_btn_delete_ = nullptr;
            ac_btn_samples_ = nullptr;
            ac_btn_close_ = nullptr;
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TrayApp::handle_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == taskbar_created_msg_ && taskbar_created_msg_ != 0) {
        add_tray_icon();
        return 0;
    }

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_main_window(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DRAWITEM: {
            draw_owner_button(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
            return TRUE;
        }

        case kWmShowMainWindow:
            show_main_window();
            return 0;

        case kWmTrayIcon: {
            UINT event = LOWORD(lParam);
            if (event == WM_LBUTTONUP) {
                hook_manager_.toggle_vietnamese_mode();
            } else if (event == WM_LBUTTONDBLCLK) {
                hook_manager_.toggle_vietnamese_mode();
                show_main_window();
            } else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
                show_context_menu();
            }
            return 0;
        }

        case kWmUpdateIcon:
            update_tray_icon();
            return 0;

        case kWmUpdateCheckDone: {
            bool manual = (wParam != 0);
            std::unique_ptr<UpdateInfo> info(reinterpret_cast<UpdateInfo*>(lParam));
            sync_ui_from_state();
            if (!info) return 0;

            if (!info->ok) {
                if (manual) {
                    MessageBoxW(hwnd_, info->error_message.c_str(),
                                L"Kiểm tra cập nhật — WslyTelex", MB_ICONWARNING | MB_OK);
                }
                return 0;
            }

            if (info->has_update) {
                // Nếu auto check và người dùng đã chọn "Bỏ qua bản này" -> không làm phiền
                if (!manual && !skipped_update_version_.empty() &&
                    compare_versions(info->latest_version, skipped_update_version_) == 0) {
                    return 0;
                }
                open_update_dialog(*info);
            } else if (manual) {
                std::wstring msg_txt = L"Bạn đang sử dụng phiên bản mới nhất (v" + info->current_version + L").";
                if (!info->latest_version.empty()) {
                    msg_txt += L"\nBản phát hành mới nhất trên GitHub: v" + info->latest_version;
                }
                MessageBoxW(hwnd_, msg_txt.c_str(),
                            L"Kiểm tra cập nhật — WslyTelex", MB_ICONINFORMATION | MB_OK);
            }
            return 0;
        }

        case kWmUpdateProgress: {
            update_progress_ = static_cast<int>(wParam);
            update_status_text_ = L"Đang tải bản cập nhật v" + pending_update_.latest_version +
                                  L"... " + std::to_wstring(update_progress_) + L"%";
            if (upd_hwnd_ && IsWindow(upd_hwnd_)) {
                RECT rc{scale(14), scale(236), scale(kUpdWidth - 14), scale(272)};
                InvalidateRect(upd_hwnd_, &rc, FALSE);
            }
            return 0;
        }

        case kWmUpdateDownloadDone: {
            bool ok = (wParam != 0);
            std::unique_ptr<std::wstring> err(reinterpret_cast<std::wstring*>(lParam));
            if (ok) {
                // Thoát ứng dụng để trình cập nhật nền thay thế file .exe mới và tự mở lại!
                if (upd_hwnd_) DestroyWindow(upd_hwnd_);
                DestroyWindow(hwnd_);
            } else {
                update_progress_ = -1;
                if (upd_btn_skip_) EnableWindow(upd_btn_skip_, TRUE);
                if (upd_btn_later_) EnableWindow(upd_btn_later_, TRUE);
                if (upd_btn_install_) EnableWindow(upd_btn_install_, TRUE);
                if (upd_hwnd_) InvalidateRect(upd_hwnd_, nullptr, TRUE);
                MessageBoxW(upd_hwnd_ ? upd_hwnd_ : hwnd_,
                            err ? err->c_str() : L"Không thể tải bản cập nhật.",
                            L"Lỗi cập nhật — WslyTelex", MB_ICONERROR | MB_OK);
            }
            return 0;
        }

        case WM_TIMER:
            if (wParam == kTimerResourceStats) {
                update_resource_stats();
            } else if (wParam == kTimerAutoCheckUpdate) {
                KillTimer(hwnd, kTimerAutoCheckUpdate);
                if (auto_check_updates_) {
                    start_update_check(false);
                }
            }
            return 0;

        case WM_SETTINGCHANGE:
            if (icon_style_ == TrayIconStyle::WindowsText || icon_style_ == TrayIconStyle::CustomImage) {
                create_tray_icons();
                update_tray_icon();
            }
            if (app_theme_ == AppTheme::System) {
                apply_theme();
            }
            return 0;

        case WM_CLOSE:
            hide_main_window();
            return 0;

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE) {
                hide_main_window();
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);

        case WM_COMMAND: {
            UINT id = LOWORD(wParam);
            EngineConfig ecfg = hook_manager_.engine_config();
            HookConfig hcfg = hook_manager_.hook_config();
            bool save = true;

            switch (id) {
                case kMenuOpenPanel:
                    show_main_window();
                    save = false;
                    break;
                case kMenuToggleVi:
                case kCtrlToggleMode:
                    hook_manager_.toggle_vietnamese_mode();
                    save = false;
                    break;
                case kCtrlPassiveBadge:
                case kMenuKeepBuffer:
                case kCtrlChkKeepBuffer:
                    ecfg.keep_buffer_on_switch = !ecfg.keep_buffer_on_switch;
                    hook_manager_.set_engine_config(ecfg);
                    break;
                case kMenuShortcutCtrlShift:
                case kCtrlRadCtrlShift:
                    hcfg.shortcut = SwitchShortcut::CtrlShift;
                    hook_manager_.set_hook_config(hcfg);
                    break;
                case kMenuShortcutWinSpace:
                case kCtrlRadWinSpace:
                    hcfg.shortcut = SwitchShortcut::WinSpace;
                    hook_manager_.set_hook_config(hcfg);
                    break;
                case kMenuShortcutAltZ:
                case kCtrlRadAltZ:
                    hcfg.shortcut = SwitchShortcut::AltZ;
                    hook_manager_.set_hook_config(hcfg);
                    break;
                case kMenuToneClassic:
                case kCtrlRadToneClassic:
                    ecfg.tone_style = TonePlacementStyle::Classic;
                    hook_manager_.set_engine_config(ecfg);
                    break;
                case kMenuToneModern:
                case kCtrlRadToneModern:
                    ecfg.tone_style = TonePlacementStyle::Modern;
                    hook_manager_.set_engine_config(ecfg);
                    break;
                case kCtrlBtnExpandToggle:
                    expanded_ = !expanded_;
                    update_layout_for_expand_state();
                    save = false; // Luôn mở lại ở dạng thu gọn mặc định kiểu UniKey
                    break;
                case kMenuAllowW:
                case kCtrlChkAllowW:
                    ecfg.allow_w_as_u_horn = !ecfg.allow_w_as_u_horn;
                    hook_manager_.set_engine_config(ecfg);
                    break;
                case kMenuAutoRestoreEn:
                case kCtrlChkAutoRestore:
                    ecfg.auto_restore_english = !ecfg.auto_restore_english;
                    hook_manager_.set_engine_config(ecfg);
                    break;
                case kMenuFixBrowserUrl:
                case kCtrlChkFixUrl:
                    hcfg.fix_browser_url_autocomplete = !hcfg.fix_browser_url_autocomplete;
                    hook_manager_.set_hook_config(hcfg);
                    break;
                case kCtrlChkElectronSafe:
                    hcfg.electron_safe_send = !hcfg.electron_safe_send;
                    hook_manager_.set_hook_config(hcfg);
                    break;
                case kMenuAutoCorrect:
                case kCtrlChkAutoCorrect:
                    ecfg.enable_auto_correct = !ecfg.enable_auto_correct;
                    hook_manager_.set_engine_config(ecfg);
                    break;
                case kMenuManageAutoCorrect:
                case kCtrlBtnManageAc:
                    show_main_window();
                    open_autocorrect_window();
                    save = false;
                    break;
                case kCtrlBtnAbout:
                    show_about_dialog();
                    save = false;
                    break;
                case kMenuCheckUpdate:
                case kCtrlBtnCheckUpdate:
                    start_update_check(true);
                    save = false;
                    break;
                case kCtrlChkAutoUpdate:
                    auto_check_updates_ = !auto_check_updates_;
                    break;
                case kMenuRunAtStartup:
                case kCtrlChkStartup:
                    set_startup_enabled(!is_startup_enabled());
                    save = false;
                    break;
                case kCtrlChkStartMinimized:
                    start_minimized_ = !start_minimized_;
                    break;
                case kCtrlChkStartVi:
                    default_start_vi_ = !default_start_vi_;
                    break;
                case kMenuIconWindows:
                case kCtrlRadTrayText:
                    icon_style_ = TrayIconStyle::WindowsText;
                    create_tray_icons();
                    update_tray_icon();
                    break;
                case kMenuIconBadge:
                case kCtrlRadTrayBadge:
                    icon_style_ = TrayIconStyle::ColorBadge;
                    create_tray_icons();
                    update_tray_icon();
                    break;
                case kMenuIconCustom:
                case kCtrlRadTrayCustom:
                    icon_style_ = TrayIconStyle::CustomImage;
                    create_tray_icons();
                    update_tray_icon();
                    break;
                case kCtrlBtnPickViImg:
                    pick_custom_tray_image(true);
                    save = false;
                    break;
                case kCtrlBtnPickEnImg:
                    pick_custom_tray_image(false);
                    save = false;
                    break;
                case kCtrlBtnClearCustomImg:
                    clear_custom_tray_images();
                    save = false;
                    break;
                case kMenuThemeSystem:
                case kCtrlRadThemeSystem:
                    app_theme_ = AppTheme::System;
                    apply_theme();
                    break;
                case kMenuThemeLight:
                case kCtrlRadThemeLight:
                    app_theme_ = AppTheme::Light;
                    apply_theme();
                    break;
                case kMenuThemeDark:
                case kCtrlRadThemeDark:
                    app_theme_ = AppTheme::Dark;
                    apply_theme();
                    break;
                case kMenuLogo0:
                case kCtrlBtnLogo0:
                    selected_logo_ = 0;
                    update_window_logo_icons();
                    break;
                case kMenuLogo1:
                case kCtrlBtnLogo1:
                    selected_logo_ = 1;
                    update_window_logo_icons();
                    break;
                case kMenuLogo2:
                case kCtrlBtnLogo2:
                    selected_logo_ = 2;
                    update_window_logo_icons();
                    break;
                case kMenuLogo3:
                case kCtrlBtnLogo3:
                    selected_logo_ = 3;
                    update_window_logo_icons();
                    break;
                case kCtrlBtnDefaults:
                    reset_to_defaults();
                    save = false;
                    break;
                case kCtrlBtnCloseHide:
                case IDCANCEL:
                    hide_main_window();
                    save = false;
                    break;
                case kMenuExit:
                case kCtrlBtnExitApp:
                    save = false;
                    DestroyWindow(hwnd);
                    break;
                default:
                    save = false;
                    break;
            }
            if (save) {
                save_settings();
            }
            sync_ui_from_state();
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, kTimerResourceStats);
            KillTimer(hwnd, kTimerAutoCheckUpdate);
            close_tray_menu();
            if (upd_hwnd_) DestroyWindow(upd_hwnd_);
            hook_manager_.uninstall();
            remove_tray_icon();
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

int TrayApp::run(HINSTANCE hInstance, bool start_minimized_arg) {
    hInstance_ = hInstance;
    taskbar_created_msg_ = RegisterWindowMessageW(L"TaskbarCreated");

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    Gdiplus::GdiplusStartupInput gdip_in{};
    Gdiplus::GdiplusStartup(&gdiplus_token_, &gdip_in, nullptr);

    HDC screen_dc = GetDC(nullptr);
    dpi_ = GetDeviceCaps(screen_dc, LOGPIXELSX);
    if (dpi_ <= 0) dpi_ = 96;
    ReleaseDC(nullptr, screen_dc);

    font_normal_ = CreateFontW(-scale(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    font_bold_ = CreateFontW(-scale(12), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    font_small_ = CreateFontW(-scale(11), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kMainWindowClassName;
    if (!RegisterClassExW(&wc)) {
        return 1;
    }

    load_settings();

    // Native Windows 11 Title Bar để ăn 100% màu thanh tiêu đề theo Windows theme!
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT wr_compact{0, 0, scale(kClientWidth), scale(kClientHeightCompact)};
    AdjustWindowRectEx(&wr_compact, style, FALSE, 0);
    int win_w = wr_compact.right - wr_compact.left;
    int win_h = wr_compact.bottom - wr_compact.top;

    // Tính vị trí căn giữa màn hình (theo Work Area trừ thanh Taskbar) dựa trên kích thước MỞ RỘNG,
    // để bản thu gọn nằm lùi lên trên và khi bấm "Mở rộng" thì cả cửa sổ nằm chính giữa cả ngang lẫn dọc!
    RECT wr_expanded{0, 0, scale(kClientWidth), scale(kClientHeightExpanded)};
    AdjustWindowRectEx(&wr_expanded, style, FALSE, 0);
    int exp_w = wr_expanded.right - wr_expanded.left;
    int exp_h = wr_expanded.bottom - wr_expanded.top;

    RECT work{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    int pos_x = work.left + ((work.right - work.left) - exp_w) / 2;
    int pos_y = work.top + ((work.bottom - work.top) - exp_h) / 2;

    hwnd_ = CreateWindowExW(
        0, kMainWindowClassName, L"WslyTelex — Bảng điều khiển",
        style, pos_x, pos_y, win_w, win_h, nullptr, nullptr, hInstance_, this);
    if (!hwnd_) {
        return 1;
    }

    load_app_logos();
    create_tray_icons();
    create_main_controls();
    update_layout_for_expand_state();
    apply_theme();
    add_tray_icon();
    update_tray_icon();

    bool ok = hook_manager_.install([this](bool) {
        PostMessageW(hwnd_, kWmUpdateIcon, 0, 0);
    });
    if (!ok) {
        MessageBoxW(nullptr, L"Không thể khởi tạo Keyboard Hook cho WslyTelex.",
                    L"WslyTelex", MB_ICONERROR | MB_OK);
        DestroyWindow(hwnd_);
        return 1;
    }

    if (!start_minimized_arg && !start_minimized_) {
        show_main_window();
    }

    // Tự động kiểm tra cập nhật trên GitHub sau 3 giây (chạy nền, không ảnh hưởng khởi động)
    if (auto_check_updates_) {
        SetTimer(hwnd_, kTimerAutoCheckUpdate, 3000, nullptr);
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (upd_hwnd_ && IsDialogMessageW(upd_hwnd_, &msg)) {
            continue;
        }
        if (ac_hwnd_ && IsDialogMessageW(ac_hwnd_, &msg)) {
            continue;
        }
        if (IsWindowVisible(hwnd_) && IsDialogMessageW(hwnd_, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

} // namespace wsly
