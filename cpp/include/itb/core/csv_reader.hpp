#ifndef ITB_CORE_CSV_READER_HPP
#define ITB_CORE_CSV_READER_HPP

/// @file
/// CSV text to records, with the rules of Python's `csv.reader` (default "excel" dialect), so a file loads the same in
/// both programs.

#include <string>
#include <string_view>
#include <vector>

namespace itb {

/// One record of a CSV file: its fields without the quotes.
using CsvRecord = std::vector<std::string>;

/// Splits CSV text into records. Fields are separated by commas. A field may be wrapped in double quotes and then
/// holds commas and line ends, and a doubled quote is one quote. A quote in the middle of an unquoted field is an
/// ordinary character, and text after the closing quote of a field is added to it. A line ends with LF, CR or CRLF. An
/// empty line is a record without fields. The last record needs no line end; an unclosed quote ends at the end of the
/// text. The text is not checked for valid UTF-8, and a byte order mark is the caller's business.
/// @param text the whole file.
/// @return the records in file order.
[[nodiscard]] std::vector<CsvRecord> read_csv_records(std::string_view text);

}  // namespace itb

#endif  // ITB_CORE_CSV_READER_HPP
