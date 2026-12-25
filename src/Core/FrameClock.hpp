#pragma once

#include <cstdint>

namespace jsrf::port {
class FrameClock {
public:
    struct AdvanceResult {
        std::uint32_t steps = 0;
        double alpha = 0.0;
        double simulatedSeconds = 0.0;
    };
    explicit FrameClock(double fixedStepSeconds = 1.0 / 60.0, double maxElapsedSeconds = 0.25);
    AdvanceResult Advance(double elapsedSeconds) noexcept;
    void Reset() noexcept;
    double FixedStep() const noexcept { return m_fixedStep; }
private:
    double m_fixedStep;
    double m_maxElapsed;
    double m_accumulator = 0.0;
    std::uint32_t m_maxSteps;
};
} // namespace jsrf::port
