#include "itb/instructions/csv_text.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>

#include "itb/core/error.hpp"
#include "itb/instructions/text_file.hpp"

namespace {

using itb::instructions::CsvText;

/// The bytes of a file; the file is closed again when this returns, so that it can be removed on Windows.
/// @param path the file.
/// @return its content.
std::string read_bytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::string bytes(std::filesystem::file_size(path), '\0');
    stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return bytes;
}

TEST(CsvText, PlainCellsAreSeparatedByCommasAndEveryRowEndsWithCrLf) {
    CsvText csv;
    csv.add_row({"a", "b c", "1"});
    csv.add_row({"d", "", "2"});
    EXPECT_EQ(csv.text(), "a,b c,1\r\nd,,2\r\n");
}

TEST(CsvText, ACellWithACommaAQuoteOrALineBreakIsQuotedAndItsQuotesAreDoubled) {
    CsvText csv;
    csv.add_row({"a,b", "say \"hi\"", "line\nbreak", "carriage\rreturn", "  spaced  "});
    EXPECT_EQ(csv.text(), "\"a,b\",\"say \"\"hi\"\"\",\"line\nbreak\",\"carriage\rreturn\",  spaced  \r\n");
}

TEST(CsvText, ARowOfOneEmptyCellIsWrittenAsTwoQuotesAndARowOfNoCellAsABareLineEnd) {
    CsvText csv;
    csv.add_row({""});
    csv.add_empty_row();
    csv.add_row({"", ""});
    EXPECT_EQ(csv.text(), "\"\"\r\n\r\n,\r\n");
}

TEST(WriteTextFile, WritesTheBytesAsTheyAreWithoutChangingLineEnds) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "itb_csv_text_test.csv";
    const std::string_view text = "a,b\r\nc,d\n";
    itb::instructions::write_text_file(path, text);
    EXPECT_EQ(read_bytes(path), text);
    std::filesystem::remove(path);
}

TEST(WriteTextFile, ReplacesAFileThatIsLonger) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "itb_csv_text_replace_test.csv";
    itb::instructions::write_text_file(path, "a long first text");
    itb::instructions::write_text_file(path, "short");
    EXPECT_EQ(std::filesystem::file_size(path), 5U);
    std::filesystem::remove(path);
}

TEST(WriteTextFile, ThrowsAnErrorForAFileInAFolderThatDoesNotExist) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "itb_no_such_folder" / "file.csv";
    EXPECT_THROW(itb::instructions::write_text_file(path, "x"), itb::Error);
}

}  // namespace
