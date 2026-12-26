#pragma once

#include <cstdio>
#include <vector>
#include "options.h"

inline bool restoreScheme() {
    for (int i = 0; i < 3; ++i) {
        if (SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0))
            return true;
        Sleep(20);
    }
    return false;
}

// 守护进程只等待父进程退出。主程序从未覆盖指针时，不重载用户的方案。
inline int guardMain(const wchar_t* args) {
    HANDLE parent = nullptr, active = nullptr;
    if (swscanf_s(args, L"--guard %p %p", &parent, &active) != 2 || !parent || !active ||
        WaitForSingleObject(parent, INFINITE) != WAIT_OBJECT_0)
        return 1;
    const DWORD state = WaitForSingleObject(active, 0);
    if (state == WAIT_TIMEOUT)
        return 0;
    return state == WAIT_OBJECT_0 && restoreScheme() ? 0 : 1;
}

struct InheritedHandles {
    std::vector<BYTE> storage;
    LPPROC_THREAD_ATTRIBUTE_LIST list = nullptr;

    InheritedHandles() {
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
        check(bytes > 0);
        storage.resize(bytes);
        list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        check(InitializeProcThreadAttributeList(list, 1, 0, &bytes) != FALSE);
    }
    ~InheritedHandles() { DeleteProcThreadAttributeList(list); }
};

struct Laser {
    HANDLE active = nullptr, guard = nullptr;
    HANDLE singleInstance = nullptr; // 非拥有句柄，守护进程完成恢复前阻止重启
    HCURSOR dot = nullptr, blank = nullptr;
    PointerMode mode = PointerMode::System;

    static HCURSOR make(bool hidden) {
        int n = GetSystemMetrics(SM_CXCURSOR);
        check(n > 0 && n <= 1024);
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB};
        void* data = nullptr;
        auto color = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &data, nullptr, 0);
        auto mask = CreateBitmap(n, n, 1, 1, nullptr);
        auto dc = CreateCompatibleDC(nullptr);
        HCURSOR result = nullptr;
        if (color && data && mask && dc) {
            auto old = SelectObject(dc, mask);
            auto filled = PatBlt(dc, 0, 0, n, n, hidden ? WHITENESS : BLACKNESS);
            SelectObject(dc, old);
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    double r = std::hypot(x - n / 2, y - n / 2) * 32 / n;
                    DWORD a = hidden ? 0 : r <= 5 ? 255 : DWORD(std::max(0., 12 - r) * 17);
                    DWORD w = r < 1.1 || (r > 3.5 && r <= 5) ? a : 0;
                    static_cast<DWORD*>(data)[y * n + x] = (a << 24) | (a << 16) | (w << 8) | w;
                }
            ICONINFO icon{FALSE, DWORD(n / 2), DWORD(n / 2), mask, color};
            if (old && filled)
                result = CreateIconIndirect(&icon);
        }
        if (dc)
            DeleteDC(dc);
        if (color)
            DeleteObject(color);
        if (mask)
            DeleteObject(mask);
        check(result != nullptr);
        return result;
    }

    void init() {
        if (guard)
            return;
        dot = make(false);
        blank = make(true);
        // 仅传递父进程、激活事件和单例锁，不传递其他可继承句柄。
        InheritedHandles attributes;
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        active = CreateEventW(&sa, TRUE, FALSE, nullptr);
        check(active != nullptr);
        wchar_t exe[32768]{};
        DWORD length = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
        check(length && length < std::size(exe));
        HANDLE parent = OpenProcess(SYNCHRONIZE, TRUE, GetCurrentProcessId());
        check(parent != nullptr);
        HANDLE handles[]{parent, active, singleInstance};
        const SIZE_T handleBytes = sizeof(HANDLE) * (singleInstance ? 3 : 2);
        wchar_t cmd[32768]{};
        int chars = _snwprintf_s(cmd, std::size(cmd), _TRUNCATE, L"\"%s\" --guard %p %p", exe, parent, active);
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.lpAttributeList = attributes.list;
        PROCESS_INFORMATION child{};
        bool ok = chars > 0 &&
                  UpdateProcThreadAttribute(attributes.list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles,
                                            handleBytes, nullptr, nullptr) &&
                  CreateProcessW(exe, cmd, nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                 nullptr, &si.StartupInfo, &child);
        CloseHandle(parent);
        check(ok);
        CloseHandle(child.hThread);
        guard = child.hProcess;
    }

    bool restore() noexcept {
        if (mode == PointerMode::System)
            return true;
        if (!restoreScheme())
            return false; // 守护进程保留重试机会
        mode = PointerMode::System;
        ResetEvent(active);
        return true;
    }

    void set(PointerMode target) {
        if (mode == target)
            return;
        if (target == PointerMode::System) {
            check(restore());
            return;
        }
        init();
        check(WaitForSingleObject(guard, 0) == WAIT_TIMEOUT);
        // 先置位再替换，即使仅完成了一个指针时异常退出也会恢复。
        check(SetEvent(active) != FALSE);
        mode = target;
        for (int id : {32512, 32513, 32514, 32515, 32516, 32642, 32643, 32644, 32645, 32646, 32648, 32649,
                       32650, 32651}) {
            HCURSOR c = CopyCursor(target == PointerMode::Hidden ? blank : dot);
            check(c && SetSystemCursor(c, id));
        }
    }

    ~Laser() {
        restore();
        if (dot)
            DestroyCursor(dot);
        if (blank)
            DestroyCursor(blank);
        if (guard)
            CloseHandle(guard);
        if (active)
            CloseHandle(active);
    }
};
