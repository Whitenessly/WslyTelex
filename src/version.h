#pragma once

// Quy tắc phiên bản:
// - Bản Release trên GitHub: x.x   (ví dụ: 1.0, 1.1, 1.2) -> WSLY_IS_RELEASE = 1
// - Bản Local trên máy dev:  x.x.x (hiện tại: 1.0.5)      -> WSLY_IS_RELEASE = 0

#define WSLY_STR_IMPL(x) #x
#define WSLY_STR(x) WSLY_STR_IMPL(x)
#define WSLY_WSTR_IMPL(x) L##x
#define WSLY_WSTR(x) WSLY_WSTR_IMPL(x)

#ifndef WSLY_IS_RELEASE
#define WSLY_IS_RELEASE 0
#endif

#ifndef WSLY_VER_MAJOR
#define WSLY_VER_MAJOR 1
#endif

#ifndef WSLY_VER_MINOR
#define WSLY_VER_MINOR 0
#endif

#ifndef WSLY_VER_PATCH
#define WSLY_VER_PATCH 5
#endif

#ifndef WSLY_VER_TOKEN
#define WSLY_VER_TOKEN 1.0.5
#endif

#define WSLY_VERSION_STR  WSLY_STR(WSLY_VER_TOKEN)
#define WSLY_VERSION_WSTR WSLY_WSTR(WSLY_STR(WSLY_VER_TOKEN))

#define WSLY_GITHUB_OWNER L"Whitenessly"
#define WSLY_GITHUB_REPO  L"WslyTelex"
#define WSLY_GITHUB_URL   L"https://github.com/Whitenessly/WslyTelex"
