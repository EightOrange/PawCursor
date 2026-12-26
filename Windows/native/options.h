#pragma once

#include <istream>
#include <ostream>
#include <string>

enum class Coat {
    Black,
    Orange,
    Silver
};

struct Options {
    Coat coat = Coat::Black;
    int size = 78;
    bool keepPointer = false;
    bool lowPower = false;

    double interval() const { return 1.0 / (lowPower ? 30 : 60); }

    // 已有文件损坏时，保守地保留系统指针。首次启动仍使用经典红点。
    static Options read(std::istream& in) {
        Options result, safe;
        safe.keepPointer = true;
        std::string name;
        int size, keep, eco;
        in.width(12);
        if (!(in >> name >> size >> keep >> eco))
            return safe;
        if (!(in >> std::ws).eof() || in.bad())
            return safe;
        if (size != 55 && size != 78 && size != 116)
            return safe;
        if ((keep != 0 && keep != 1) || (eco != 0 && eco != 1))
            return safe;
        if (name == "orange")
            result.coat = Coat::Orange;
        else if (name == "silver")
            result.coat = Coat::Silver;
        else if (name != "black")
            return safe;
        result.size = size;
        result.keepPointer = keep != 0;
        result.lowPower = eco != 0;
        return result;
    }

    void write(std::ostream& out) const {
        const char* name = coat == Coat::Orange ? "orange" : coat == Coat::Silver ? "silver" : "black";
        out << name << '\n' << size << '\n' << keepPointer << '\n' << lowPower << '\n';
    }
};

enum class PointerMode {
    System,
    Dot,
    Hidden
};

inline PointerMode pointerMode(bool paused, bool preserve, bool dragging) {
    if (paused || preserve)
        return PointerMode::System;
    return dragging ? PointerMode::Hidden : PointerMode::Dot;
}
