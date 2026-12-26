#pragma once

#include <chrono>
#include "graphics.h"
#include "options.h"

constexpr double pi = 3.141592653589793, tau = 2 * pi;
double now() {
    using namespace std::chrono;
    static auto start = steady_clock::now();
    return duration<double>(steady_clock::now() - start).count();
}
struct Pet {
    Atlas atlas;
    Layer cat, yarn;
    HMONITOR screen = nullptr;
    RECT area{};
    double dpi = 1, x = 0, y = 0, angle = -pi / 4, phase = 0, lastMove = 0, actionTime = -10;
    double ballX = 0, ballY = 0, vx = 0, vy = 0, spin = 0, released = -10, wake = -10;
    double lastTurn = -10;
    int direction = 0, turns = 0;
    Options options;
    bool drag = false;
    POINT last{};
    Clip action{};
    double duration = 0;

    void play(Clip clip, double seconds, double t) {
        action = clip;
        duration = seconds;
        actionTime = t;
        lastMove = t;
        wake = -10;
    }
    void drop(double t) {
        if (!drag)
            return;
        drag = false;
        released = t;
        lastMove = t;
    }
    static int frame(Clip c, double yaw, double progress) {
        int d = (int(std::round(yaw * c.dirs / tau)) % c.dirs + c.dirs) % c.dirs;
        return c.first + d * c.count + std::clamp(int(progress * c.count), 0, c.count - 1);
    }
    double render(POINT p, double t, double dt) {
        auto monitor = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
        bool changed = monitor != screen;
        if (changed) {
            screen = monitor;
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            check(GetMonitorInfo(screen, &info) != FALSE);
            area = info.rcMonitor;
            UINT a = 96, b = 96;
            GetDpiForMonitor(screen, MDT_EFFECTIVE_DPI, &a, &b);
            dpi = (a ? a : 96) / 96.;
        }
        double s = dpi * options.size / 100.;
        if (changed) {
            x = p.x + 36 * s;
            y = p.y - 10 * s;
            last = p;
            lastMove = t;
            released = -10;
            vx = vy = 0;
        }
        double dx = p.x - last.x, dy = p.y - last.y;
        if (dx || dy) {
            if (t - lastMove > 4.4)
                wake = t;
            lastMove = t;
            if (!drag && std::abs(dx) > 6 * dpi) {
                int sign = dx > 0 ? 1 : -1;
                if (sign != direction) {
                    turns = t - lastTurn < .19 ? turns + 1 : 1;
                    direction = sign;
                    lastTurn = t;
                    if (turns >= 6 && t - actionTime > 2) {
                        play(black_spinFall, 2.2, t);
                        turns = 0;
                    }
                }
            }
        }
        last = p;
        double quiet = t - lastMove;
        double ax = p.x - x, ay = p.y - y;
        double dist = std::hypot(ax, ay);
        double desired = angle;
        if (dist > 6 * s)
            desired = std::atan2(ax, ay / .55);
        if (quiet > .35 && !drag)
            desired = -pi / 4;
        angle =
            std::remainder(angle + std::clamp(std::remainder(desired - angle, tau), -14 * dt, 14 * dt), tau);
        double gap = (drag ? 48 : 36) * s;
        double tx = p.x - gap * std::sin(angle), ty = p.y - gap * .42 * std::cos(angle);
        double marginX = std::min(32 * s, (area.right - area.left) / 2.);
        tx = std::clamp(tx, area.left + marginX, area.right - marginX);
        double marginY = std::min(s, (area.bottom - area.top) / 92.);
        ty = std::clamp(ty, area.top + 80 * marginY, area.bottom - 12 * marginY);
        double speed = std::hypot(tx - x, ty - y) / s;
        double follow = 1 - std::exp(-dt * (drag ? 28 : 15));
        x += (tx - x) * follow;
        y += (ty - y) * follow;
        if (speed < .3) {
            x = tx;
            y = ty;
        }
        Clip clip = black_idle;
        double progress = std::fmod(t / 4, 1.), hz = 60;
        if (drag) {
            clip = black_stretch;
            progress = std::fmod(t / 2.8, 1.);
        } else if (t - actionTime < duration) {
            clip = action;
            progress = (t - actionTime) / duration;
        } else if (t - wake < .32 && speed < 45) {
            clip = black_wake;
            progress = (t - wake) / .32;
        } else if (quiet >= 4.4) {
            clip = black_sleep;
            progress = std::fmod((quiet - 4.4) / 3.6, 1.);
            hz = 10;
        } else if (quiet >= 2.3) {
            clip = black_lieDown;
            progress = (quiet - 2.3) / 2.1;
            hz = 20;
        } else if (quiet >= 1.1) {
            clip = black_sit;
            progress = (quiet - 1.1) / 4;
            hz = 12;
        } else if (speed > 2.5) {
            clip = speed > 20 ? black_run : black_walk;
            phase = std::fmod(phase + dt * (speed > 20 ? 2.27 : 1.39), 1.);
            progress = phase;
        } else if (quiet > .85)
            hz = 15;
        int id = frame(clip, angle, progress) + static_cast<int>(options.coat) * coatOffset;
        cat.show(atlas, id, s / 2, x, y);
        if (drag || t - released < .9) {
            if (drag) {
                vx = std::clamp(.65 * vx + .35 * dx / dt, -1100 * s, 1100 * s);
                vy = std::clamp(.65 * vy + .35 * dy / dt, -1100 * s, 1100 * s);
                ballX = p.x;
                ballY = p.y + 16 * s;
            } else {
                vx *= std::exp(-5 * dt);
                vy *= std::exp(-5 * dt);
                ballX += vx * dt;
                ballY += vy * dt;
            }
            spin = std::fmod(spin + std::hypot(vx, vy) * dt / (tau * 17 * s), 1.);
            int alpha = drag ? 255 : int(255 * std::min(1., (.9 - t + released) * 2));
            yarn.show(atlas, frame(ball, 0, spin), s / 2, ballX, ballY, alpha);
            hz = 60;
        } else
            yarn.hide();
        return std::max(options.interval(), 1 / hz);
    }
};
