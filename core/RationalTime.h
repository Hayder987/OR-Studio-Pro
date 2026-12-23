#pragma once

#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace orstudio {

// Rational tick timebase: 60000 ticks/second.
// Divides evenly into 24, 25, 30, 50, 60 fps and represents 29.97/59.94 accurately.
struct RationalTime {
    static constexpr int64_t kTicksPerSecond = 60000;

    int64_t ticks = 0;

    constexpr RationalTime() = default;
    constexpr explicit RationalTime(int64_t t) : ticks(t) {}

    static constexpr RationalTime fromSeconds(double seconds) {
        return RationalTime(static_cast<int64_t>(std::llround(seconds * static_cast<double>(kTicksPerSecond))));
    }

    static constexpr RationalTime fromMilliseconds(int64_t ms) {
        return RationalTime((ms * kTicksPerSecond) / 1000);
    }

    static RationalTime fromFrames(int64_t frame, int fpsNum, int fpsDen) {
        if (fpsNum <= 0 || fpsDen <= 0) {
            return RationalTime(0);
        }
        const long double num = static_cast<long double>(frame) * kTicksPerSecond * fpsDen;
        return RationalTime(static_cast<int64_t>(std::llround(num / static_cast<long double>(fpsNum))));
    }

    constexpr double toSeconds() const {
        return static_cast<double>(ticks) / static_cast<double>(kTicksPerSecond);
    }

    constexpr int64_t toMilliseconds() const {
        return (ticks * 1000) / kTicksPerSecond;
    }

    int64_t toFrames(int fpsNum, int fpsDen) const {
        if (fpsNum <= 0 || fpsDen <= 0) {
            return 0;
        }
        const long double num = static_cast<long double>(ticks) * fpsNum;
        const long double den = static_cast<long double>(kTicksPerSecond) * fpsDen;
        return static_cast<int64_t>(std::llround(num / den));
    }

    static QString formatTimecode(int64_t ticks, int fpsNum = 30, int fpsDen = 1) {
        const int64_t clamped = std::max<int64_t>(0, ticks);
        const int64_t totalSeconds = clamped / kTicksPerSecond;
        const int64_t remTicks = clamped % kTicksPerSecond;
        const double fps = (fpsNum > 0 && fpsDen > 0) ? (static_cast<double>(fpsNum) / fpsDen) : 30.0;
        const int nominalFps = std::max(1, static_cast<int>(std::llround(fps)));
        const int frame = std::min(
            nominalFps - 1,
            static_cast<int>((remTicks * static_cast<int64_t>(nominalFps)) / kTicksPerSecond)
        );
        const int64_t hours = totalSeconds / 3600;
        const int64_t mins = (totalSeconds % 3600) / 60;
        const int64_t secs = totalSeconds % 60;
        return QStringLiteral("%1:%2:%3:%4")
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(mins, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'))
            .arg(frame, 2, 10, QLatin1Char('0'));
    }

    static QString formatShort(int64_t ticks) {
        const int64_t totalSeconds = std::max<int64_t>(0, ticks) / kTicksPerSecond;
        const int64_t hours = totalSeconds / 3600;
        const int64_t mins = (totalSeconds % 3600) / 60;
        const int64_t secs = totalSeconds % 60;
        if (hours > 0) {
            return QStringLiteral("%1:%2:%3")
                .arg(hours, 2, 10, QLatin1Char('0'))
                .arg(mins, 2, 10, QLatin1Char('0'))
                .arg(secs, 2, 10, QLatin1Char('0'));
        }
        return QStringLiteral("%1:%2")
            .arg(mins, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }

    constexpr RationalTime operator+(RationalTime rhs) const { return RationalTime(ticks + rhs.ticks); }
    constexpr RationalTime operator-(RationalTime rhs) const { return RationalTime(ticks - rhs.ticks); }
    constexpr bool operator==(const RationalTime&) const = default;
    constexpr auto operator<=>(const RationalTime&) const = default;
};

} // namespace orstudio
