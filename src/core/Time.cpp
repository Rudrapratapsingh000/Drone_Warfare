#include "core/Time.hpp"

#include <algorithm>

namespace dw {

Time::Time() : lastTime_(Clock::now()) {}

void Time::Reset() {
    lastTime_ = Clock::now();
    frameDelta_ = 0.0;
    accumulator_ = 0.0;
}

double Time::Tick() {
    const auto now = Clock::now();
    const std::chrono::duration<double> diff = now - lastTime_;
    lastTime_ = now;

    const double rawDt = std::max(0.0, diff.count());
    frameDelta_ = std::min(rawDt, MaxFrameDelta);
    totalElapsed_ += frameDelta_;

    if (rawDt > 0.0001) {
        const double instMs = rawDt * 1000.0;
        const double instFps = 1.0 / rawDt;
        smoothedFrameMs_ = smoothedFrameMs_ * 0.92 + instMs * 0.08;
        smoothedFps_ = smoothedFps_ * 0.92 + instFps * 0.08;
    }

    return frameDelta_;
}

bool Time::ConsumeFixedStep() {
    if (accumulator_ >= FixedStep) {
        accumulator_ -= FixedStep;
        return true;
    }
    return false;
}

} // namespace dw
