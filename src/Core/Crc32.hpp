#pragma once

#include <cstddef>
#include <cstdint>

namespace jsrf::port {
std::uint32_t Crc32(const std::uint8_t* data, std::size_t size) noexcept;
class Crc32Stream {
public:
    void Update(const std::uint8_t* data, std::size_t size) noexcept;
    std::uint32_t Value() const noexcept { return m_state ^ 0xffffffffu; }
private:
    std::uint32_t m_state = 0xffffffffu;
};
} // namespace jsrf::port
