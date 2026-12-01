#include "web/RateLimiter.h"

namespace dcms::web {

RateLimiter::RateLimiter(int maximumFailures, std::chrono::seconds window)
    : maximumFailures_(maximumFailures > 0 ? maximumFailures : 1),
      window_(window.count() > 0 ? window : std::chrono::seconds(300)),
      lastCleanup_(std::chrono::steady_clock::now())
{
}

bool RateLimiter::blocked(const std::string& key)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = std::chrono::steady_clock::now();
    cleanupIfDue(now);

    auto found = entries_.find(key);
    if (found == entries_.end())
        return false;
    if (now - found->second.windowStart >= window_)
    {
        entries_.erase(found);
        return false;
    }
    return found->second.failures >= maximumFailures_;
}

void RateLimiter::recordFailure(const std::string& key)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = std::chrono::steady_clock::now();
    cleanupIfDue(now);

    Entry& entry = entries_[key];
    if (entry.failures == 0 || now - entry.windowStart >= window_)
    {
        entry.windowStart = now;
        entry.failures = 0;
    }
    ++entry.failures;
}

void RateLimiter::clear(const std::string& key)
{
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.erase(key);
}

void RateLimiter::cleanupIfDue(std::chrono::steady_clock::time_point now)
{
    if (now - lastCleanup_ >= window_)
        removeExpiredLocked(now);
}

void RateLimiter::removeExpiredLocked(std::chrono::steady_clock::time_point now)
{
    for (auto iterator = entries_.begin(); iterator != entries_.end();)
    {
        if (now - iterator->second.windowStart >= window_)
            iterator = entries_.erase(iterator);
        else
            ++iterator;
    }
    lastCleanup_ = now;
}

}  // namespace dcms::web
