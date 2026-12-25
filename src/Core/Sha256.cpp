#include "Sha256.hpp"

#include <cstring>
#include <stdexcept>

namespace jsrf::port {
namespace {
constexpr std::uint32_t k[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
std::uint32_t RotRight(std::uint32_t x, unsigned n) noexcept { return (x >> n) | (x << (32 - n)); }
} // namespace

void Sha256::Transform(const std::uint8_t block[64]) noexcept {
    std::uint32_t w[64];
    for (unsigned i = 0; i < 16; ++i) {
        w[i] = (std::uint32_t(block[i * 4]) << 24) | (std::uint32_t(block[i * 4 + 1]) << 16) |
               (std::uint32_t(block[i * 4 + 2]) << 8) | std::uint32_t(block[i * 4 + 3]);
    }
    for (unsigned i = 16; i < 64; ++i) {
        const auto s0 = RotRight(w[i - 15], 7) ^ RotRight(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const auto s1 = RotRight(w[i - 2], 17) ^ RotRight(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    auto a = m_state[0]; auto b = m_state[1]; auto c = m_state[2]; auto d = m_state[3];
    auto e = m_state[4]; auto f = m_state[5]; auto g = m_state[6]; auto h = m_state[7];
    for (unsigned i = 0; i < 64; ++i) {
        const auto S1 = RotRight(e, 6) ^ RotRight(e, 11) ^ RotRight(e, 25);
        const auto ch = (e & f) ^ (~e & g);
        const auto temp1 = h + S1 + ch + k[i] + w[i];
        const auto S0 = RotRight(a, 2) ^ RotRight(a, 13) ^ RotRight(a, 22);
        const auto maj = (a & b) ^ (a & c) ^ (b & c);
        const auto temp2 = S0 + maj;
        h = g; g = f; f = e; e = d + temp1;
        d = c; c = b; b = a; a = temp1 + temp2;
    }
    m_state[0] += a; m_state[1] += b; m_state[2] += c; m_state[3] += d;
    m_state[4] += e; m_state[5] += f; m_state[6] += g; m_state[7] += h;
}

void Sha256::Update(const std::uint8_t* data, std::size_t size) {
    if (m_finished) throw std::logic_error("SHA-256 update after finish");
    if (size != 0 && data == nullptr) throw std::invalid_argument("Null SHA-256 input");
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

std::string Sha256::Finish() {
    if (m_finished) throw std::logic_error("SHA-256 already finished");
    const std::uint64_t bitLength = m_bytes * 8;
    const std::size_t offset = static_cast<std::size_t>(m_bytes % 64);
    const std::size_t paddingSize = (offset < 56) ? (56 - offset) : (120 - offset);
    std::array<std::uint8_t, 128> padding{};
    padding[0] = 0x80;
    for (unsigned i = 0; i < 8; ++i)
        padding[paddingSize + i] = static_cast<std::uint8_t>(bitLength >> (8 * (7 - i)));
    Update(padding.data(), paddingSize + 8);
    m_finished = true;
    static constexpr char hex[] = "0123456789abcdef";
    std::string result(64, '0');
    for (unsigned i = 0; i < 8; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            const auto value = static_cast<std::uint8_t>(m_state[i] >> (8 * (3 - j)));
            result[(i * 4 + j) * 2] = hex[value >> 4];
            result[(i * 4 + j) * 2 + 1] = hex[value & 15];
        }
    }
    return result;
}
} // namespace jsrf::port
