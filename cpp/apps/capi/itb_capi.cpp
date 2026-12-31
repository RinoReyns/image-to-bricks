#include "itb/capi/itb_capi.h"

#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/capi/build_report.hpp"
#include "itb/capi/option_arguments.hpp"
#include "itb/cli/command_line.hpp"
#include "itb/core/error.hpp"

namespace {

/// The strings the library hands out; each thread has its own.
struct ThreadState {
    std::string result;
    std::string error;
};

ThreadState& thread_state() {
    thread_local ThreadState state;
    return state;
}

/// What a call of `itb_build` was given.
struct BuildCall {
    std::string_view glb_path;      ///< the model file
    std::string_view options_json;  ///< the options object; empty for none
    std::string_view outdir;        ///< the output folder
};

/// The null-safe text of a C string.
std::string_view text_of(const char* text) {
    return text == nullptr ? std::string_view() : std::string_view(text);
}

/// The command line that `itb_build` stands for: the model file, the options of the object, then the output folder.
std::vector<std::string> command_words(const BuildCall& call) {
    std::vector<std::string> words{std::string(call.glb_path)};
    for (std::string& option : itb::capi::option_words(call.options_json)) {
        words.push_back(std::move(option));
    }
    words.emplace_back("--outdir");
    words.emplace_back(call.outdir);
    return words;
}

/// Runs the command line and returns the report.
/// @throws itb::Error when the run fails; the message is the command line's own.
std::string build_and_report(const BuildCall& call) {
    const std::vector<std::string> words = command_words(call);
    const std::vector<std::string_view> arguments(words.begin(), words.end());
    const itb::cli::CommandResult run = itb::cli::run_command_line(arguments);
    if (run.exit_code != itb::cli::EXIT_SUCCEEDED) {
        throw itb::Error(run.errors);
    }
    return itb::capi::build_report_json(run.summary, std::filesystem::path(call.outdir), run.output);
}

}  // namespace

extern "C" const char* itb_build(const char* glb_path, const char* options_json, const char* outdir) {
    ThreadState& state = thread_state();
    state.error.clear();
    try {
        state.result = build_and_report({
            .glb_path = text_of(glb_path),
            .options_json = text_of(options_json),
            .outdir = text_of(outdir),
        });
        return state.result.c_str();
    } catch (const std::exception& error) {
        state.error = error.what();
    } catch (...) {
        state.error = "unknown failure";
    }
    return nullptr;
}

extern "C" const char* itb_last_error() {
    return thread_state().error.c_str();
}
