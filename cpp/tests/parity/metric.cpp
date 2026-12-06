#include "parity/metric.hpp"

#include <format>
#include <iostream>
#include <string>
#include <string_view>

#include "itb/core/error.hpp"

namespace itb::parity {
namespace {

constexpr char FIELD_SEPARATOR = '|';
constexpr std::string_view INFO_TOLERANCE = "info";
constexpr std::string_view FORBIDDEN_CHARACTERS = "|\r\n";

void require_plain_text(std::string_view field_name, std::string_view text) {
    if (text.find_first_of(FORBIDDEN_CHARACTERS) != std::string_view::npos) {
        throw Error(std::format("metric line: the {} '{}' must not hold '|' or a line end", field_name, text));
    }
}

}  // namespace

std::string format_metric_line(const ParityMetric& metric) {
    require_plain_text("phase", metric.phase);
    require_plain_text("case", metric.case_name);
    require_plain_text("what", metric.what);
    require_plain_text("metric", metric.metric);
    const std::string tolerance = metric.tolerance ? std::format("{}", *metric.tolerance) : std::string(INFO_TOLERANCE);
    return std::format("{1}{0}{2}{0}{3}{0}{4}{0}{5}{0}{6}{0}{7}", FIELD_SEPARATOR, METRIC_TAG, metric.phase,
                       metric.case_name, metric.what, metric.metric, metric.value, tolerance);
}

void print_metric_line(const ParityMetric& metric) {
    std::cout << format_metric_line(metric) << '\n';
}

}  // namespace itb::parity
