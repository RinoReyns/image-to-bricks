#include "itb/core/csv_reader.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {

using itb::CsvRecord;
using itb::read_csv_records;
using Records = std::vector<CsvRecord>;

TEST(CsvReader, FieldsAreSeparatedByCommasAndRecordsByLineEnds) {
    EXPECT_EQ(read_csv_records("a,b\n1,2\n"), (Records{{"a", "b"}, {"1", "2"}}));
}

TEST(CsvReader, TheLastRecordNeedsNoLineEnd) {
    EXPECT_EQ(read_csv_records("a,b\n1,2"), (Records{{"a", "b"}, {"1", "2"}}));
}

TEST(CsvReader, LineEndsAreLfCrAndCrLf) {
    EXPECT_EQ(read_csv_records("a\nb\rc\r\nd"), (Records{{"a"}, {"b"}, {"c"}, {"d"}}));
}

TEST(CsvReader, AQuotedFieldHoldsCommasAndLineEnds) {
    EXPECT_EQ(read_csv_records("\"a,b\",\"c\nd\"\n"), (Records{{"a,b", "c\nd"}}));
}

TEST(CsvReader, ADoubledQuoteInsideQuotesIsOneQuote) {
    EXPECT_EQ(read_csv_records("\"say \"\"hi\"\"\""), (Records{{"say \"hi\""}}));
}

TEST(CsvReader, AQuoteInTheMiddleOfAnUnquotedFieldIsAnOrdinaryCharacter) {
    EXPECT_EQ(read_csv_records("ab\"c,d"), (Records{{"ab\"c", "d"}}));
}

TEST(CsvReader, TextAfterTheClosingQuoteIsAddedToTheField) {
    EXPECT_EQ(read_csv_records("\"ab\"cd,e"), (Records{{"abcd", "e"}}));
}

TEST(CsvReader, AnEmptyLineIsARecordWithoutFields) {
    EXPECT_EQ(read_csv_records("a\n\nb\n"), (Records{{"a"}, {}, {"b"}}));
    EXPECT_EQ(read_csv_records("a\r\n\r\nb"), (Records{{"a"}, {}, {"b"}}));
}

TEST(CsvReader, ACommaAtTheEndMakesAnEmptyLastField) {
    EXPECT_EQ(read_csv_records("a,\n"), (Records{{"a", ""}}));
    EXPECT_EQ(read_csv_records("a,"), (Records{{"a", ""}}));
}

TEST(CsvReader, EmptyTextHasNoRecordsAndOneLineEndHasOneEmptyRecord) {
    EXPECT_TRUE(read_csv_records("").empty());
    EXPECT_EQ(read_csv_records("\n"), (Records{{}}));
}

TEST(CsvReader, AnUnclosedQuoteEndsAtTheEndOfTheText) {
    EXPECT_EQ(read_csv_records("x,\"abc\ndef"), (Records{{"x", "abc\ndef"}}));
}

}  // namespace
