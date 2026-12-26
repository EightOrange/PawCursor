#pragma once
#include <sstream>

// 只在 --self-test 下执行。对绘图、菜单和输入使用生产路径，不发送鼠标事件。
inline void selfTest(App& app) {
    check(app.testing && app.prefs.empty() && !app.tray.hWnd);
    check(pointerMode(false, false, false) == PointerMode::Dot);
    check(pointerMode(false, false, true) == PointerMode::Hidden);
    check(pointerMode(true, false, true) == PointerMode::System);
    check(pointerMode(false, true, true) == PointerMode::System);
    for (Coat coat : {Coat::Black, Coat::Orange, Coat::Silver}) {
        for (int size : {55, 78, 116}) {
            Options source{coat, size, true, false};
            std::stringstream buffer;
            source.write(buffer);
            Options copy = Options::read(buffer);
            check(copy.size == size && copy.coat == coat && copy.keepPointer && !copy.lowPower);
        }
    }
    for (auto broken : {"", "bad 78 1 1", "silver -1 1 1", "orange 116 3 9", "orange 78", "black 55 0 0x"}) {
        std::istringstream buffer(broken);
        Options copy = Options::read(buffer);
        check(copy.size == 78 && copy.coat == Coat::Black && copy.keepPointer);
    }
    auto& pet = app.pet;
    for (auto w : {pet.cat.hwnd, pet.yarn.hwnd}) {
        constexpr LONG_PTR styles = WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOPMOST;
        check((GetWindowLongPtrW(w, GWL_EXSTYLE) & styles) == styles);
    }
    for (int i = 0; i < frameCount; ++i) {
        auto& f = pet.atlas.get(i, .39);
        check(f.image && f.id == i && f.width > 0 && f.height > 0);
    }
    check(pet.frame(black_walk, -tau, 0) == black_walk.first);
    check(pet.frame(black_walk, tau, 1) == black_walk.first + black_walk.count - 1);
    constexpr double dt = 1. / 60;
    POINT p{320, 240};
    auto isClip = [&](Clip clip) {
        int index = pet.cat.last - int(pet.options.coat) * coatOffset;
        return index >= clip.first && index < clip.first + clip.count * clip.dirs;
    };
    pet.render(p, 0, dt);
    pet.render(p, 1.2, dt);
    check(isClip(black_sit));
    pet.render(p, 2.4, dt);
    check(isClip(black_lieDown));
    check(pet.render(p, 4.5, dt) == .1 && isClip(black_sleep));
    app.buttons(RI_MOUSE_RIGHT_BUTTON_DOWN, p, 5);
    pet.render(p, 5.1, dt);
    check(isClip(black_pawRight));
    app.buttons(RI_MOUSE_MIDDLE_BUTTON_DOWN, p, 6);
    pet.render(p, 6.1, dt);
    check(isClip(black_pawBoth));
    app.buttons(RI_MOUSE_WHEEL, p, 7);
    pet.render(p, 7.1, dt);
    check(isClip(black_roll));
    app.buttons(RI_MOUSE_LEFT_BUTTON_DOWN, p, 8);
    app.updateDrag({322, 240}, true, 8.05);
    pet.render(p, 8.1, dt);
    check(isClip(black_pawLeft) && !pet.drag);
    app.updateDrag({325, 240}, true, 8.15);
    pet.render({325, 240}, 8.2, dt);
    check(isClip(black_stretch) && pet.drag && pet.yarn.last >= ball.first);
    app.buttons(RI_MOUSE_LEFT_BUTTON_UP, p, 8.3);
    pet.render(p, 8.95, dt);
    check(!pet.drag && !app.held && pet.yarn.opacity > 0 && pet.yarn.opacity < 255);
    pet.render(p, 9.3, dt);
    check(pet.yarn.last == -1);

    for (int i = 0; i < 8; ++i)
        pet.render({LONG(320 + (i % 2 ? -80 : 80)), 240}, 10 + i * .08, dt);
    check(isClip(black_spinFall));
    app.command(Silver, 13);
    app.command(Large, 13);
    app.command(LowPower, 13);
    app.command(Play, 13);
    check(pet.render(p, 13.1, dt) == 1. / 30 && isClip(black_purr360));
    check(pet.options.coat == Coat::Silver && pet.options.size == 116);
    HMENU menu = app.makeMenu();
    for (UINT id : {Silver, Large, LowPower}) {
        UINT state = GetMenuState(menu, id, MF_BYCOMMAND);
        check(state != UINT(-1) && (state & MF_CHECKED));
    }
    check(app.requestsMenu(WM_RBUTTONUP) && app.requestsMenu(WM_CONTEXTMENU));
    app.modernTray = true;
    check(!app.requestsMenu(WM_RBUTTONUP) && app.requestsMenu(NIN_KEYSELECT));
    DestroyMenu(menu);
    app.buttons(RI_MOUSE_LEFT_BUTTON_DOWN, p, 14);
    app.updateDrag({360, 241}, true, 14.1);
    app.updateDrag({360, 241}, false, 14.2);
    check(!app.held && !pet.drag);
    app.command(Toggle, 14.3);
    check(app.paused && pet.cat.last == -1 && pet.yarn.last == -1);
    app.buttons(RI_MOUSE_LEFT_BUTTON_DOWN, p, 14.4);
    check(!app.held);
    app.command(Toggle, 14.5);
    app.command(Orange, 14.6);
    app.command(Small, 14.6);
    pet.render(p, 14.7, dt);
    check(!app.paused && pet.cat.last >= coatOffset && pet.cat.last < 2 * coatOffset);
    check(!IsWindowVisible(pet.cat.hwnd) && !IsWindowVisible(pet.yarn.hwnd));
    check(!app.laser.active && !app.laser.guard && app.prefs.empty());

    // 验证实际的恢复进程可以启动，事件保持未置位，全程不会替换或重载系统指针。
    app.laser.init();
    check(WaitForSingleObject(app.laser.guard, 150) == WAIT_TIMEOUT);
    check(WaitForSingleObject(app.laser.active, 0) == WAIT_TIMEOUT);
    check(app.laser.dot && app.laser.blank && app.laser.mode == PointerMode::System);
}
