#include "hook_manager.h"

#include <algorithm>
#include <cwctype>
#include <oleacc.h>
#include <string>
#include <vector>

namespace wsly {

namespace {

// Tag riêng gắn vào dwExtraInfo của SendInput để nhận diện phím do chính WslyTelex gửi ra.
constexpr ULONG_PTR kWslyInjectedTag = 0x57534C59; // "WSLY"

bool is_key_down_async(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool is_ctrl_key(DWORD vk) {
    return vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_CONTROL;
}

bool is_shift_key(DWORD vk) {
    return vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_SHIFT;
}

bool is_alt_key(DWORD vk) {
    return vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU;
}

bool is_win_key(DWORD vk) {
    return vk == VK_LWIN || vk == VK_RWIN;
}

bool is_modifier_key(DWORD vk) {
    return is_ctrl_key(vk) || is_shift_key(vk) || is_alt_key(vk) || is_win_key(vk);
}

std::wstring to_lower_wide(const std::wstring& s) {
    std::wstring out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return out;
}

bool contains_ci(const std::wstring& haystack_lower, const wchar_t* needle_lower) {
    return haystack_lower.find(needle_lower) != std::wstring::npos;
}

void push_vk(std::vector<INPUT>& inputs, WORD vk, bool key_up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = key_up ? KEYEVENTF_KEYUP : 0;
    in.ki.dwExtraInfo = kWslyInjectedTag;
    inputs.push_back(in);
}

void push_unicode_char(std::vector<INPUT>& inputs, char16_t ch) {
    INPUT down{};
    down.type = INPUT_KEYBOARD;
    down.ki.wVk = 0;
    down.ki.wScan = static_cast<WORD>(ch);
    down.ki.dwFlags = KEYEVENTF_UNICODE;
    down.ki.dwExtraInfo = kWslyInjectedTag;
    inputs.push_back(down);

    INPUT up = down;
    up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
    inputs.push_back(up);
}

} // namespace

HookManager* HookManager::instance_ = nullptr;

HookManager::HookManager() = default;

HookManager::~HookManager() {
    uninstall();
}

bool HookManager::install(ModeChangedCallback on_mode_changed) {
    if (kb_hook_ != nullptr) return true;

    instance_ = this;
    on_mode_changed_ = std::move(on_mode_changed);

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    kb_hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardProc, hInst, 0);
    if (!kb_hook_) {
        instance_ = nullptr;
        return false;
    }

    mouse_hook_ = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, hInst, 0);

    fg_event_hook_ = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
        nullptr, WinEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    focus_event_hook_ = SetWinEventHook(
        EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS,
        nullptr, WinEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    // Khởi tạo trạng thái cửa sổ hiện tại
    handle_foreground_changed(GetForegroundWindow());
    return true;
}

void HookManager::uninstall() {
    if (focus_event_hook_) {
        UnhookWinEvent(focus_event_hook_);
        focus_event_hook_ = nullptr;
    }
    if (fg_event_hook_) {
        UnhookWinEvent(fg_event_hook_);
        fg_event_hook_ = nullptr;
    }
    if (mouse_hook_) {
        UnhookWindowsHookEx(mouse_hook_);
        mouse_hook_ = nullptr;
    }
    if (kb_hook_) {
        UnhookWindowsHookEx(kb_hook_);
        kb_hook_ = nullptr;
    }
    if (instance_ == this) {
        instance_ = nullptr;
    }
}

void HookManager::set_engine_config(const EngineConfig& cfg) {
    engine_.set_config(cfg);
}

void HookManager::set_vietnamese_mode(bool enabled, bool notify) {
    bool changed = (engine_.is_vietnamese_mode() != enabled);
    engine_.set_vietnamese_mode(enabled);
    if (changed && notify && on_mode_changed_) {
        on_mode_changed_(enabled);
    }
}

void HookManager::toggle_vietnamese_mode() {
    set_vietnamese_mode(!engine_.is_vietnamese_mode(), true);
}

LRESULT CALLBACK HookManager::KeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && instance_ != nullptr) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        if (kb != nullptr) {
            return instance_->handle_keyboard(wParam, kb);
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

LRESULT CALLBACK HookManager::MouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && instance_ != nullptr) {
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN) {
            instance_->ctrl_shift_armed_ = false;
            instance_->engine_.reset();
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

void CALLBACK HookManager::WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd,
                                        LONG idObject, LONG idChild, DWORD, DWORD) {
    if (!instance_) return;
    if (event == EVENT_SYSTEM_FOREGROUND) {
        instance_->handle_foreground_changed(hwnd);
    } else if (event == EVENT_OBJECT_FOCUS) {
        instance_->handle_focus_changed(hwnd, idObject, idChild);
    }
}

void HookManager::handle_foreground_changed(HWND hwnd) {
    engine_.reset();
    ctrl_shift_armed_ = false;
    last_fg_hwnd_.store(hwnd, std::memory_order_relaxed);
    bool browser = is_browser_process(hwnd);
    is_browser_window_.store(browser, std::memory_order_relaxed);
    in_browser_address_bar_.store(false, std::memory_order_relaxed);
}

void HookManager::sync_foreground_window() {
    HWND fg = GetForegroundWindow();
    if (fg != last_fg_hwnd_.load(std::memory_order_relaxed)) {
        last_fg_hwnd_.store(fg, std::memory_order_relaxed);
        bool browser = is_browser_process(fg);
        is_browser_window_.store(browser, std::memory_order_relaxed);
        if (!browser) {
            in_browser_address_bar_.store(false, std::memory_order_relaxed);
        }
    }
}

void HookManager::handle_focus_changed(HWND hwnd, LONG idObject, LONG idChild) {
    // Chỉ kiểm tra MSAA khi đang ở trong trình duyệt (0 chi phí cho Discord, VS Code, v.v.)
    if (!is_browser_window_.load(std::memory_order_relaxed)) {
        in_browser_address_bar_.store(false, std::memory_order_relaxed);
        return;
    }
    bool is_url_bar = is_address_bar_accessible(hwnd, idObject, idChild);
    in_browser_address_bar_.store(is_url_bar, std::memory_order_relaxed);
}

bool HookManager::is_browser_process(HWND hwnd) {
    if (!hwnd) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) return false;

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return false;

    wchar_t path[MAX_PATH] = {};
    DWORD size = MAX_PATH;
    bool is_browser = false;
    if (QueryFullProcessImageNameW(hProc, 0, path, &size)) {
        std::wstring full(path, size);
        size_t slash = full.find_last_of(L"\\/");
        std::wstring exe = to_lower_wide(slash == std::wstring::npos ? full : full.substr(slash + 1));
        is_browser =
            exe == L"chrome.exe" ||
            exe == L"chromium.exe" ||
            exe == L"msedge.exe" ||
            exe == L"brave.exe" ||
            exe == L"firefox.exe" ||
            exe == L"opera.exe" ||
            exe == L"vivaldi.exe" ||
            exe == L"browser.exe" || // Cốc Cốc / Yandex
            exe == L"coccoc.exe" ||
            exe == L"arc.exe" ||
            exe == L"zen.exe" ||
            exe == L"waterfox.exe" ||
            exe == L"floorp.exe" ||
            exe == L"librewolf.exe" ||
            exe == L"thorium.exe" ||
            exe == L"cent.exe" ||
            exe == L"maxthon.exe";
    }
    CloseHandle(hProc);
    return is_browser;
}

bool HookManager::is_address_bar_accessible(HWND hwnd, LONG idObject, LONG idChild) {
    if (!hwnd) return false;

    IAccessible* pAcc = nullptr;
    VARIANT varChild;
    VariantInit(&varChild);

    HRESULT hr = AccessibleObjectFromEvent(hwnd, idObject, idChild, &pAcc, &varChild);
    if (FAILED(hr) || !pAcc) {
        return false;
    }

    bool matched = false;

    VARIANT varRole;
    VariantInit(&varRole);
    if (SUCCEEDED(pAcc->get_accRole(varChild, &varRole)) && varRole.vt == VT_I4) {
        long role = varRole.lVal;
        if (role == ROLE_SYSTEM_TEXT || role == ROLE_SYSTEM_COMBOBOX) {
            // 1. Kiểm tra keyboard shortcut (Chrome/Edge/Brave/Firefox đều gán Ctrl+L hoặc Alt+D)
            BSTR bstrShortcut = nullptr;
            if (SUCCEEDED(pAcc->get_accKeyboardShortcut(varChild, &bstrShortcut)) && bstrShortcut) {
                std::wstring sc = to_lower_wide(bstrShortcut);
                SysFreeString(bstrShortcut);
                if (contains_ci(sc, L"ctrl+l") || contains_ci(sc, L"alt+d")) {
                    matched = true;
                }
            }

            // 2. Kiểm tra accName (hỗ trợ cả tiếng Anh và tiếng Việt trên Chromium & Firefox)
            if (!matched) {
                BSTR bstrName = nullptr;
                if (SUCCEEDED(pAcc->get_accName(varChild, &bstrName)) && bstrName) {
                    std::wstring name = to_lower_wide(bstrName);
                    SysFreeString(bstrName);
                    if (contains_ci(name, L"address and search") ||
                        contains_ci(name, L"thanh địa chỉ") ||
                        contains_ci(name, L"address bar") ||
                        contains_ci(name, L"address field") ||
                        contains_ci(name, L"trường địa chỉ") ||
                        contains_ci(name, L"web address") ||
                        contains_ci(name, L"enter address") ||
                        contains_ci(name, L"nhập địa chỉ") ||
                        contains_ci(name, L"search or enter") ||
                        contains_ci(name, L"tìm kiếm hoặc nhập") ||
                        contains_ci(name, L"search with ") ||
                        contains_ci(name, L"tìm kiếm với ")) {
                        matched = true;
                    }
                }
            }
        }
    }
    VariantClear(&varRole);
    VariantClear(&varChild);
    pAcc->Release();
    return matched;
}

void HookManager::send_win_suppress_key() {
    // Gửi 1 phím unassigned vô hại để Windows không bật Start Menu khi người dùng nhả phím Win.
    std::vector<INPUT> inputs;
    push_vk(inputs, 0xE8, false);
    push_vk(inputs, 0xE8, true);
    SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
}

void HookManager::send_replacement(size_t backspaces, const std::u16string& text,
                                   bool clear_browser_selection, WORD trailing_vk, bool trailing_shift) {
    bool lshift_held = is_key_down_async(VK_LSHIFT);
    bool rshift_held = is_key_down_async(VK_RSHIFT);
    bool release_shift = (backspaces > 0) && (lshift_held || rshift_held);

    if (hook_config_.electron_safe_send && backspaces > 0 && !text.empty()) {
        // Chế độ tương thích cao cho Discord / Electron:
        // Gửi cụm Backspace trước, giãn nhịp 1ms, rồi mới gửi chuỗi Unicode.
        std::vector<INPUT> bs_inputs;
        bs_inputs.reserve((backspaces + 6) * 2);
        if (release_shift) {
            if (lshift_held) push_vk(bs_inputs, VK_LSHIFT, true);
            if (rshift_held) push_vk(bs_inputs, VK_RSHIFT, true);
        }
        if (clear_browser_selection) {
            // Dùng ký tự U+202F (Narrow No-Break Space) + Backspace thay vì VK_SPACE:
            // - Xóa sạch phần inline autocomplete đang bôi đen trên thanh URL (Opera GX, Chrome, Edge, Firefox...)
            // - Không gửi VK_SPACE nên không kích hoạt nộp từ trên web gõ phím (10FastFingers) hay Markdown/mention
            // - Không ghép grapheme cluster nên 1 Backspace luôn xóa đúng 1 ký tự U+202F.
            push_unicode_char(bs_inputs, u'\u202F');
            push_vk(bs_inputs, VK_BACK, false);
            push_vk(bs_inputs, VK_BACK, true);
        }
        for (size_t i = 0; i < backspaces; ++i) {
            push_vk(bs_inputs, VK_BACK, false);
            push_vk(bs_inputs, VK_BACK, true);
        }
        if (!bs_inputs.empty()) {
            SendInput(static_cast<UINT>(bs_inputs.size()), bs_inputs.data(), sizeof(INPUT));
        }

        Sleep(1);

        std::vector<INPUT> txt_inputs;
        txt_inputs.reserve((text.size() + 6) * 2);
        for (char16_t ch : text) {
            push_unicode_char(txt_inputs, ch);
        }
        if (release_shift) {
            if (lshift_held) push_vk(txt_inputs, VK_LSHIFT, false);
            if (rshift_held) push_vk(txt_inputs, VK_RSHIFT, false);
        }
        if (trailing_vk != 0) {
            if (trailing_shift && !lshift_held && !rshift_held) push_vk(txt_inputs, VK_LSHIFT, false);
            push_vk(txt_inputs, trailing_vk, false);
            push_vk(txt_inputs, trailing_vk, true);
            if (trailing_shift && !lshift_held && !rshift_held) push_vk(txt_inputs, VK_LSHIFT, true);
        }
        if (!txt_inputs.empty()) {
            SendInput(static_cast<UINT>(txt_inputs.size()), txt_inputs.data(), sizeof(INPUT));
        }
        return;
    }

    std::vector<INPUT> inputs;
    inputs.reserve((backspaces + text.size() + 8) * 2);

    if (release_shift) {
        if (lshift_held) push_vk(inputs, VK_LSHIFT, true);
        if (rshift_held) push_vk(inputs, VK_RSHIFT, true);
    }

    // Khi đang gõ tiếng Việt có dấu trên trình duyệt và cần Backspace:
    // Gửi U+202F (Narrow No-Break Space) + Backspace trước để hủy sạch đoạn inline autocomplete
    // đang bôi đen trên thanh URL (kể cả Opera GX không lộ MSAA/UIA) mà không gây tác dụng phụ
    // cho ô nhập liệu web (không kích hoạt Space, Markdown hay làm mất chữ sau con trỏ).
    if (clear_browser_selection && backspaces > 0) {
        push_unicode_char(inputs, u'\u202F');
        push_vk(inputs, VK_BACK, false);
        push_vk(inputs, VK_BACK, true);
    }

    for (size_t i = 0; i < backspaces; ++i) {
        push_vk(inputs, VK_BACK, false);
        push_vk(inputs, VK_BACK, true);
    }

    for (char16_t ch : text) {
        push_unicode_char(inputs, ch);
    }

    if (release_shift) {
        if (lshift_held) push_vk(inputs, VK_LSHIFT, false);
        if (rshift_held) push_vk(inputs, VK_RSHIFT, false);
    }

    if (trailing_vk != 0) {
        if (trailing_shift && !lshift_held && !rshift_held) push_vk(inputs, VK_LSHIFT, false);
        push_vk(inputs, trailing_vk, false);
        push_vk(inputs, trailing_vk, true);
        if (trailing_shift && !lshift_held && !rshift_held) push_vk(inputs, VK_LSHIFT, true);
    }

    if (!inputs.empty()) {
        SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    }
}

LRESULT HookManager::handle_keyboard(WPARAM wParam, const KBDLLHOOKSTRUCT* kb) {
    // Bỏ qua tuyệt đối các phím do chính WslyTelex bơm vào qua SendInput
    if ((kb->flags & LLKHF_INJECTED) && kb->dwExtraInfo == kWslyInjectedTag) {
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }
    // Bỏ qua các gói Unicode packet từ IME/tool khác
    if (kb->vkCode == VK_PACKET) {
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    const bool is_down = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    const bool is_up = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);
    const DWORD vk = kb->vkCode;

    const bool alt_down = is_key_down_async(VK_LMENU) || is_key_down_async(VK_RMENU);
    const bool win_down = is_key_down_async(VK_LWIN) || is_key_down_async(VK_RWIN);
    const bool ctrl_held = is_key_down_async(VK_LCONTROL) || is_key_down_async(VK_RCONTROL);

    // -------------------------------------------------------------------------
    // 1. Xử lý phím tắt chuyển VI <-> EN (KHÔNG xóa Passive Buffer!)
    // -------------------------------------------------------------------------
    if (hook_config_.shortcut == SwitchShortcut::CtrlShift) {
        if (is_down) {
            if (is_ctrl_key(vk) || is_shift_key(vk)) {
                bool both_ctrl_shift =
                    (is_ctrl_key(vk) && (is_key_down_async(VK_LSHIFT) || is_key_down_async(VK_RSHIFT))) ||
                    (is_shift_key(vk) && ctrl_held);
                if (both_ctrl_shift && !alt_down && !win_down) {
                    ctrl_shift_armed_ = true;
                }
            } else {
                // Có phím khác được bấm trong lúc giữ Ctrl+Shift (vd Ctrl+Shift+T) -> hủy chuyển chế độ
                ctrl_shift_armed_ = false;
            }
        } else if (is_up) {
            if ((is_ctrl_key(vk) || is_shift_key(vk)) && ctrl_shift_armed_) {
                ctrl_shift_armed_ = false;
                toggle_vietnamese_mode();
            }
        }
    } else if (hook_config_.shortcut == SwitchShortcut::WinSpace) {
        if (vk == VK_SPACE) {
            if (is_down && win_down && !alt_down && !ctrl_held) {
                if (!swallowed_win_space_) {
                    swallowed_win_space_ = true;
                    send_win_suppress_key();
                    toggle_vietnamese_mode();
                }
                return 1; // Chặn Space để Windows không tự chuyển layout & không xóa từ đang gõ
            }
            if (is_up && swallowed_win_space_) {
                swallowed_win_space_ = false;
                return 1;
            }
        }
    } else if (hook_config_.shortcut == SwitchShortcut::AltZ) {
        if (vk == 'Z') {
            if (is_down && alt_down && !ctrl_held && !win_down) {
                if (!swallowed_alt_z_) {
                    swallowed_alt_z_ = true;
                    toggle_vietnamese_mode();
                }
                return 1;
            }
            if (is_up && swallowed_alt_z_) {
                swallowed_alt_z_ = false;
                return 1;
            }
        }
    }

    // Chỉ xử lý gõ phím ở sự kiện key-down; mọi key-up khác đi qua thẳng
    if (!is_down) {
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    // Phím modifier (Ctrl, Shift, Alt, Win) đi qua thẳng và TUYỆT ĐỐI KHÔNG reset buffer
    // để người dùng bấm Ctrl+Shift hoặc Win+Space giữa chừng vẫn giữ được "la" -> "lắm".
    if (is_modifier_key(vk)) {
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    // Nếu đang giữ Ctrl, Alt, hoặc Win cùng 1 phím khác (vd Ctrl+C, Ctrl+V, Ctrl+L, Alt+Tab):
    // Riêng Ctrl+Backspace: chỉ xóa 1 từ trong engine, giữ lại lịch sử các từ phía trước.
    if (ctrl_held || alt_down || win_down) {
        if (ctrl_held && !alt_down && !win_down && vk == VK_BACK) {
            engine_.on_user_ctrl_backspace();
            return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
        }
        // Nếu bấm Ctrl+L, Ctrl+T, Ctrl+K, Ctrl+E hoặc Alt+D trong trình duyệt -> đang lên thanh địa chỉ
        if (is_browser_window_.load(std::memory_order_relaxed)) {
            if ((ctrl_held && (vk == 'L' || vk == 'T' || vk == 'K' || vk == 'E')) ||
                (alt_down && vk == 'D')) {
                in_browser_address_bar_.store(true, std::memory_order_relaxed);
            }
        }
        engine_.reset();
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    if (vk == VK_F6 && is_browser_window_.load(std::memory_order_relaxed)) {
        in_browser_address_bar_.store(true, std::memory_order_relaxed);
        engine_.reset();
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    // -------------------------------------------------------------------------
    // 2. Xử lý phím Backspace do người dùng tự bấm
    // -------------------------------------------------------------------------
    if (vk == VK_BACK) {
        engine_.on_user_backspace();
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    // -------------------------------------------------------------------------
    // 3. Xử lý phím chữ cái A-Z
    // -------------------------------------------------------------------------
    if (vk >= 'A' && vk <= 'Z') {
        bool shift_held = is_key_down_async(VK_LSHIFT) || is_key_down_async(VK_RSHIFT);
        bool caps_on = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
        bool is_upper = (shift_held != caps_on);

        char ch = static_cast<char>(is_upper ? vk : (vk - 'A' + 'a'));
        KeyProcessResult res = engine_.process_alpha(ch);

        if (!res.modified) {
            // ZERO-LATENCY PASS-THROUGH:
            // Phím chưa làm thay đổi chữ (vd gõ 'y' trên thanh URL, hoặc đang ở chế độ EN)
            // -> trả thẳng phím cứng gốc cho Windows/trình duyệt với độ trễ 0ms!
            return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
        }

        // Chỉ khi thực sự có biến đổi tiếng Việt mới chặn phím gốc và gửi minimal-diff SendInput
        sync_foreground_window();
        bool clear_url_selection =
            hook_config_.fix_browser_url_autocomplete &&
            is_browser_window_.load(std::memory_order_relaxed);

        send_replacement(res.backspaces, res.replacement, clear_url_selection);
        return 1;
    }

    // -------------------------------------------------------------------------
    // 4. Các phím ranh giới từ (Space, Enter, dấu câu) & các phím điều khiển khác:
    //    - Nếu bật Tự sửa lỗi sai / Gõ tắt và khớp từ vừa gõ (không chạy trên Enter ở thanh URL),
    //      thay thế từ đúng kèm phím ranh giới.
    //    - Nếu không khớp (mặc định): chỉ reset buffer và cho phím đi qua thẳng 0ms!
    //      -> Gõ 'y' rồi 'Enter' trên thanh URL trình duyệt vào thẳng youtube.com 100%!
    // -------------------------------------------------------------------------
    const bool in_url_bar =
        is_browser_window_.load(std::memory_order_relaxed) &&
        in_browser_address_bar_.load(std::memory_order_relaxed);

    const bool is_boundary_key =
        (vk == VK_SPACE) ||
        (vk == VK_RETURN && !in_url_bar) ||
        (vk == VK_OEM_PERIOD) ||
        (vk == VK_OEM_COMMA) ||
        (vk == VK_OEM_1) || // ; :
        (vk == VK_OEM_2);   // / ?

    if (is_boundary_key) {
        KeyProcessResult ac = engine_.check_auto_correct_on_boundary(vk == VK_SPACE);
        if (ac.modified) {
            sync_foreground_window();
            bool shift_held = is_key_down_async(VK_LSHIFT) || is_key_down_async(VK_RSHIFT);
            bool clear_url_selection =
                hook_config_.fix_browser_url_autocomplete &&
                is_browser_window_.load(std::memory_order_relaxed);
            send_replacement(ac.backspaces, ac.replacement, clear_url_selection,
                             static_cast<WORD>(vk), shift_held);
            return 1;
        }
        return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
    }

    if (vk != VK_CAPITAL && vk != VK_NUMLOCK && vk != VK_SCROLL) {
        engine_.reset();
    }
    return CallNextHookEx(nullptr, HC_ACTION, wParam, reinterpret_cast<LPARAM>(kb));
}

} // namespace wsly
