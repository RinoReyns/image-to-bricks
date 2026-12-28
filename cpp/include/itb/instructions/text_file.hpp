#ifndef ITB_INSTRUCTIONS_TEXT_FILE_HPP
#define ITB_INSTRUCTIONS_TEXT_FILE_HPP

/// @file
/// Writing a text exactly as it is, for the files the program makes (Python opens them with `newline=""`, so no line
/// end is changed on any platform).

#include <filesystem>
#include <string_view>

namespace itb::instructions {

/// Writes a file, replacing it, byte for byte.
/// @param path the file.
/// @param text the bytes to write.
/// @throws itb::Error when the file cannot be written.
void write_text_file(const std::filesystem::path& path, std::string_view text);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_TEXT_FILE_HPP
