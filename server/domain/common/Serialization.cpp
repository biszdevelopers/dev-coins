#include "domain/common/Serialization.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <locale>
#include <sstream>

namespace dcms {
namespace {

void appendCanonical(const Json::Value& value, std::string& out)
{
    switch (value.type())
    {
        case Json::nullValue:
            out += "null";
            return;
        case Json::intValue:
            out += std::to_string(value.asInt64());
            return;
        case Json::uintValue:
            out += std::to_string(value.asUInt64());
            return;
        case Json::realValue:
        {
            std::ostringstream stream;
            stream.imbue(std::locale::classic());
            stream << std::setprecision(17) << value.asDouble();
            out += stream.str();
            return;
        }
        case Json::booleanValue:
            out += value.asBool() ? "true" : "false";
            return;
        case Json::stringValue:
            out += Json::valueToQuotedString(value.asCString());
            return;
        case Json::arrayValue:
        {
            out += '[';
            for (Json::ArrayIndex i = 0; i < value.size(); ++i)
            {
                if (i != 0)
                    out += ',';
                appendCanonical(value[i], out);
            }
            out += ']';
            return;
        }
        case Json::objectValue:
        {
            auto members = value.getMemberNames();
            std::sort(members.begin(), members.end());
            out += '{';
            bool first = true;
            for (const auto& name : members)
            {
                if (!first)
                    out += ',';
                first = false;
                out += Json::valueToQuotedString(name.c_str());
                out += ':';
                appendCanonical(value[name], out);
            }
            out += '}';
            return;
        }
    }
}

}  // namespace

std::string canonicalJson(const Json::Value& value)
{
    std::string out;
    appendCanonical(value, out);
    return out;
}

std::string utcNowIso()
{
    const auto now = std::chrono::system_clock::now();
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) %
        1000;
    const std::time_t seconds =
        std::chrono::system_clock::to_time_t(now);

    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &seconds);
#else
    gmtime_r(&seconds, &tm);
#endif

    std::ostringstream stream;
    stream << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.'
           << std::setw(3) << std::setfill('0') << milliseconds.count()
           << 'Z';
    return stream.str();
}

}  // namespace dcms
