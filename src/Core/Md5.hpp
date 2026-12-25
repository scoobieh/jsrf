#pragma once

// Streaming MD5 for matching the upstream game's identification hash ONLY.
// MD5 is not used for security, authentication, or integrity protection.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace jsrf::port {
class Md5 {
public:
    void Update(const std::uint8_t* data, std::size_t size);
    std::string Finish();
    std::uint64_t BytesProcessed() const noexcept { return m_bytes; }
private:
    void Transform(const std::uint8_t block[64]) noexcept;
    std::array<std::uint32_t, 4> m_state{{0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u}};
    std::array<std::uint8_t, 64> m_buffer{};
    std::uint64_t m_bytes = 0;
    bool m_finished = false;
};
} // namespace jsrf::port
