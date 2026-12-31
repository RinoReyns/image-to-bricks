#include <algorithm>
#include <cstddef>
#include <exception>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/cli/command_line.hpp"

int main(int argc, char** argv) {
    try {
        const std::span<char*> words(argv, static_cast<std::size_t>(argc));
        const auto after_program_name = words.subspan(std::min<std::size_t>(1, words.size()));
        const std::vector<std::string_view> arguments(after_program_name.begin(), after_program_name.end());
        const itb::cli::CommandResult result = itb::cli::run_command_line(arguments, [](const std::string& line) {
            std::cout << line << '\n' << std::flush;
        });
        std::cerr << result.errors;
        return result.exit_code;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
    } catch (...) {
        std::cerr << "error: unknown failure\n";
    }
    return itb::cli::EXIT_FAILED;
}
