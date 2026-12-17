#include "../text_encoding.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>
int main() {
    const std::string text = u8"Привет, мир! Ёж №1";
    const std::string cp = std::string("\xCF\xF0\xE8\xE2\xE5\xF2, \xEC\xE8\xF0! \xA8\xE6 \xB9" "1");
    assert(TextEncoding::IsValidUtf8(text.data(), text.size()));
    assert(!TextEncoding::IsValidUtf8(cp.data(),cp.size()));
    assert(TextEncoding::ToUtf8(cp.data(), cp.size()) == text);
    assert(TextEncoding::ToUtf8(text.data(), text.size()) == text);
    assert(TextEncoding::ToCp1251(text.data(), text.size()) == cp);
    assert(TextEncoding::ToCp1251(cp.data(), cp.size()) == cp);
    assert(TextEncoding::Utf8PrefixBytes(text, 1) == 0);
    assert(TextEncoding::Utf8PrefixBytes(text, 2) == 2);
    assert(TextEncoding::Utf8PrefixBytes(text, 3) == 2);
    assert(TextEncoding::Utf8PrefixBytes(text, 255) == text.size());
    assert(TextEncoding::ToCp1251(u8"🌈", sizeof(u8"🌈") - 1) == "?");
    assert(!TextEncoding::IsValidUtf8("\xC0\xAF",2));
    assert(!TextEncoding::IsValidUtf8("\xED\xA0\x80",3));
    assert(!TextEncoding::IsValidUtf8("\xF4\x90\x80\x80",4));
    
    const std::string longTitle(200, '\xD0');
    (void)longTitle;
    std::string repeated;
    for (int i = 0; i < 200; ++i) repeated += u8"Я";
    assert(TextEncoding::Utf8PrefixBytes(repeated,255) == 254);
    std::cout << "encoding conversion tests OK\n";
}
