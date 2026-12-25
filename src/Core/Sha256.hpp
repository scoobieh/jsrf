#pragma once

// Streaming SHA-256 for user-supplied asset manifest validation.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace jsrf::port {
class Sha256 {
public:
    void Update(const std::uint8_t* data, std::size_t size);
    std::string Finish();
    std::uint64_t BytesProcessed() const noexcept { return m_bytes; }
private:
    void Transform(const std::uint8_t block[64]) noexcept;
    std::array<std::uint32_t, 8> m_state{{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                          0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u}};
    std::array<std::uint8_t, 64> m_buffer{};
    std::uint64_t m_bytes = 0;
    bool m_finished = false;
};
} // namespace jsrf::port
