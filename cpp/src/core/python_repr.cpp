#include "itb/core/python_repr.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb {
namespace {

/// numpy's default `precision` print option: at most this many decimals.
constexpr int NUMPY_PRECISION = 8;

/// The brackets around the items of a Python list or dict.
struct Brackets {
    std::string_view open;   ///< before the first item
    std::string_view close;  ///< after the last item
};

constexpr Brackets LIST_BRACKETS{.open = "[", .close = "]"};
constexpr Brackets DICT_BRACKETS{.open = "{", .close = "}"};

/// Python's `", ".join(...)` inside brackets.
/// @param items the texts.
/// @param brackets the brackets.
/// @return the text.
std::string bracketed(const std::vector<std::string>& items, const Brackets& brackets) {
    std::string text{brackets.open};
    for (std::size_t index = 0; index < items.size(); ++index) {
        text += (index == 0 ? "" : ", ") + items.at(index);
    }
    return text + std::string{brackets.close};
}

/// A float as numpy's `dragon4_positional(unique=True, precision=8, trim='.')`: the shortest text that reads back,
/// rounded to at most 8 decimals, always with a point.
/// @param value the value.
/// @return the integer part (with its sign) and the fraction (without the point).
std::pair<std::string, std::string> numpy_positional(double value) {
    std::string text = std::format("{}", value);
    if (const std::size_t point = text.find('.');
        point != std::string::npos && text.size() - point - 1 > static_cast<std::size_t>(NUMPY_PRECISION)) {
        text = std::format("{:.{}f}", value, NUMPY_PRECISION);
        text.erase(text.find_last_not_of('0') + 1);
    }
    const std::size_t point = text.find('.');
    if (point == std::string::npos) {
        return {text, ""};
    }
    return {text.substr(0, point), text.substr(point + 1)};
}

}  // namespace

std::string python_text_list(const std::vector<std::string>& texts) {
    std::vector<std::string> quoted;
    std::ranges::transform(texts, std::back_inserter(quoted), [](const std::string& text) { return "'" + text + "'"; });
    return bracketed(quoted, LIST_BRACKETS);
}

std::string python_int_list(const std::vector<int>& values) {
    std::vector<std::string> texts;
    std::ranges::transform(values, std::back_inserter(texts), [](int value) { return std::to_string(value); });
    return bracketed(texts, LIST_BRACKETS);
}

std::string numpy_uint8_list(const std::vector<int>& values) {
    std::vector<std::string> texts;
    std::ranges::transform(values, std::back_inserter(texts),
                           [](int value) { return std::format("np.uint8({})", value); });
    return bracketed(texts, LIST_BRACKETS);
}

std::string python_cell_list(const std::vector<GridIndex>& cells) {
    std::vector<std::string> texts;
    std::ranges::transform(cells, std::back_inserter(texts),
                           [](const GridIndex& cell) { return std::format("({}, {}, {})", cell.z, cell.y, cell.x); });
    return bracketed(texts, LIST_BRACKETS);
}

std::string python_count_dict(const std::vector<std::pair<std::string, std::int64_t>>& counts) {
    std::vector<std::string> texts;
    std::ranges::transform(counts, std::back_inserter(texts),
                           [](const auto& entry) { return std::format("'{}': {}", entry.first, entry.second); });
    return bracketed(texts, DICT_BRACKETS);
}

std::string numpy_float_array(const std::array<double, 3>& values) {
    std::array<std::pair<std::string, std::string>, 3> parts{};
    std::ranges::transform(values, parts.begin(), numpy_positional);
    std::size_t integer_width = 0;
    std::size_t fraction_width = 0;
    for (const auto& [integer, fraction] : parts) {
        integer_width = std::max(integer_width, integer.size());
        fraction_width = std::max(fraction_width, fraction.size());
    }
    std::vector<std::string> texts;
    texts.reserve(parts.size());
    for (const auto& [integer, fraction] : parts) {
        texts.push_back(std::format("{:>{}}.{:<{}}", integer, integer_width, fraction, fraction_width));
    }
    std::string text = "[";
    for (std::size_t index = 0; index < texts.size(); ++index) {
        text += (index == 0 ? "" : " ") + texts.at(index);
    }
    return text + "]";
}

}  // namespace itb
