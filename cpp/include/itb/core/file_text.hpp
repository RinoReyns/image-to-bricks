#ifndef ITB_CORE_FILE_TEXT_HPP
#define ITB_CORE_FILE_TEXT_HPP

/// @file
/// Whole text files, byte for byte.

#include <filesystem>
#include <string>

namespace itb {

/// The bytes of a file as text.
/// @param path the file.
/// @param what what the file is, for the message (for example "stock file").
/// @return the bytes, without any change of line ends.
/// @throws itb::Error "<path>: the <what> cannot be read" when the file is missing or unreadable.
[[nodiscard]] std::string read_file_text(const std::filesystem::path& path, const std::string& what);

}  // namespace itb

#endif  // ITB_CORE_FILE_TEXT_HPP
