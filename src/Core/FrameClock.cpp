#include "FrameClock.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace jsrf::port {
FrameClock::FrameClock(double fixedStepSeconds, double maxElapsedSeconds)
    : m_fixedStep(fixedStepSeconds), m_maxElapsed(maxElapsedSeconds), m_maxSteps(0) {
    if (!std::isfinite(fixedStepSeconds) || fixedStepSeconds <= 0.0)
        throw std::invalid_argument("Fixed step must be positive");
    if (!std::isfinite(maxElapsedSeconds) || maxElapsedSeconds < 0.0)
        throw std::invalid_argument("Max elapsed must be nonnegative");
    m_maxSteps = static_cast<std::uint32_t>(std::ceil(maxElapsedSeconds / fixedStepSeconds)) + 1;
}

FrameClock::AdvanceResult FrameClock::Advance(double elapsedSeconds) noexcept {
    AdvanceResult result;
    if (!std::isfinite(elapsedSeconds) || elapsedSeconds < 0.0) elapsedSeconds = 0.0;
    elapsedSeconds = std::min(elapsedSeconds, m_maxElapsed);
    m_accumulator += elapsedSeconds;
    while (m_accumulator >= m_fixedStep && result.steps < m_maxSteps) {
        m_accumulator -= m_fixedStep;
        ++result.steps;
    }
    if (result.steps == m_maxSteps) m_accumulator = 0.0;
    result.simulatedSeconds = static_cast<double>(result.steps) * m_fixedStep;
    result.alpha = m_accumulator / m_fixedStep;
    return result;
}

void FrameClock::Reset() noexcept { m_accumulator = 0.0; }
} // namespace jsrf::port
