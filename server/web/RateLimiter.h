#pragma once

#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>

namespace dcms::web {

class RateLimiter
{
  public:
    explicit RateLimiter(int maximumFailures = 5,
                         std::chrono::seconds window =
                             std::chrono::minutes(5));

    bool blocked(const std::string& key);
    void recordFailure(const std::string& key);
    void clear(const std::string& key);

  private:
    struct Entry
    {
        int failures{0};
        std::chrono::steady_clock::time_point windowStart;
    };

    void cleanupIfDue(std::chrono::steady_clock::time_point now);
    void removeExpiredLocked(std::chrono::steady_clock::time_point now);

    int maximumFailures_;
    std::chrono::seconds window_;
    std::mutex mutex_;
    // shortcut: the map grows with unique IP+username keys for one window;
    // add an eviction cap if hostile unique-key floods appear.
    std::unordered_map<std::string, Entry> entries_;
    std::chrono::steady_clock::time_point lastCleanup_;
};

}  // namespace dcms::web
