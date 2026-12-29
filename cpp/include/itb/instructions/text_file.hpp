#ifndef ITB_INSTRUCTIONS_TEXT_FILE_HPP
#define ITB_INSTRUCTIONS_TEXT_FILE_HPP

/// @file
/// Writing a text or bytes exactly as they are, for the files the program makes (Python opens the CSV files with
/// `newline=""`, so no line end is changed on any platform).

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

namespace itb::instructions {

/// Writes a file, replacing it, byte for byte.
/// @param path the file.
/// @param text the bytes to write.
/// @throws itb::Error when the file cannot be written.
void write_text_file(const std::filesystem::path& path, std::string_view text);

/// Writes a file, replacing it, byte for byte (a picture, for instance).
/// @param path the file.
/// @param bytes the bytes to write.
/// @throws itb::Error when the file cannot be written.
void write_binary_file(const std::filesystem::path& path, std::span<const std::uint8_t> bytes);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_TEXT_FILE_HPP
