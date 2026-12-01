#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

#include "domain/common/Money.h"

// Deterministic property/fuzz driver. It is not a coverage-guided fuzzer, but
// it exercises the money parser with random byte strings and enforces a
// parse -> format -> parse round trip for every accepted value.
int main(int argc, char** argv)
{
    const std::uint64_t iterations =
        argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 500000;
    std::mt19937_64 random(0x5eed1234ULL);
    const std::string alphabet = "0123456789.-+ abcXYZ";
    std::size_t accepted = 0;

    for (std::uint64_t iteration = 0; iteration < iterations; ++iteration)
    {
        const std::size_t length = random() % 32;
        std::string input;
        input.reserve(length);
        for (std::size_t index = 0; index < length; ++index)
            input.push_back(alphabet[random() % alphabet.size()]);

        dcms::MinorUnits value = 0;
        if (!dcms::parseDc(input, value))
            continue;
        ++accepted;

        const std::string formatted = dcms::formatDc(value);
        dcms::MinorUnits reparsed = 0;
        if (!dcms::parseDc(formatted, reparsed))
        {
            std::cerr << "round-trip parse failed for " << formatted << '\n';
            return 1;
        }
        if (reparsed != value)
        {
            std::cerr << "round-trip value mismatch for " << formatted << '\n';
            return 1;
        }
    }

    std::cout << "money fuzz driver: " << iterations
              << " inputs, accepted=" << accepted << '\n';
    return 0;
}
