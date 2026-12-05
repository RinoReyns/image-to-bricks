#ifndef ITB_CORE_ERROR_HPP
#define ITB_CORE_ERROR_HPP

#include <stdexcept>

namespace itb {

/// An input the build cannot use, such as a file or an option value. The message says what is wrong.
class Error : public std::runtime_error {
public:
    /// Same constructors as std::runtime_error: the message.
    using std::runtime_error::runtime_error;
};

}  // namespace itb

#endif  // ITB_CORE_ERROR_HPP
