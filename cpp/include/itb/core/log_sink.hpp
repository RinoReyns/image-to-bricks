#ifndef ITB_CORE_LOG_SINK_HPP
#define ITB_CORE_LOG_SINK_HPP

/// @file
/// Where the console lines of a build go (Python prints them; `itb` writes them to the console and run_log.txt).

#include <functional>
#include <string>

namespace itb {

/// Takes one console line, without its line end.
using LogSink = std::function<void(const std::string&)>;

/// A sink that throws every line away.
/// @param line the line.
inline void discard_log_line(const std::string& line) {
    static_cast<void>(line);
}

}  // namespace itb

#endif  // ITB_CORE_LOG_SINK_HPP
