#include "itb/core/number_text.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <optional>

namespace {

TEST(ParseWholeNumber, ReadsSignedDigitsWithWhiteSpaceAround) {
    EXPECT_EQ(itb::parse_whole_number("12"), 12);
    EXPECT_EQ(itb::parse_whole_number("  -7\t"), -7);
    EXPECT_EQ(itb::parse_whole_number("+3"), 3);
    EXPECT_EQ(itb::parse_whole_number("007"), 7);
}

TEST(ParseWholeNumber, RefusesWhatPythonIntRefuses) {
    EXPECT_FALSE(itb::parse_whole_number("").has_value());
    EXPECT_FALSE(itb::parse_whole_number("1.5").has_value());
    EXPECT_FALSE(itb::parse_whole_number("1 2").has_value());
    EXPECT_FALSE(itb::parse_whole_number("0x10").has_value());
    EXPECT_FALSE(itb::parse_whole_number("-").has_value());
}

TEST(ParseWholeNumber, RefusesANumberThatDoesNotFitInAnInt) {
    EXPECT_EQ(itb::parse_whole_number("2147483647"), std::numeric_limits<int>::max());
    EXPECT_FALSE(itb::parse_whole_number("2147483648").has_value());
}

TEST(ParseDecimalNumber, ReadsDigitsWithPointAndExponent) {
    EXPECT_EQ(itb::parse_decimal_number("0.4"), 0.4);
    EXPECT_EQ(itb::parse_decimal_number(" -2 "), -2.0);
    EXPECT_EQ(itb::parse_decimal_number(".5"), 0.5);
    EXPECT_EQ(itb::parse_decimal_number("1e3"), 1000.0);
    EXPECT_EQ(itb::parse_decimal_number("5."), 5.0);
}

TEST(ParseDecimalNumber, ReadsTheSpecialWordsInAnyLetterCase) {
    const std::optional<double> infinity = itb::parse_decimal_number("Infinity");
    const std::optional<double> negative_infinity = itb::parse_decimal_number("-inf");
    const std::optional<double> not_a_number = itb::parse_decimal_number("NaN");
    ASSERT_TRUE(infinity.has_value() && negative_infinity.has_value() && not_a_number.has_value());
    EXPECT_TRUE(std::isinf(*infinity));
    EXPECT_LT(*negative_infinity, 0.0);
    EXPECT_TRUE(std::isnan(*not_a_number));
}

TEST(ParseDecimalNumber, RefusesWhatPythonFloatRefuses) {
    EXPECT_FALSE(itb::parse_decimal_number("").has_value());
    EXPECT_FALSE(itb::parse_decimal_number("abc").has_value());
    EXPECT_FALSE(itb::parse_decimal_number("1,5").has_value());
    EXPECT_FALSE(itb::parse_decimal_number("0x1p3").has_value());
    EXPECT_FALSE(itb::parse_decimal_number("1e").has_value());
}

}  // namespace
