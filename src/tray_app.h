#pragma once

#include "hook_manager.h"
#include "updater.h"

#include <array>
#include <atomic>
#include <shellapi.h>
#include <string>
#include <vector>
#include <windows.h>

namespace wsly {

constexpr UINT kWmShowMainWindow = WM_APP + 10;
inline constexpr const wchar_t* kMainWindowClassName = L"WslyTelexMainWindowClass";

constexpr UINT kResLogoBase = 101; // 101..104 trong resource.rc
constexpr int kLogoCount = 4;

enum class TrayIconStyle {
    WindowsText = 0, // V / E nền trong suốt kiểu Windows
    ColorBadge = 1,  // V / E nền đỏ/xanh kiểu UniKey
    CustomImage = 2, // 2 ảnh tùy chỉnh bo góc cho Tiếng Việt & Tiếng Anh
};

enum class AppTheme {
    System = 0, // Auto theo Windows
    Light = 1,
    Dark = 2,
};

class TrayApp {
public:
    TrayApp();
    ~TrayApp();

    int run(HINSTANCE hInstance, bool start_minimized_arg);

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK AutoCorrectProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK UpdateDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK TrayMenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK TraySubMenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK AutoCorrectListProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                                UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handle_autocorrect_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handle_update_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handle_tray_menu_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handle_tray_submenu_message(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void create_main_controls();
    void update_layout_for_expand_state();
    void sync_ui_from_state();
    void update_resource_stats();
    void show_main_window();
    void hide_main_window();
    void reset_to_defaults();
    void show_about_dialog();

    void apply_theme();
    bool is_dark_theme_active() const;
    void destroy_theme_brushes();
    void apply_window_theme(HWND target, bool dark);
    void update_window_logo_icons();

    void paint_main_window(HDC hdc);
    void paint_autocorrect_window(HDC hdc);
    void paint_update_window(HDC hdc);
    void paint_tray_menu(HDC hdc);
    void paint_tray_submenu(HDC hdc);
    int hit_test_tray_menu(int x, int y) const;
    int hit_test_tray_submenu(int x, int y) const;
    void show_shortcut_submenu();
    void close_shortcut_submenu();
    void close_tray_menu();
    void draw_owner_button(const DRAWITEMSTRUCT* dis);
    void draw_autocorrect_item(const DRAWITEMSTRUCT* dis);
    void draw_custom_check(HDC hdc, const RECT& rc, const wchar_t* text, bool checked, bool pressed);
    void draw_custom_radio(HDC hdc, const RECT& rc, const wchar_t* text, bool checked, bool pressed);

    void open_autocorrect_window();
    void refresh_autocorrect_list();
    void add_or_update_autocorrect_from_inputs();
    void delete_selected_autocorrect();
    void load_sample_autocorrect_rules();

    void start_update_check(bool manual);
    void open_update_dialog(const UpdateInfo& info);
    void start_update_download();

    void load_app_logos();
    void destroy_app_logos();
    void create_tray_icons();
    void destroy_tray_icons();
    void add_tray_icon();
    void update_tray_icon();
    void remove_tray_icon();
    void show_context_menu();
    void pick_custom_tray_image(bool for_vietnamese);
    void clear_custom_tray_images();

    void ensure_utf16_ini(const std::wstring& ini_path) const;
    void load_settings();
    void save_settings();
    std::wstring get_ini_path() const;

    bool is_startup_enabled() const;
    void set_startup_enabled(bool enabled);

    int scale(int px) const;
    static bool is_system_light_theme();
    static bool is_apps_light_theme();
    static HICON create_text_tray_icon(const wchar_t* text, COLORREF text_color, int icon_size);
    static HICON create_badge_icon(wchar_t letter, COLORREF bg_color);
    static HICON create_image_tray_icon(const std::wstring& image_path, int icon_size);

    HINSTANCE hInstance_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND ac_hwnd_ = nullptr;
    HWND upd_hwnd_ = nullptr;
    HWND tray_menu_hwnd_ = nullptr;
    HWND tray_submenu_hwnd_ = nullptr;
    int tray_menu_hover_ = -1;
    int tray_submenu_hover_ = -1;
    bool tray_menu_tracking_ = false;
    bool tray_submenu_tracking_ = false;
    UINT taskbar_created_msg_ = 0;

    int dpi_ = 96;
    HFONT font_normal_ = nullptr;
    HFONT font_bold_ = nullptr;
    HFONT font_small_ = nullptr;

    // Theme palette (Light & Obsidian Dark)
    bool dark_active_ = false;
    COLORREF col_bg_ = RGB(245, 247, 251);
    COLORREF col_card_ = RGB(255, 255, 255);
    COLORREF col_input_ = RGB(255, 255, 255);
    COLORREF col_header_bg_ = RGB(238, 242, 249);
    COLORREF col_pill_bg_ = RGB(236, 240, 248);
    COLORREF col_sel_bg_ = RGB(232, 241, 255);
    COLORREF col_text_ = RGB(30, 41, 59);
    COLORREF col_muted_ = RGB(100, 116, 139);
    COLORREF col_border_ = RGB(214, 222, 234);
    COLORREF col_accent_ = RGB(29, 78, 216);
    COLORREF col_btn_bg_ = RGB(255, 255, 255);
    COLORREF col_btn_hover_ = RGB(238, 242, 250);
    HBRUSH hbr_bg_ = nullptr;
    HBRUSH hbr_card_ = nullptr;
    HBRUSH hbr_input_ = nullptr;

    // Row 1 controls (always visible)
    HWND btn_toggle_mode_ = nullptr;
    HWND btn_passive_badge_ = nullptr;
    HWND rad_ctrl_shift_ = nullptr;
    HWND rad_win_space_ = nullptr;
    HWND rad_alt_z_ = nullptr;
    HWND rad_tone_classic_ = nullptr;
    HWND rad_tone_modern_ = nullptr;
    HWND btn_close_hide_ = nullptr;
    HWND btn_exit_app_ = nullptr;
    HWND btn_expand_toggle_ = nullptr;

    // Row 2 & 3 controls (collapsible, default collapsed)
    HWND chk_startup_ = nullptr;
    HWND chk_start_minimized_ = nullptr;
    HWND chk_start_vi_ = nullptr;
    HWND chk_keep_buffer_ = nullptr;
    HWND chk_auto_update_ = nullptr;

    HWND chk_auto_restore_ = nullptr;
    HWND chk_allow_w_ = nullptr;
    HWND chk_fix_url_ = nullptr;
    HWND chk_electron_safe_ = nullptr;
    HWND chk_auto_correct_ = nullptr;

    HWND rad_theme_light_ = nullptr;
    HWND rad_theme_dark_ = nullptr;
    HWND rad_theme_system_ = nullptr;
    std::array<HWND, kLogoCount> btn_logos_{};

    HWND rad_tray_text_ = nullptr;
    HWND rad_tray_badge_ = nullptr;
    HWND rad_tray_custom_ = nullptr;
    HWND btn_pick_vi_img_ = nullptr;
    HWND btn_pick_en_img_ = nullptr;
    HWND btn_clear_custom_img_ = nullptr;
    std::vector<HWND> expanded_controls_;

    // Footer controls
    HWND btn_manage_ac_ = nullptr;
    HWND btn_check_update_ = nullptr;
    HWND btn_about_ = nullptr;
    HWND btn_defaults_ = nullptr;

    // Update dialog controls & state
    HWND upd_edit_notes_ = nullptr;
    HWND upd_btn_skip_ = nullptr;
    HWND upd_btn_later_ = nullptr;
    HWND upd_btn_install_ = nullptr;
    UpdateInfo pending_update_{};
    std::atomic<bool> update_checking_{false};
    std::atomic<bool> update_downloading_{false};
    int update_progress_ = -1;
    std::wstring update_status_text_;

    // Auto-correct modal controls (100% custom Dark/Light themed)
    HWND ac_list_ = nullptr; // Owner-draw LISTBOX (không lỗi header trắng!)
    HWND ac_edit_from_ = nullptr;
    HWND ac_edit_to_ = nullptr;
    HWND ac_btn_add_ = nullptr;
    HWND ac_btn_delete_ = nullptr;
    HWND ac_btn_samples_ = nullptr;
    HWND ac_btn_close_ = nullptr;

    // App state & settings (mặc định mở ở dạng thu gọn kiểu UniKey)
    bool expanded_ = false;
    bool start_minimized_ = false;
    bool default_start_vi_ = true;
    bool auto_check_updates_ = true;
    std::wstring skipped_update_version_;
    TrayIconStyle icon_style_ = TrayIconStyle::WindowsText;
    AppTheme app_theme_ = AppTheme::System;
    int selected_logo_ = 0; // 0..3 (mặc định 0 = Rainbow)
    std::wstring custom_tray_vi_path_;
    std::wstring custom_tray_en_path_;

    // GDI+ token cho đọc ảnh PNG/JPG/BMP/ICO
    ULONG_PTR gdiplus_token_ = 0;

    // Icons
    NOTIFYICONDATAW nid_{};
    bool tray_added_ = false;
    HICON icon_vi_ = nullptr;
    HICON icon_en_ = nullptr;
    HICON preview_custom_vi_ = nullptr;
    HICON preview_custom_en_ = nullptr;
    std::array<HICON, kLogoCount> logo_icons_small_{};
    std::array<HICON, kLogoCount> logo_icons_large_{};

    // Thống kê % CPU và RAM của chính WslyTelex.exe (chỉ chạy timer khi cửa sổ đang mở)
    uint64_t prev_proc_time_ = 0;
    uint64_t prev_sys_time_ = 0;
    double cpu_percent_ = 0.0;
    double ram_mb_ = 0.0;
    std::wstring stats_text_ = L"CPU 0.0%  •  RAM 0.0 MB";

    HookManager hook_manager_;
};

} // namespace wsly
