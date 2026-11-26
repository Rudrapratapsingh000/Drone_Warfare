#pragma once

#include <chrono>

namespace dw {

class Time {
public:
    static constexpr double FixedStep = 1.0 / 60.0;
    static constexpr double MaxFrameDelta = 0.05;

    Time();

    void Reset();
    double Tick();

    double FrameDelta() const { return frameDelta_; }
    double TotalElapsed() const { return totalElapsed_; }
    double SmoothedFps() const { return smoothedFps_; }
    double SmoothedFrameMs() const { return smoothedFrameMs_; }

    void AddAccumulator(double dt) { accumulator_ += dt; }
    bool ConsumeFixedStep();
    double InterpolationAlpha() const { return accumulator_ / FixedStep; }

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point lastTime_;
    double frameDelta_ = 0.0;
    double totalElapsed_ = 0.0;
    double accumulator_ = 0.0;
    double smoothedFps_ = 60.0;
    double smoothedFrameMs_ = 16.67;
};

} // namespace dw
