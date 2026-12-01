#include <cstddef>
#include <cstdint>
#include <string>

#include "domain/common/Money.h"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size)
{
    const std::string input(reinterpret_cast<const char*>(data), size);
    dcms::MinorUnits value = 0;
    if (dcms::parseDc(input, value))
    {
        const std::string formatted = dcms::formatDc(value);
        if (formatted.empty())
            __builtin_trap();
    }
    return 0;
}
