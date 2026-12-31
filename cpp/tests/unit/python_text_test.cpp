#include "itb/cli/python_text.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace {

using itb::cli::python_float_repr;
using itb::cli::python_repr;

TEST(PythonRepr, QuotesTextInSingleQuotes) {
    EXPECT_EQ(python_repr("many"), "'many'");
}

TEST(PythonRepr, UsesDoubleQuotesForATextWithOnlyASingleQuote) {
    EXPECT_EQ(python_repr("it's"), "\"it's\"");
}

TEST(PythonRepr, EscapesTheQuoteWhenTheTextHoldsBothKinds) {
    EXPECT_EQ(python_repr("it's \"x\""), "'it\\'s \"x\"'");
}

TEST(PythonRepr, EscapesBackslashesAndLineEnds) {
    EXPECT_EQ(python_repr("a\\b"), "'a\\\\b'");
    EXPECT_EQ(python_repr("tab\t\n"), "'tab\\t\\n'");
}

TEST(PythonFloatRepr, WritesAWholeNumberWithAPointZero) {
    EXPECT_EQ(python_float_repr(15.0), "15.0");
    EXPECT_EQ(python_float_repr(100.0), "100.0");
}

TEST(PythonFloatRepr, WritesTheShortestTextThatReadsBack) {
    EXPECT_EQ(python_float_repr(0.4), "0.4");
    EXPECT_EQ(python_float_repr(0.1 + 0.2), "0.30000000000000004");
    EXPECT_EQ(python_float_repr(123456789.123), "123456789.123");
}

TEST(PythonFloatRepr, UsesAnExponentForVeryLargeAndVerySmallNumbers) {
    EXPECT_EQ(python_float_repr(1e16), "1e+16");
    EXPECT_EQ(python_float_repr(1e-5), "1e-05");
    EXPECT_EQ(python_float_repr(1e22), "1e+22");
}

TEST(PythonFloatRepr, WritesTheSpecialValues) {
    EXPECT_EQ(python_float_repr(std::numeric_limits<double>::infinity()), "inf");
    EXPECT_EQ(python_float_repr(-std::numeric_limits<double>::infinity()), "-inf");
    EXPECT_EQ(python_float_repr(std::numeric_limits<double>::quiet_NaN()), "nan");
}

}  // namespace
