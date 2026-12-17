#pragma once
#include <cstddef>
#include <string>

namespace TextEncoding {

bool IsValidUtf8(const char* data, size_t length);

std::string ToUtf8(const char* data, size_t length);

std::string ToCp1251(const char* data, size_t length);

size_t Utf8PrefixBytes(const std::string& utf8, size_t maxBytes);
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist