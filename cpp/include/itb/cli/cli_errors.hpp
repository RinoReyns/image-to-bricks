#ifndef ITB_CLI_CLI_ERRORS_HPP
#define ITB_CLI_CLI_ERRORS_HPP

/// @file
/// The two ways a command line is refused, as in Python: argparse's own error (exit code 2, with the usage) and the
/// `SystemExit("message")` of image_to_bricks/cli.py (exit code 1, the message only).

#include "itb/core/error.hpp"

namespace itb::cli {

/// A value argparse would refuse while it reads the command line, such as "argument --front: invalid choice: ...".
class UsageError : public Error {
public:
    /// Same constructors as itb::Error: the message.
    using Error::Error;
};

/// A combination or value that Python's `options_from_arguments` refuses with `SystemExit(message)`.
class OptionError : public Error {
public:
    /// Same constructors as itb::Error: the message.
    using Error::Error;
};

}  // namespace itb::cli

#endif  // ITB_CLI_CLI_ERRORS_HPP
