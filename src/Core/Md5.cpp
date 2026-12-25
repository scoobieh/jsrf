#include "Md5.hpp"

#include <cstring>
#include <stdexcept>

namespace jsrf::port {
namespace {
constexpr std::uint32_t k[64] = {
    0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
    0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
    0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
    0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
    0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
    0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
    0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
    0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391
};
constexpr unsigned s[64] = {
    7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
    5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
    4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
    6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
};
std::uint32_t RotateLeft(std::uint32_t x, unsigned n) noexcept {
    return (x << n) | (x >> (32 - n));
}
} // namespace

void Md5::Transform(const std::uint8_t block[64]) noexcept {
    std::uint32_t m[16];
    for (unsigned i = 0; i < 16; ++i) {
        m[i] = std::uint32_t(block[i * 4]) | (std::uint32_t(block[i * 4 + 1]) << 8) |
               (std::uint32_t(block[i * 4 + 2]) << 16) | (std::uint32_t(block[i * 4 + 3]) << 24);
    }
    auto a = m_state[0]; auto b = m_state[1]; auto c = m_state[2]; auto d = m_state[3];
    for (unsigned i = 0; i < 64; ++i) {
        std::uint32_t f;
        unsigned g;
        if (i < 16) { f = (b & c) | (~b & d); g = i; }
        else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
        else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
        else { f = c ^ (b | ~d); g = (7 * i) % 16; }
        const auto previousD = d;
        d = c;
        c = b;
        b = b + RotateLeft(a + f + k[i] + m[g], s[i]);
        a = previousD;
    }
    m_state[0] += a; m_state[1] += b; m_state[2] += c; m_state[3] += d;
}

void Md5::Update(const std::uint8_t* data, std::size_t size) {
    if (m_finished) throw std::logic_error("MD5 update after finish");
    if (size != 0 && data == nullptr) throw std::invalid_argument("Null MD5 input");
    // Derive the pre-update offset before advancing the total byte count.
    const std::size_t offsetBefore = static_cast<std::size_t>(m_bytes % 64);
    m_bytes += static_cast<std::uint64_t>(size);
    std::size_t offset = offsetBefore;
    while (size != 0) {
        const std::size_t count = (size < 64 - offset) ? size : 64 - offset;
        if (count != 0) std::memcpy(m_buffer.data() + offset, data, count);
        offset += count;
        data += count;
        size -= count;
        if (offset == 64) { Transform(m_buffer.data()); offset = 0; }
    }
}

std::string Md5::Finish() {
    if (m_finished) throw std::logic_error("MD5 already finished");
    const std::uint64_t bitLength = m_bytes * 8;
    const std::size_t offset = static_cast<std::size_t>(m_bytes % 64);
    const std::size_t paddingSize = (offset < 56) ? (56 - offset) : (120 - offset);
    std::array<std::uint8_t, 128> padding{};
    padding[0] = 0x80;
    for (unsigned i = 0; i < 8; ++i)
        padding[paddingSize + i] = static_cast<std::uint8_t>(bitLength >> (8 * i));
    Update(padding.data(), paddingSize + 8);
    m_finished = true;
    static constexpr char hex[] = "0123456789abcdef";
    std::string result(32, '0');
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            const auto value = static_cast<std::uint8_t>(m_state[i] >> (8 * j));
            result[(i * 4 + j) * 2] = hex[value >> 4];
            result[(i * 4 + j) * 2 + 1] = hex[value & 15];
        }
    }
    return result;
}
} // namespace jsrf::port
