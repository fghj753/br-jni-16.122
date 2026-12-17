// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#include "text_encoding.h"
#include <cstdint>

namespace {
const uint16_t kCp1251Upper[128] = {
    0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
    0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
    0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0xFFFD, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
    0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
    0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
    0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
    0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457,
    0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
    0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
    0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
    0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
    0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
    0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
    0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
    0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F
};


bool DecodeUtf8(const unsigned char* bytes, size_t length, size_t& offset, uint32_t& value)
{
    if (offset >= length) return false;
    const unsigned char first = bytes[offset];
    if (first < 0x80) { value = first; ++offset; return true; }
    size_t count = 0;
    if (first >= 0xC2 && first <= 0xDF) { count = 2; value = first & 0x1F; }
    else if (first >= 0xE0 && first <= 0xEF) { count = 3; value = first & 0x0F; }
    else if (first >= 0xF0 && first <= 0xF4) { count = 4; value = first & 0x07; }
    else return false;
    if (count > length - offset) return false;
    for (size_t i = 1; i < count; ++i) {
        const unsigned char next = bytes[offset + i];
        if ((next & 0xC0) != 0x80) return false;
        value = (value << 6) | (next & 0x3F);
    }
    if ((count == 2 && value < 0x80) ||
        (count == 3 && value < 0x800) ||
        (count == 4 && value < 0x10000) ||
        (value >= 0xD800 && value <= 0xDFFF) || value > 0x10FFFF) return false;
    offset += count;
    return true;
}

void AppendUtf8(std::string& out, uint32_t value)
{
    if (value < 0x80) out.push_back(static_cast<char>(value));
    else if (value < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (value >> 6)));
        out.push_back(static_cast<char>(0x80 | (value & 0x3F)));
    } else if (value < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (value >> 12)));
        out.push_back(static_cast<char>(0x80 | ((value >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (value & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (value >> 18)));
        out.push_back(static_cast<char>(0x80 | ((value >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((value >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (value & 0x3F)));
    }
}

char ToCp1251Byte(uint32_t code)
{
    if (code < 0x80) return static_cast<char>(code);
    for (size_t i = 0; i < 128; ++i) {
        if (kCp1251Upper[i] == code && code != 0xFFFD)
            return static_cast<char>(0x80 + i);
    }
    return '?';
}
}

namespace TextEncoding {
bool IsValidUtf8(const char* data, size_t length)
{
    if (!data && length) return false;
    const auto* bytes = reinterpret_cast<const unsigned char*>(data);
    for (size_t i = 0; i < length;) {
        uint32_t code = 0;
        if (!DecodeUtf8(bytes, length, i, code)) return false;
    }
    return true;
}

std::string ToUtf8(const char* data, size_t length)
{
    if (!data || !length) return {};
    if (IsValidUtf8(data, length)) return std::string(data, length);
    std::string converted;
    converted.reserve(length * 3);
    for (size_t i = 0; i < length; ++i) {
        const unsigned char b = static_cast<unsigned char>(data[i]);
        AppendUtf8(converted, b < 0x80 ? b : kCp1251Upper[b - 0x80]);
    }
    return converted;
}

std::string ToCp1251(const char* data, size_t length)
{
    if (!data || !length) return {};
    
    
    if (!IsValidUtf8(data, length)) return std::string(data, length);
    std::string converted;
    converted.reserve(length);
    const auto* bytes = reinterpret_cast<const unsigned char*>(data);
    for (size_t i = 0; i < length;) {
        uint32_t code = 0;
        if (!DecodeUtf8(bytes, length, i, code)) return {};
        converted.push_back(ToCp1251Byte(code));
    }
    return converted;
}

size_t Utf8PrefixBytes(const std::string& utf8, size_t maxBytes)
{
    const auto* bytes = reinterpret_cast<const unsigned char*>(utf8.data());
    size_t i = 0, last = 0;
    while (i < utf8.size() && i < maxBytes) {
        uint32_t code = 0;
        if (!DecodeUtf8(bytes, utf8.size(), i, code) || i > maxBytes) break;
        last = i;
    }
    return last;
}
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist