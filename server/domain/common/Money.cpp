#include "domain/common/Money.h"

#include <limits>
#include <stdexcept>

namespace dcms {

std::string formatDc(MinorUnits amount)
{
    const bool negative = amount < 0;
    const unsigned long long absolute =
        negative ? static_cast<unsigned long long>(-(amount + 1)) + 1ULL
                 : static_cast<unsigned long long>(amount);
    std::string result = std::to_string(absolute / kMinorUnitsPerDc);
    const auto fraction = absolute % kMinorUnitsPerDc;
    if (fraction != 0)
    {
        result += '.';
        result += static_cast<char>('0' + fraction / 10);
        result += static_cast<char>('0' + fraction % 10);
    }
    return negative ? "-" + result : result;
}

bool parseDc(const std::string& text, MinorUnits& out)
{
    if (text.empty())
        return false;

    std::size_t index = 0;
    bool negative = false;
    if (text[0] == '-')
    {
        negative = true;
        index = 1;
    }
    if (index >= text.size())
        return false;

    unsigned long long whole = 0;
    bool sawDigit = false;
    for (; index < text.size() && text[index] != '.'; ++index)
    {
        const char c = text[index];
        if (c < '0' || c > '9')
            return false;
        sawDigit = true;
        const unsigned digit = static_cast<unsigned>(c - '0');
        if (whole > (18446744073709551615ULL - digit) / 10ULL)
            return false;
        whole = whole * 10 + digit;
    }
    if (!sawDigit)
        return false;

    unsigned fraction = 0;
    if (index < text.size())
    {
        ++index;
        int digits = 0;
        for (; index < text.size(); ++index)
        {
            const char c = text[index];
            if (c < '0' || c > '9' || digits == 2)
                return false;
            fraction = fraction * 10 + static_cast<unsigned>(c - '0');
            ++digits;
        }
        if (digits == 0)
            return false;
        if (digits == 1)
            fraction *= 10;
    }

    const unsigned long long maximumMagnitude =
        negative ? 9223372036854775808ULL : 9223372036854775807ULL;
    if (whole > maximumMagnitude / kMinorUnitsPerDc)
        return false;
    const unsigned long long magnitude =
        whole * kMinorUnitsPerDc + fraction;
    if (magnitude > maximumMagnitude)
        return false;

    if (!negative)
    {
        out = static_cast<MinorUnits>(magnitude);
        return true;
    }
    if (magnitude == 9223372036854775808ULL)
        out = std::numeric_limits<MinorUnits>::min();
    else
        out = -static_cast<MinorUnits>(magnitude);
    return true;
}

}  // namespace dcms
