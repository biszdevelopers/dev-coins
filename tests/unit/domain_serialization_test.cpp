#include <gtest/gtest.h>

#include "domain/common/Serialization.h"

#include <json/json.h>

#include <cstdint>
#include <limits>
#include <regex>
#include <string>

TEST(CanonicalJsonTest, SerializesNull)
{
    const Json::Value value;

    EXPECT_EQ(dcms::canonicalJson(value), "null");
}

TEST(CanonicalJsonTest, SerializesBooleans)
{
    EXPECT_EQ(dcms::canonicalJson(Json::Value(true)), "true");
    EXPECT_EQ(dcms::canonicalJson(Json::Value(false)), "false");
}

TEST(CanonicalJsonTest, SerializesIntegers)
{
    EXPECT_EQ(dcms::canonicalJson(Json::Value(0)), "0");
    EXPECT_EQ(dcms::canonicalJson(Json::Value(42)), "42");
    EXPECT_EQ(dcms::canonicalJson(Json::Value(-7)), "-7");
    EXPECT_EQ(dcms::canonicalJson(Json::Value(Json::Int64(
                  std::numeric_limits<std::int64_t>::min()))),
              "-9223372036854775808");
}

TEST(CanonicalJsonTest, SerializesUnsignedInteger)
{
    const Json::Value value(Json::UInt64(18446744073709551615ULL));

    EXPECT_EQ(dcms::canonicalJson(value), "18446744073709551615");
}

TEST(CanonicalJsonTest, SerializesRepresentableRealNumbers)
{
    EXPECT_EQ(dcms::canonicalJson(Json::Value(2.5)), "2.5");
    EXPECT_EQ(dcms::canonicalJson(Json::Value(-1.25)), "-1.25");
}

TEST(CanonicalJsonTest, QuotesPlainStrings)
{
    EXPECT_EQ(dcms::canonicalJson(Json::Value("hello")), R"("hello")");
}

TEST(CanonicalJsonTest, EscapesSpecialCharactersInStrings)
{
    const std::string input = "he said \"hi\"\n\t\\ /";

    EXPECT_EQ(dcms::canonicalJson(Json::Value(input)),
              R"("he said \"hi\"\n\t\\ /")");
}

TEST(CanonicalJsonTest, SortsObjectKeys)
{
    Json::Value object;
    object["b"] = 2;
    object["a"] = 1;
    object["c"] = 3;

    EXPECT_EQ(dcms::canonicalJson(object), R"({"a":1,"b":2,"c":3})");
}

TEST(CanonicalJsonTest, KeyOrderDoesNotAffectOutput)
{
    Json::Value ascending;
    ascending["a"] = 1;
    ascending["b"] = 2;

    Json::Value descending;
    descending["b"] = 2;
    descending["a"] = 1;

    EXPECT_EQ(dcms::canonicalJson(ascending), dcms::canonicalJson(descending));
}

TEST(CanonicalJsonTest, SerializesNestedObjectsAndArraysWithSortedKeys)
{
    Json::Value array(Json::arrayValue);
    array.append(true);
    array.append(false);
    array.append(3);

    Json::Value inner;
    inner["y"] = 2;
    inner["x"] = 1;

    Json::Value nested;
    nested["z"] = Json::Value();
    nested["a"] = array;
    nested["m"] = inner;

    EXPECT_EQ(dcms::canonicalJson(nested),
              R"({"a":[true,false,3],"m":{"x":1,"y":2},"z":null})");
}

TEST(CanonicalJsonTest, PreservesArrayOrder)
{
    Json::Value array(Json::arrayValue);
    array.append(3);
    array.append(1);
    array.append(2);

    EXPECT_EQ(dcms::canonicalJson(array), "[3,1,2]");
}

TEST(CanonicalJsonTest, SerializesEmptyContainers)
{
    EXPECT_EQ(dcms::canonicalJson(Json::Value(Json::objectValue)), "{}");
    EXPECT_EQ(dcms::canonicalJson(Json::Value(Json::arrayValue)), "[]");
}

TEST(CanonicalJsonTest, OutputIsStableAcrossRepeatedCalls)
{
    Json::Value object;
    object["nested"]["b"] = 2;
    object["nested"]["a"] = 1;
    object["array"].append("x");
    object["array"].append("y");

    EXPECT_EQ(dcms::canonicalJson(object), dcms::canonicalJson(object));
}

TEST(UtcNowIsoTest, ReturnsUtcTimestampWithMillisecondsAndZuluSuffix)
{
    const std::string timestamp = dcms::utcNowIso();
    const std::regex pattern(
        R"(^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3}Z$)");

    EXPECT_TRUE(std::regex_match(timestamp, pattern));
    EXPECT_EQ(timestamp.size(), 24u);
    EXPECT_EQ(timestamp.back(), 'Z');
}
