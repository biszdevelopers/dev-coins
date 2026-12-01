#include <gtest/gtest.h>

#include "domain/common/Money.h"

#include <cstdint>
#include <limits>
#include <string>

namespace {

constexpr dcms::MinorUnits kOneDc = 100;

}  // namespace

TEST(MoneyParseTest, ParsesWholeNumber)
{
    dcms::MinorUnits value = 0;
    ASSERT_TRUE(dcms::parseDc("12", value));
    EXPECT_EQ(value, 12 * kOneDc);
}

TEST(MoneyParseTest, ParsesSingleDecimal)
{
    dcms::MinorUnits value = 0;
    ASSERT_TRUE(dcms::parseDc("12.5", value));
    EXPECT_EQ(value, 1250);
}

TEST(MoneyParseTest, ParsesTwoDecimals)
{
    dcms::MinorUnits value = 0;
    ASSERT_TRUE(dcms::parseDc("12.50", value));
    EXPECT_EQ(value, 1250);
}

TEST(MoneyParseTest, ParsesZero)
{
    dcms::MinorUnits value = -1;
    ASSERT_TRUE(dcms::parseDc("0", value));
    EXPECT_EQ(value, 0);

    ASSERT_TRUE(dcms::parseDc("0.00", value));
    EXPECT_EQ(value, 0);
}

TEST(MoneyParseTest, AcceptsLeadingZeros)
{
    dcms::MinorUnits value = 0;
    ASSERT_TRUE(dcms::parseDc("0012.05", value));
    EXPECT_EQ(value, 1205);
}

TEST(MoneyParseTest, ParsesMaximumMinorUnitValue)
{
    dcms::MinorUnits value = 0;
    ASSERT_TRUE(dcms::parseDc("92233720368547758.07", value));
    EXPECT_EQ(value, std::numeric_limits<dcms::MinorUnits>::max());
}

TEST(MoneyParseTest, RejectsEmptyString)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("", value));
}

TEST(MoneyParseTest, ParsesNegativeAmount)
{
    dcms::MinorUnits value = 0;
    ASSERT_TRUE(dcms::parseDc("-1", value));
    EXPECT_EQ(value, -100);

    ASSERT_TRUE(dcms::parseDc("-12.50", value));
    EXPECT_EQ(value, -1250);
}

TEST(MoneyParseTest, RejectsMoreThanTwoDecimals)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("12.505", value));
}

TEST(MoneyParseTest, RejectsTrailingDot)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("12.", value));
}

TEST(MoneyParseTest, RejectsLeadingDot)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc(".5", value));
}

TEST(MoneyParseTest, RejectsGarbage)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("12x", value));
    EXPECT_FALSE(dcms::parseDc("abc", value));
    EXPECT_FALSE(dcms::parseDc("12 3", value));
    EXPECT_FALSE(dcms::parseDc("12.5.0", value));
}

TEST(MoneyParseTest, RejectsPlusSign)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("+12", value));
}

TEST(MoneyParseTest, RejectsBareMinus)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("-", value));
}

TEST(MoneyParseTest, RejectsValueAboveInt64MinorUnits)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("92233720368547759", value));
    EXPECT_FALSE(dcms::parseDc("92233720368547758.08", value));
}

// The unsigned whole-part accumulation wraps before the range check, so this
// out-of-range 18-digit value is currently accepted as 820 minor units.
TEST(MoneyParseTest, RejectsEighteenDigitWholePartThatWraps)
{
    dcms::MinorUnits value = 0;
    EXPECT_FALSE(dcms::parseDc("922337203685477589", value));
}

TEST(MoneyFormatTest, FormatsZero)
{
    EXPECT_EQ(dcms::formatDc(0), "0");
}

TEST(MoneyFormatTest, FormatsWholeAmountWithoutDecimalPoint)
{
    EXPECT_EQ(dcms::formatDc(12 * kOneDc), "12");
    EXPECT_EQ(dcms::formatDc(150 * kOneDc), "150");
}

TEST(MoneyFormatTest, FormatsMinorUnitsWithTwoDecimalDigits)
{
    EXPECT_EQ(dcms::formatDc(1), "0.01");
    EXPECT_EQ(dcms::formatDc(5), "0.05");
    EXPECT_EQ(dcms::formatDc(105), "1.05");
    EXPECT_EQ(dcms::formatDc(150), "1.50");
    EXPECT_EQ(dcms::formatDc(1250), "12.50");
}

TEST(MoneyFormatTest, FormatsNegativeAmounts)
{
    EXPECT_EQ(dcms::formatDc(-1), "-0.01");
    EXPECT_EQ(dcms::formatDc(-150), "-1.50");
    EXPECT_EQ(dcms::formatDc(-12 * kOneDc), "-12");
}

TEST(MoneyFormatTest, FormatsMinimumAmount)
{
    EXPECT_EQ(dcms::formatDc(std::numeric_limits<dcms::MinorUnits>::min()),
              "-92233720368547758.08");
}

TEST(MoneyFormatTest, FormatsMaximumAmount)
{
    EXPECT_EQ(dcms::formatDc(std::numeric_limits<dcms::MinorUnits>::max()),
              "92233720368547758.07");
}

TEST(MoneyFormatTest, RoundTripsRepresentativeValues)
{
    const dcms::MinorUnits values[] = {
        0,
        1,
        5,
        99,
        100,
        101,
        150,
        999,
        1200,
        -1,
        -5,
        -99,
        -100,
        -101,
        -150,
        -999,
        -1200,
        std::numeric_limits<dcms::MinorUnits>::max(),
    };

    for (const dcms::MinorUnits amount : values)
    {
        dcms::MinorUnits parsed = 0;
        ASSERT_TRUE(dcms::parseDc(dcms::formatDc(amount), parsed));
        EXPECT_EQ(parsed, amount);
    }
}
