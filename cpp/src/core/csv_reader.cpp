#include "itb/core/csv_reader.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace itb {
namespace {

constexpr char DELIMITER = ',';
constexpr char QUOTE = '"';

/// Where the parser is inside a record.
enum class State : std::uint8_t {
    /// Before the first character of a record.
    START_RECORD,
    /// After a comma: the field has no character yet.
    START_FIELD,
    /// Inside an unquoted field.
    IN_FIELD,
    /// Inside a quoted field.
    IN_QUOTED_FIELD,
    /// After a quote inside a quoted field: the end of the field, or half of a doubled quote.
    QUOTE_IN_QUOTED_FIELD,
};

bool is_line_end(char character) {
    return character == '\n' || character == '\r';
}

/// Takes the characters of a text one by one and collects the records.
class RecordParser {
public:
    void feed(char character) {
        if (skip_line_feed_) {
            skip_line_feed_ = false;
            if (character == '\n') {
                return;  // the second half of a CRLF line end
            }
        }
        switch (state_) {
            case State::START_RECORD:
                feed_at_record_start(character);
                break;
            case State::START_FIELD:
                feed_at_field_start(character);
                break;
            case State::IN_FIELD:
                if (!end_field_on(character)) {
                    field_.push_back(character);
                }
                break;
            case State::IN_QUOTED_FIELD:
                feed_in_quoted_field(character);
                break;
            case State::QUOTE_IN_QUOTED_FIELD:
                feed_after_quote(character);
                break;
        }
    }

    /// The records after the last character; a record that has no line end yet is complete.
    std::vector<CsvRecord> finish() {
        if (state_ != State::START_RECORD) {
            end_field();
            end_record('\0');
        }
        return std::move(records_);
    }

private:
    void feed_at_record_start(char character) {
        if (is_line_end(character)) {
            end_record(character);  // an empty line: a record without fields
            return;
        }
        feed_at_field_start(character);
    }

    void feed_at_field_start(char character) {
        if (end_field_on(character)) {
            return;
        }
        if (character == QUOTE) {
            state_ = State::IN_QUOTED_FIELD;
            return;
        }
        field_.push_back(character);
        state_ = State::IN_FIELD;
    }

    void feed_in_quoted_field(char character) {
        if (character == QUOTE) {
            state_ = State::QUOTE_IN_QUOTED_FIELD;
            return;
        }
        field_.push_back(character);
    }

    void feed_after_quote(char character) {
        if (character == QUOTE) {
            field_.push_back(QUOTE);
            state_ = State::IN_QUOTED_FIELD;
            return;
        }
        if (!end_field_on(character)) {
            field_.push_back(character);
            state_ = State::IN_FIELD;
        }
    }

    /// Ends the field on a comma and the record on a line end.
    /// @return true when the character was one of them.
    bool end_field_on(char character) {
        if (character == DELIMITER) {
            end_field();
            state_ = State::START_FIELD;
            return true;
        }
        if (is_line_end(character)) {
            end_field();
            end_record(character);
            return true;
        }
        return false;
    }

    void end_field() {
        fields_.push_back(std::move(field_));
        field_.clear();
    }

    void end_record(char line_end) {
        records_.push_back(std::move(fields_));
        fields_.clear();
        state_ = State::START_RECORD;
        skip_line_feed_ = line_end == '\r';
    }

    State state_ = State::START_RECORD;
    bool skip_line_feed_ = false;
    std::string field_;
    CsvRecord fields_;
    std::vector<CsvRecord> records_;
};

}  // namespace

std::vector<CsvRecord> read_csv_records(std::string_view text) {
    RecordParser parser;
    for (const char character : text) {
        parser.feed(character);
    }
    return parser.finish();
}

}  // namespace itb
