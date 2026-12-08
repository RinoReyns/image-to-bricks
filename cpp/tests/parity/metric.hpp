#ifndef ITB_TESTS_PARITY_METRIC_HPP
#define ITB_TESTS_PARITY_METRIC_HPP

/// @file
/// The metric line: what a parity test prints so that cpp/tools/parity/report.py can collect it into the table of the
/// run (docs/cpp_port/ARCHITECTURE.md, "Parity metrics"). One line, fields separated by '|':
///   PARITY|<phase>|<case>|<what>|<metric>|<value>|<tolerance>
/// The tolerance is a number (the test fails above it) or "info" (reported only).

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace itb::parity {

/// The first field of every metric line.
inline constexpr std::string_view METRIC_TAG = "PARITY";

/// One measured difference between the C++ code and the Python reference.
struct ParityMetric {
    std::string_view phase;           ///< the phase of PLAN.md 4.2.1, such as "P2 options"
    std::string_view case_name;       ///< the golden case, "-" when the metric does not belong to one
    std::string_view what;            ///< what is compared
    std::string_view metric;          ///< what is counted or measured, such as "values differing"
    double value;                     ///< the measured number; smaller is better
    std::optional<double> tolerance;  ///< the largest value that passes; none = for information only
};

/// The metric line of a metric.
/// @param metric the measurement.
/// @return the text of the line, without a line end.
/// @throws itb::Error when a text field holds the separator '|' or a line end.
[[nodiscard]] std::string format_metric_line(const ParityMetric& metric);

/// Prints the metric line and a line end to the standard output, where ctest keeps it in its log.
/// @param metric the measurement.
/// @throws itb::Error as format_metric_line.
void print_metric_line(const ParityMetric& metric);

/// The metric "not bit-identical" of two float64 sequences: the positions whose bits differ (so -0.0 differs from 0.0,
/// and a NaN equals the same NaN).
/// @param expected the reference values.
/// @param actual the values of the C++ code.
/// @return the count; every position of the longer sequence when the lengths differ.
[[nodiscard]] std::size_t count_not_bit_identical(std::span<const double> expected, std::span<const double> actual);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_METRIC_HPP
