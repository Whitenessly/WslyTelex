#include "tray_app.h"

#include <cwchar>
#include <objbase.h>
#include <windows.h>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    // Nếu WslyTelex đã chạy sẵn, mở lại bảng điều khiển của tiến trình đang chạy (giống UniKey)
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\WslyTelex_SingleInstance_Mutex");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        HWND existing = FindWindowW(wsly::kMainWindowClassName, nullptr);
        if (existing) {
            PostMessageW(existing, wsly::kWmShowMainWindow, 0, 0);
        }
        return 0;
    }

    bool start_minimized_arg = (lpCmdLine && wcsstr(lpCmdLine, L"--minimized") != nullptr);

    // Khởi tạo COM (STA) cho MSAA kiểm tra thanh địa chỉ trình duyệt ngoài keyboard hook
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    wsly::TrayApp app;
    int exit_code = app.run(hInstance, start_minimized_arg);

    if (SUCCEEDED(hr)) {
        CoUninitialize();
    }
    if (mutex) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return exit_code;
}
