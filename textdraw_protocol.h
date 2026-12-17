// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "text_encoding.h"

namespace TextDrawProtocol {
inline constexpr std::size_t SampStructSize = 63;
inline constexpr std::size_t ClientStructSize = 65;
inline constexpr std::size_t ModelOffset = 41;
inline constexpr std::size_t MaxTextBytes = 799; 
inline constexpr std::uint16_t PoolCapacity = 4096;

inline std::uint16_t ReadU16(const std::uint8_t* p) {
    return std::uint16_t(p[0]) | (std::uint16_t(p[1]) << 8);
}
inline void WriteU16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
}
inline bool ValidInput(const std::uint8_t* input, std::uint32_t bits, std::size_t minBytes) {
    return input && (bits & 7u) == 0u && std::size_t(bits / 8u) >= minBytes;
}

inline bool Show(const std::uint8_t* input, std::uint32_t bits,
                 std::vector<std::uint8_t>& out) {
    out.clear();
    constexpr std::size_t prefix = 2 + SampStructSize + 2;
    if (!ValidInput(input, bits, prefix) || ReadU16(input) >= PoolCapacity) return false;
    const auto length = ReadU16(input + 2 + SampStructSize);
    if (std::size_t(length) != std::size_t(bits / 8u) - prefix) return false;
    const auto kept = std::size_t(length) > MaxTextBytes ? MaxTextBytes : std::size_t(length);
    out.reserve(2 + ClientStructSize + 2 + kept);
    out.insert(out.end(), input, input + 2 + ModelOffset + 2);
    out.push_back(0); // zero-extend the model's upper 16 bits
    out.push_back(0);
    out.insert(out.end(), input + 2 + ModelOffset + 2, input + 2 + SampStructSize);
    WriteU16(out, static_cast<std::uint16_t>(kept));
    // Текстовые буквы: конверт в UTF-8, чтобы вместо символов были русские буквы.
    const std::string text = TextEncoding::ToUtf8(
        reinterpret_cast<const char*>(input + prefix), kept);
    out.insert(out.end(), text.begin(), text.end());
    return true;
}
inline bool Edit(const std::uint8_t* input, std::uint32_t bits,
                 std::vector<std::uint8_t>& out) {
    out.clear();
    if (!ValidInput(input, bits, 4) || ReadU16(input) >= PoolCapacity) return false;
    const auto length = ReadU16(input + 2);
    if (std::size_t(length) != std::size_t(bits / 8u) - 4) return false;
    const auto kept = std::size_t(length) > MaxTextBytes ? MaxTextBytes : std::size_t(length);
    out.reserve(4 + kept);
    WriteU16(out, ReadU16(input));
    WriteU16(out, static_cast<std::uint16_t>(kept));
    out.insert(out.end(), input + 4, input + 4 + kept);
    return true;
}
inline bool Hide(const std::uint8_t* input, std::uint32_t bits,
                 std::vector<std::uint8_t>& out) {
    out.clear();
    if (!ValidInput(input, bits, 2) || bits != 16 || ReadU16(input) >= PoolCapacity) return false;
    out.assign(input, input + 2);
    return true;
}
inline bool Select(const std::uint8_t* input, std::uint32_t bits,
                   std::vector<std::uint8_t>& out) {
    out.clear();
    if (!input || (bits != 33 && bits != 40)) return false;
    out.resize(5);
    if (bits == 40) {
        out[0] = input[0] ? 1 : 0;
        for (std::size_t i = 0; i < 4; ++i) out[i + 1] = input[i + 1];
    } else {
        // RakNet writes bool as the MSB, followed by the 32-bit colour at bit 1.
        out[0] = (input[0] & 0x80u) ? 1 : 0;
        for (std::size_t i = 0; i < 4; ++i)
            out[i + 1] = static_cast<std::uint8_t>((input[i] << 1) | (input[i + 1] >> 7));
    }
    return true;
}
} 

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist
