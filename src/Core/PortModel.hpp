#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace jsrf::port {

inline constexpr char kUpstreamCommit[] = "09ccc653586fe4a2ccb9e53333fd00e8bcbeb326";
inline constexpr char kUpstreamShortCommit[] = "09ccc65";
inline constexpr char kExpectedExecutableMd5[] = "f4e366bfdceee551a09f42219c90d84e";
inline constexpr char kVersion[] = "0.1.0";

enum class Page : int { Overview = 0, Assets, Input, Roadmap, Count };
Page AdvancePage(Page page, int direction) noexcept;
const char* PageName(Page page) noexcept;

// Values match Windows.Gaming.Input.GamepadButtons.
namespace buttons {
inline constexpr std::uint32_t DPadUp = 0x1;
inline constexpr std::uint32_t DPadDown = 0x2;
inline constexpr std::uint32_t DPadLeft = 0x4;
inline constexpr std::uint32_t DPadRight = 0x8;
inline constexpr std::uint32_t Menu = 0x10;
inline constexpr std::uint32_t View = 0x20;
inline constexpr std::uint32_t LeftThumbstick = 0x40;
inline constexpr std::uint32_t RightThumbstick = 0x80;
inline constexpr std::uint32_t LeftShoulder = 0x100;
inline constexpr std::uint32_t RightShoulder = 0x200;
inline constexpr std::uint32_t A = 0x1000;
inline constexpr std::uint32_t B = 0x2000;
inline constexpr std::uint32_t X = 0x4000;
inline constexpr std::uint32_t Y = 0x8000;
}

struct Stick {
    float x = 0.0f;
    float y = 0.0f;
};
Stick NormalizeStick(float x, float y, float deadzone = 0.20f) noexcept;

struct GamepadSnapshot {
    bool connected = false;
    std::uint32_t buttons = 0;
    Stick left;
    Stick right;
    float leftTrigger = 0.0f;
    float rightTrigger = 0.0f;
};

enum class KeyCode { Unknown, Refresh, Next, Previous, Details };
struct InputActions {
    int pageDelta = 0;
    bool refreshAssets = false;
    bool toggleDetails = false;
};

class InputMapper {
public:
    InputActions Poll(const GamepadSnapshot& sample) noexcept;
    static InputActions FromKey(KeyCode key) noexcept;
    void Reset() noexcept;
private:
    std::uint32_t m_previous = 0;
};

enum class ScanState { NotStarted, Running, Complete, Error };
enum class ExecutableState { Unknown, Missing, Match, Mismatch, TooLarge, Error };
enum class ManifestState { Unknown, NotSupplied, Invalid, Validating, Valid, Partial, Error };
struct AssetReport {
    ScanState state = ScanState::NotStarted;
    ExecutableState executable = ExecutableState::Unknown;
    std::string observedMd5;
    std::uint64_t executableBytes = 0;
    std::size_t rootItemCount = 0;
    std::string message;
    ManifestState manifest = ManifestState::Unknown;
    std::size_t manifestEntries = 0;
    std::size_t manifestValidated = 0;
    std::size_t manifestMissing = 0;
    std::size_t manifestMismatch = 0;
    std::size_t manifestErrors = 0;
    std::string manifestMessage;
    std::string currentAsset;
    // Identity/validation checks only; this never enables gameplay.
    bool gameplayReady = false;
};
const char* DescribeExecutable(ExecutableState state) noexcept;
const char* DescribeManifest(ManifestState state) noexcept;

struct UiSnapshot {
    Page page = Page::Overview;
    bool details = false;
    GamepadSnapshot gamepad;
    AssetReport assets;
    std::wstring assetPath;
    unsigned width = 1920;
    unsigned height = 1080;
    double framesPerSecond = 0.0;
    std::wstring lastError;
};

} // namespace jsrf::port
