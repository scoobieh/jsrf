#include "Crc32.hpp"

#include <array>

namespace jsrf::port {
namespace {
std::array<std::uint32_t, 256> MakeTable() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (unsigned j = 0; j < 8; ++j)
            c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
        table[i] = c;
    }
    return table;
}
const auto kTable = MakeTable();
} // namespace

void Crc32Stream::Update(const std::uint8_t* data, std::size_t size) noexcept {
    for (std::size_t i = 0; i < size; ++i)
        m_state = kTable[(m_state ^ data[i]) & 0xff] ^ (m_state >> 8);
}
std::uint32_t Crc32(const std::uint8_t* data, std::size_t size) noexcept {
    Crc32Stream stream;
    stream.Update(data, size);
    return stream.Value();
}
} // namespace jsrf::port
