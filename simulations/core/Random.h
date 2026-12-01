#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace dcms::sim {

// FNV-1a, used only to derive a scenario-specific seed from the CLI seed and
// the scenario name. No cryptographic purpose.
inline std::uint64_t stableHash(const std::string& text)
{
    std::uint64_t hash = 1469598103934665603ULL;
    for (const unsigned char character : text)
    {
        hash ^= static_cast<std::uint64_t>(character);
        hash *= 1099511628211ULL;
    }
    return hash;
}

inline std::uint64_t deriveSeed(std::uint64_t base, const std::string& label)
{
    std::uint64_t mixed = base ^ stableHash(label);
    mixed += 0x9E3779B97F4A7C15ULL;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31);
}

// SplitMix64. Deterministic for a given seed and independent of <random>
// implementation details.
class DeterministicRandom
{
public:
    explicit DeterministicRandom(std::uint64_t seed) : state_(seed)
    {
        if (state_ == 0)
            state_ = 0x9E3779B97F4A7C15ULL;
    }

    std::uint64_t nextU64()
    {
        state_ += 0x9E3779B97F4A7C15ULL;
        std::uint64_t value = state_;
        value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
        value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
        return value ^ (value >> 31);
    }

    // Uniform in [0, 1) with 53 random bits.
    double nextUnit()
    {
        return static_cast<double>(nextU64() >> 11) *
               (1.0 / 9007199254740992.0);
    }

    // Inclusive integer range. Throws when the range is inverted.
    std::int64_t nextInt(std::int64_t low, std::int64_t high)
    {
        if (high < low)
            throw std::invalid_argument("invalid random integer range");
        const std::uint64_t span =
            static_cast<std::uint64_t>(high - low) + 1ULL;
        if (span == 0)
            return static_cast<std::int64_t>(nextU64());
        return low + static_cast<std::int64_t>(nextU64() % span);
    }

    double uniform(double low, double high)
    {
        return low + (high - low) * nextUnit();
    }

    bool chance(double probability)
    {
        if (probability <= 0.0)
            return false;
        if (probability >= 1.0)
            return true;
        return nextUnit() < probability;
    }

    std::size_t index(std::size_t size)
    {
        if (size == 0)
            throw std::invalid_argument("random index on empty collection");
        return static_cast<std::size_t>(nextU64() % size);
    }

private:
    std::uint64_t state_;
};

}  // namespace dcms::sim
