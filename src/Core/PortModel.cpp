#include "PortModel.hpp"

#include <algorithm>
#include <cmath>

namespace jsrf::port {

Page AdvancePage(Page page, int direction) noexcept {
    const int count = static_cast<int>(Page::Count);
    const int current = static_cast<int>(page);
    return static_cast<Page>(((current + direction) % count + count) % count);
}

const char* PageName(Page page) noexcept {
    switch (page) {
        case Page::Overview: return "OVERVIEW";
        case Page::Assets: return "ASSETS";
        case Page::Input: return "INPUT";
        case Page::Roadmap: return "PORT STATUS";
        default: return "OVERVIEW";
    }
}

Stick NormalizeStick(float x, float y, float deadzone) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(deadzone)) return {};
    deadzone = std::clamp(deadzone, 0.0f, 0.99f);
    const float length = std::sqrt(x * x + y * y);
    if (length <= deadzone) return {};
    const float magnitude = std::min(1.0f, (length - deadzone) / (1.0f - deadzone));
    return {std::clamp(x / length, -1.0f, 1.0f) * magnitude,
            std::clamp(y / length, -1.0f, 1.0f) * magnitude};
}

InputActions InputMapper::Poll(const GamepadSnapshot& sample) noexcept {
    if (!sample.connected) {
        Reset();
        return {};
    }
    const std::uint32_t pressed = sample.buttons & ~m_previous;
    m_previous = sample.buttons;
    InputActions actions;
    // Back takes precedence if opposing navigation buttons arrive in one poll.
    if (pressed & (buttons::B | buttons::DPadLeft | buttons::DPadUp))
        actions.pageDelta = -1;
    else if (pressed & (buttons::X | buttons::View | buttons::DPadRight | buttons::DPadDown))
        actions.pageDelta = 1;
    actions.refreshAssets = (pressed & buttons::A) != 0;
    actions.toggleDetails = (pressed & (buttons::Y | buttons::Menu)) != 0;
    return actions;
}

InputActions InputMapper::FromKey(KeyCode key) noexcept {
    switch (key) {
        case KeyCode::Refresh: return {0, true, false};
        case KeyCode::Next: return {1, false, false};
        case KeyCode::Previous: return {-1, false, false};
        case KeyCode::Details: return {0, false, true};
        default: return {};
    }
}

void InputMapper::Reset() noexcept {
    m_previous = 0;
}

const char* DescribeExecutable(ExecutableState state) noexcept {
    switch (state) {
        case ExecutableState::Missing: return "Not supplied";
        case ExecutableState::Match: return "Expected US executable identified";
        case ExecutableState::Mismatch: return "Different executable / region";
        case ExecutableState::TooLarge: return "File exceeds the 64 MiB check limit";
        case ExecutableState::Error: return "Could not read file";
        default: return "Not checked";
    }
}

const char* DescribeManifest(ManifestState state) noexcept {
    switch (state) {
        case ManifestState::NotSupplied: return "Asset manifest not supplied";
        case ManifestState::Invalid: return "Asset manifest invalid";
        case ManifestState::Validating: return "Validating asset manifest";
        case ManifestState::Valid: return "All listed assets matched";
        case ManifestState::Partial: return "Some listed assets failed validation";
        case ManifestState::Error: return "Asset manifest check error";
        default: return "Asset manifest not checked";
    }
}

} // namespace jsrf::port
