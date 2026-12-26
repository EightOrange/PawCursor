#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <fstream>
#include <string>
#include "pet.h"
#include "laser.h"

#if !defined(_M_X64) || defined(_M_ARM64EC)
#error Build the Windows package with the x64 MSVC toolchain.
#endif

enum Command : UINT {
    Black = 1,
    Orange,
    Silver,
    Small,
    Medium,
    Large,
    KeepPointer,
    LowPower,
    Play,
    Toggle,
    Quit
};

struct App {
    Pet pet;
    Laser laser;
    NOTIFYICONDATAW tray{};
    HWND control = nullptr;
    HANDLE timer = nullptr;
    UINT taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    bool paused = false, held = false, dirty = true, quit = false, failed = false;
    bool benchmark = false, testing = false, forceKeep = false;
    bool modernTray = false;
    POINT down{};
    std::wstring prefs;

    bool isolated() const { return testing || benchmark; }
    bool systemOnly() const { return forceKeep || GetSystemMetrics(SM_REMOTESESSION) != 0; }

    // 自测和性能测试只走离屏绘制，不读写个人设置，也不安装指针。
    void syncPointer() {
        const bool keep = isolated() || pet.options.keepPointer || systemOnly();
        laser.set(pointerMode(paused, keep, pet.drag));
    }

    void loadOptions() {
        wchar_t folder[32768]{};
        DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", folder, DWORD(std::size(folder)));
        if (!length || length >= std::size(folder))
            return;
        prefs = std::wstring(folder) + L"\\PawCursor\\preferences.txt";
        std::ifstream file(prefs.c_str());
        if (file)
            pet.options = Options::read(file);
        else {
            DWORD attributes = GetFileAttributesW(prefs.c_str());
            DWORD error = GetLastError();
            if (attributes != INVALID_FILE_ATTRIBUTES ||
                (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND))
                pet.options.keepPointer = true;
        }
    }

    void saveOptions() {
        if (isolated() || prefs.empty())
            return;
        auto folder = prefs.substr(0, prefs.find_last_of(L"\\"));
        CreateDirectoryW(folder.c_str(), nullptr);
        std::wstring tmp = prefs + L".tmp";
        std::ofstream file(tmp.c_str(), std::ios::trunc);
        pet.options.write(file);
        file.close();
        if (!file ||
            !MoveFileExW(tmp.c_str(), prefs.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            MessageBoxW(control, L"无法保存偏好，本次更改仅在运行期间生效。", L"PawCursor", MB_ICONWARNING);
        }
    }

    void pause() {
        paused = !paused;
        held = pet.drag = false;
        pet.duration = 0;
        pet.released = pet.wake = -10;
        pet.turns = 0;
        pet.screen = nullptr;
        if (paused) {
            syncPointer();
            pet.cat.hide();
            pet.yarn.hide();
            CancelWaitableTimer(timer);
        } else {
            dirty = true;
        }
        if (tray.hWnd) {
            wcscpy_s(tray.szTip, paused ? L"PawCursor · 已暂停" : L"PawCursor");
            Shell_NotifyIconW(NIM_MODIFY, &tray);
        }
    }

    HMENU makeMenu() const {
        HMENU m = CreatePopupMenu();
        check(m != nullptr);
        auto add = [&](Command id, const wchar_t* title, bool on = false, bool enabled = true) {
            UINT flags = MF_STRING | (on ? MF_CHECKED : 0) | (enabled ? 0 : MF_GRAYED);
            AppendMenuW(m, flags, id, title);
        };
        auto divider = [&] { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); };
        const auto& o = pet.options;
        add(Black, L"黑猫", o.coat == Coat::Black);
        add(Orange, L"橘猫", o.coat == Coat::Orange);
        add(Silver, L"银灰猫", o.coat == Coat::Silver);
        divider();
        add(Small, L"小", o.size == 55);
        add(Medium, L"中", o.size == 78);
        add(Large, L"大", o.size == 116);
        divider();
        add(KeepPointer, L"保留系统指针", o.keepPointer || systemOnly(), !systemOnly());
        add(LowPower, L"低占用模式（30 帧）", o.lowPower);
        divider();
        add(Play, L"摸摸猫咪", false, !paused);
        add(Toggle, paused ? L"继续" : L"暂停并恢复系统指针");
        add(Quit, L"退出 PawCursor");
        return m;
    }

    void command(UINT id, double t) {
        auto& o = pet.options;
        dirty = true;
        switch (id) {
        case Black:
            o.coat = Coat::Black;
            break;
        case Orange:
            o.coat = Coat::Orange;
            break;
        case Silver:
            o.coat = Coat::Silver;
            break;
        case Small:
            o.size = 55;
            break;
        case Medium:
            o.size = 78;
            break;
        case Large:
            o.size = 116;
            break;
        case KeepPointer:
            if (systemOnly())
                return;
            o.keepPointer = !o.keepPointer;
            syncPointer();
            break;
        case LowPower:
            o.lowPower = !o.lowPower;
            break;
        case Play:
            if (!paused)
                pet.play(black_purr360, 2.6, t);
            return;
        case Toggle:
            pause();
            return;
        case Quit:
            quit = true;
            return;
        default:
            return;
        }
        saveOptions();
    }

    void menu() {
        HMENU m = makeMenu();
        POINT p{};
        GetCursorPos(&p);
        SetForegroundWindow(control);
        UINT id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, control, nullptr);
        DestroyMenu(m);
        PostMessageW(control, WM_NULL, 0, 0);
        command(id, now());
    }

    void buttons(USHORT flags, POINT p, double t) {
        if (paused)
            return;
        dirty = true;
        if (flags & RI_MOUSE_LEFT_BUTTON_DOWN) {
            down = p;
            held = true;
            pet.play(black_pawLeft, .42, t);
        }
        if (flags & RI_MOUSE_LEFT_BUTTON_UP) {
            held = false;
            pet.drop(t);
            syncPointer();
        }
        if (flags & RI_MOUSE_RIGHT_BUTTON_DOWN)
            pet.play(black_pawRight, .42, t);
        if (flags & RI_MOUSE_MIDDLE_BUTTON_DOWN)
            pet.play(black_pawBoth, .52, t);
        if (flags & (RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL)) {
            if (pet.action.first != black_roll.first || t - pet.actionTime >= .64)
                pet.play(black_roll, .64, t);
        }
    }

    void input(HRAWINPUT h) {
        if (paused || isolated())
            return;
        RAWINPUT ri{};
        UINT len = sizeof(ri);
        if (GetRawInputData(h, RID_INPUT, &ri, &len, sizeof(RAWINPUTHEADER)) == UINT(-1) ||
            ri.header.dwType != RIM_TYPEMOUSE)
            return;
        const auto& m = ri.data.mouse;
        if (m.lLastX || m.lLastY)
            dirty = true;
        if (m.usButtonFlags) {
            POINT p = pet.last;
            GetCursorPos(&p);
            buttons(m.usButtonFlags, p, now());
        }
    }

    void updateDrag(POINT p, bool buttonDown, double t) {
        if (!held)
            return;
        if (!buttonDown) {
            held = false;
            pet.drop(t);
        } else if (std::hypot(p.x - down.x, p.y - down.y) >= 3) {
            pet.drag = true;
        }
    }

    void addTray(bool rebuilding = false) {
        if (!Shell_NotifyIconW(NIM_ADD, &tray) && !Shell_NotifyIconW(NIM_MODIFY, &tray)) {
            // Explorer 重启时，任务栏可能比广播晚几秒就绪。
            check(rebuilding && SetTimer(control, 1, 1500, nullptr) != 0);
            if (!paused)
                pause();
            return;
        }
        KillTimer(control, 1);
        tray.uVersion = NOTIFYICON_VERSION_4;
        modernTray = Shell_NotifyIconW(NIM_SETVERSION, &tray) != FALSE;
    }

    bool requestsMenu(UINT event) const {
        return event == WM_CONTEXTMENU || event == NIN_KEYSELECT || (!modernTray && event == WM_RBUTTONUP);
    }

    static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        auto self = reinterpret_cast<App*>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (self)
            try {
                if (msg == WM_INPUT)
                    self->input(reinterpret_cast<HRAWINPUT>(lp));
                if (msg == WM_DISPLAYCHANGE || (msg == WM_DPICHANGED && w == self->control)) {
                    self->pet.screen = nullptr;
                    self->dirty = true;
                }
                if (w == self->control && msg == WM_APP + 1) {
                    if (self->requestsMenu(LOWORD(lp)))
                        self->menu();
                    if (LOWORD(lp) == WM_LBUTTONDBLCLK)
                        self->pause();
                }
                if (w == self->control && self->tray.hWnd &&
                    ((self->taskbar && msg == self->taskbar) || (msg == WM_TIMER && wp == 1)))
                    self->addTray(true);
                if (msg == WM_CLOSE || (msg == WM_ENDSESSION && wp)) {
                    self->quit = true;
                    self->laser.restore();
                    return 0;
                }
            } catch (...) {
                self->failed = self->quit = true;
            }
        return DefWindowProcW(w, msg, wp, lp);
    }

    void init(HINSTANCE instance) {
        pet.atlas.init();
        WNDCLASSW cls{};
        cls.lpfnWndProc = proc;
        cls.hInstance = instance;
        cls.lpszClassName = L"PawCursor.Native";
        check(RegisterClassW(&cls) != 0);
        auto window = [&](DWORD extra) {
            HWND w = CreateWindowExW(WS_EX_TOOLWINDOW | extra, cls.lpszClassName, L"PawCursor", WS_POPUP, 0, 0,
                                     1, 1, nullptr, nullptr, instance, nullptr);
            check(w != nullptr);
            SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
            return w;
        };
        control = window(0);
        DWORD overlay = WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOPMOST;
        pet.cat.hwnd = window(overlay);
        pet.yarn.hwnd = window(overlay);
        pet.cat.offscreen = pet.yarn.offscreen = isolated();
        timer =
            CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        check(timer != nullptr);
        if (isolated())
            return;
        loadOptions();
        RAWINPUTDEVICE mouse{1, 2, RIDEV_INPUTSINK, control};
        check(RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != FALSE);
        tray.cbSize = sizeof(tray);
        tray.hWnd = control;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        tray.uCallbackMessage = WM_APP + 1;
        tray.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
        check(tray.hIcon != nullptr);
        wcscpy_s(tray.szTip, L"PawCursor");
        addTray();
    }

    ~App() {
        laser.restore();
        if (tray.hWnd)
            Shell_NotifyIconW(NIM_DELETE, &tray);
        if (timer)
            CloseHandle(timer);
        for (auto w : {pet.cat.hwnd, pet.yarn.hwnd, control})
            if (w)
                DestroyWindow(w);
    }

    void run() {
        double last = -1, deadline = 0, armed = -1, report = 0, shortest = 1;
        int frames = 0, total = 0;
        double start = now();
        while (!quit) {
            MSG msg{};
            for (int i = 0; i < 64 && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE); ++i) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
                if (quit)
                    break;
            }
            if (quit)
                break;
            double t = now();
            if (!paused) {
                const double interval = pet.options.interval();
                if (dirty) {
                    deadline = std::min(deadline, last + interval);
                    dirty = false;
                }
                deadline = std::max(deadline, last + interval);
                if (t >= deadline) {
                    POINT p = pet.last;
                    if (benchmark) {
                        double u = t - start;
                        if (u >= 10) {
                            std::ofstream out("benchmark.txt");
                            out << "seconds " << u << " frames " << total << " fps " << total / u
                                << " minimum_interval_ms " << shortest * 1000 << "\n";
                            out.close();
                            check(out.good() && shortest + 1e-9 >= interval && total > 0);
                            break;
                        }
                        p = {LONG(700 + 350 * sin(u * 4)), LONG(600 + 210 * sin(u * 6))};
                        pet.drag = u >= 3 && u < 6;
                        if (u >= 6 && pet.released < 0)
                            pet.released = t;
                        pet.options.coat = u < 3 ? Coat::Black : (u < 7 ? Coat::Orange : Coat::Silver);
                        if (u >= 8 && pet.actionTime < 0)
                            pet.play(black_roll, .64, t);
                    } else {
                        GetCursorPos(&p);
                        updateDrag(p, (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, t);
                    }
                    const double period = pet.render(p, t, std::clamp(t - last, .001, .1));
                    syncPointer();
                    if (total)
                        shortest = std::min(shortest, t - last);
                    ++total;
                    ++frames;
                    last = t;
                    deadline = t + period;
                    if (!benchmark && t - report >= 2) {
                        swprintf_s(tray.szTip, L"PawCursor · %.1f FPS", frames / (t - report));
                        frames = 0;
                        report = t;
                        Shell_NotifyIconW(NIM_MODIFY, &tray);
                    }
                }
                if (armed != deadline) {
                    LARGE_INTEGER due;
                    due.QuadPart = -std::max(1LL, (long long)std::ceil((deadline - now()) * 1e7));
                    check(SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) != FALSE);
                    armed = deadline;
                }
            } else
                armed = -1;
            HANDLE waits[]{timer, laser.guard};
            DWORD result = MsgWaitForMultipleObjectsEx(laser.guard ? 2 : 1, waits, INFINITE, QS_ALLINPUT,
                                                       MWMO_INPUTAVAILABLE);
            if (result == WAIT_OBJECT_0)
                armed = -1;
            check(result != WAIT_FAILED && (!laser.guard || result != WAIT_OBJECT_0 + 1));
        }
        check(!failed);
    }
};

#include "self_test.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
    if (!wcsncmp(args, L"--guard ", 8))
        return guardMain(args);
    if (!wcscmp(args, L"--restore"))
        return restoreScheme() ? 0 : 1;
    bool testing = !wcscmp(args, L"--self-test");
    bool benchmark = !wcscmp(args, L"--benchmark");
    bool keep = !wcscmp(args, L"--keep-pointer");
    if (*args && !testing && !benchmark && !keep)
        return 2;

    HANDLE single = nullptr;
    if (!testing && !benchmark) {
        SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
        single = CreateMutexW(&security, FALSE, L"Local\\PawCursor.Windows");
        if (!single || GetLastError() == ERROR_ALREADY_EXISTS) {
            if (single)
                CloseHandle(single);
            return 2;
        }
    }
    int code = 0;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(com)) {
        try {
            App app;
            app.benchmark = benchmark;
            app.testing = testing;
            app.forceKeep = keep;
            app.laser.singleInstance = single;
            app.init(instance);
            if (testing)
                selfTest(app);
            else
                app.run();
        } catch (...) {
            code = 1;
        }
        CoUninitialize();
    } else
        code = 1;
    if (single)
        CloseHandle(single);
    if (code && !testing && !benchmark)
        MessageBoxW(
            nullptr,
            L"PawCursor 启动或运行失败，已尝试恢复系统指针。\n可使用 --keep-pointer 保留系统指针后重试。",
            L"PawCursor", MB_ICONERROR);
    return code;
}
