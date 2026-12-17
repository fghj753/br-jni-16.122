#pragma once

#include <string>

namespace BR {

// Форматирует целое число с разделителями тысяч: точки между группами по 3 цифры.
// Примеры: 25000000 -> "25.000.000", 1234567 -> "1.234.567", 0 -> "0".
inline std::string FormatWithSeparators(long long value)
{
    if (value < 0) {
        return "-" + FormatWithSeparators(-value);
    }
    std::string digits = std::to_string(value);
    std::string out;
    int count = 0;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
        if (count != 0 && count % 3 == 0) {
            out = '.' + out;
        }
        out = digits[i] + out;
        ++count;
    }
    return out;
}

// Деньги: дробь отбрасывается, выводится вид "25.000.000".
inline std::string FormatMoney(double value)
{
    if (value < 0) {
        return "-" + FormatMoney(-value);
    }
    return FormatWithSeparators(static_cast<long long>(value));
}

// Универсальный конвертер для текстдравов и GUI-текста: цифры с разделителями тысяч.
inline std::string FormatNumber(double value)
{
    if (value < 0) {
        return "-" + FormatNumber(-value);
    }
    const double rounded = (value - static_cast<long long>(value)) >= 0.5
        ? static_cast<double>(static_cast<long long>(value) + 1)
        : static_cast<double>(static_cast<long long>(value));
    return FormatWithSeparators(static_cast<long long>(rounded));
}

} // namespace BR
