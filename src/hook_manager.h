#pragma once

#include "telex_engine.h"

#include <atomic>
#include <functional>
#include <windows.h>

namespace wsly {

enum class SwitchShortcut {
    CtrlShift = 0,
    WinSpace = 1,
    AltZ = 2,
};

struct HookConfig {
    SwitchShortcut shortcut = SwitchShortcut::CtrlShift;
    bool fix_browser_url_autocomplete = true;
    bool electron_safe_send = false;
};

class HookManager {
public:
    using ModeChangedCallback = std::function<void(bool vietnamese_enabled)>;

    HookManager();
    ~HookManager();

    bool install(ModeChangedCallback on_mode_changed);
    void uninstall();

    void set_engine_config(const EngineConfig& cfg);
    const EngineConfig& engine_config() const { return engine_.config(); }

    void set_hook_config(const HookConfig& cfg) { hook_config_ = cfg; }
    const HookConfig& hook_config() const { return hook_config_; }

    void set_vietnamese_mode(bool enabled, bool notify = true);
    bool is_vietnamese_mode() const { return engine_.is_vietnamese_mode(); }
    void toggle_vietnamese_mode();

    void reset_buffer() { engine_.reset(); }

private:
    static HookManager* instance_;

    static LRESULT CALLBACK KeyboardProc(int nCode, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam);
    static void CALLBACK WinEventProc(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd,
                                      LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime);

    LRESULT handle_keyboard(WPARAM wParam, const KBDLLHOOKSTRUCT* kb);
    void handle_foreground_changed(HWND hwnd);
    void handle_focus_changed(HWND hwnd, LONG idObject, LONG idChild);
    void sync_foreground_window();

    void send_replacement(size_t backspaces, const std::u16string& text,
                          bool clear_browser_selection, WORD trailing_vk = 0, bool trailing_shift = false);
    void send_win_suppress_key();

    static bool is_browser_process(HWND hwnd);
    static bool is_address_bar_accessible(HWND hwnd, LONG idObject, LONG idChild);

    HHOOK kb_hook_ = nullptr;
    HHOOK mouse_hook_ = nullptr;
    HWINEVENTHOOK fg_event_hook_ = nullptr;
    HWINEVENTHOOK focus_event_hook_ = nullptr;

    TelexEngine engine_;
    HookConfig hook_config_{};
    ModeChangedCallback on_mode_changed_;

    // Trạng thái phím tắt chuyển VI/EN
    bool ctrl_shift_armed_ = false;
    bool swallowed_win_space_ = false;
    bool swallowed_alt_z_ = false;

    // Cache trạng thái cửa sổ trình duyệt & thanh địa chỉ (cập nhật ngoài keyboard hook)
    std::atomic<HWND> last_fg_hwnd_{nullptr};
    std::atomic<bool> is_browser_window_{false};
    std::atomic<bool> in_browser_address_bar_{false};
};

} // namespace wsly
