#include "itb/cli/command_line.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/cli/build_settings.hpp"
#include "itb/cli/cli_errors.hpp"
#include "itb/cli/parsed_arguments.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/options.hpp"
#include "itb/core/scale_boxes.hpp"
#include "itb/core/stock.hpp"
#include "itb/instructions/text.hpp"
#include "itb/pipeline/run_build.hpp"
#include "itb/pipeline/shape_edit_log.hpp"
#include "option_parser.hpp"

namespace itb::cli {
namespace {

/// The folder of the font of the pictures when `--font-dir` is not given (set by CMake).
constexpr std::string_view FONT_DIR = ITB_FONT_DIR;
constexpr std::string_view FONT_FILE_NAME = "DejaVuSans.ttf";
constexpr std::string_view LOG_FILE_NAME = "run_log.txt";
constexpr std::string_view PROGRAM_NAME = "itb";

/// The lines of a run: kept for the result, passed on to the caller and copied to the log file.
class RunLines {
public:
    /// @param echo takes each line when it is printed.
    explicit RunLines(pipeline::LogSink echo) : echo_(std::move(echo)) {}

    /// Starts the log file in a folder (made when missing), with the command as its first line.
    /// @param folder the output folder.
    /// @param arguments the command line, for the first line.
    void start_log_file(const std::filesystem::path& folder, std::span<const std::string_view> arguments) {
        std::filesystem::create_directories(folder);
        log_.open(folder / std::string(LOG_FILE_NAME), std::ios::binary);
        std::string command(PROGRAM_NAME);
        for (const std::string_view word : arguments) {
            command +=
                word.find(' ') == std::string_view::npos ? std::format(" {}", word) : std::format(" \"{}\"", word);
        }
        log_ << command << "\n\n";
        log_.flush();
    }

    /// Prints one line.
    /// @param line the line, without its line end.
    void print(const std::string& line) {
        output_ += line + "\n";
        echo_(line);
        if (log_.is_open()) {
            log_ << line << "\n";
            log_.flush();
        }
    }

    /// Adds an error message to the log file, as Python's tee copies the error stream too.
    /// @param message the message.
    void log_error(const std::string& message) {
        if (log_.is_open()) {
            log_ << message << "\n";
            log_.flush();
        }
    }

    /// Everything printed so far.
    /// @return the text.
    [[nodiscard]] const std::string& output() const noexcept {
        return output_;
    }

private:
    pipeline::LogSink echo_;
    std::ofstream log_;
    std::string output_;
};

/// Python's `load_stock`: the stock of --stock with the lines Python prints.
/// @param path the CSV file.
/// @param base the base options, for the note about the base colour.
/// @param lines takes the lines.
/// @return the stock.
Stock load_stock(const std::filesystem::path& path, const BaseOptions& base, RunLines& lines) {
    StockLoading loading = load_stock_file(path);
    for (const std::string& note : loading.notes) {
        lines.print(note);
    }
    const Stock& stock = loading.stock;
    lines.print(std::format("Stock: {} pieces in {} type/size/colour groups from {}", stock.have.total(),
                            stock.have.entries().size(), path.string()));
    const bool owns_colour = std::ranges::any_of(
        stock.have.entries(), [&base](const auto& entry) { return entry.first.colour_id == base.colour_id; });
    if (base.plates > 0 && !owns_colour) {
        lines.print(
            std::format("  note: no {} in stock, so the whole base will be on the buy list; pick an owned colour "
                        "with --base-color",
                        colour_name(base.colour_id)));
    }
    return std::move(loading.stock);
}

/// The options with the boxes scaled to the real size, and the line Python prints about it.
/// @param settings the settings; their options are changed.
/// @param lines takes the line.
void scale_boxes_of(BuildSettings& settings, RunLines& lines) {
    const int target = settings.input.target_studs;
    if (!settings.boxes_for_studs.has_value() || *settings.boxes_for_studs == 0 ||
        *settings.boxes_for_studs == target) {
        return;
    }
    const double factor = static_cast<double>(target) / *settings.boxes_for_studs;
    settings.options = scale_boxes(std::move(settings.options), factor);
    std::string accents = "[";
    for (const AccentOption& accent : settings.options.colour.accents) {
        accents += std::format("{}{}", accents.size() > 1 ? ", " : "", pipeline::box_slices_text(accent.box));
    }
    const std::optional<Box>& thicken_box = settings.options.shape.thicken_box;
    lines.print(std::format("Boxes scaled x{:.3f} (written for {} studs, building {}): thicken {}, accents {}]", factor,
                            *settings.boxes_for_studs, target,
                            thicken_box.has_value() ? pipeline::box_slices_text(*thicken_box) : "None", accents));
}

/// One run, from the checked arguments to the files.
/// @param arguments the checked command line.
/// @param lines takes the lines.
/// @return the size of the built model.
pipeline::RunSummary run_checked(const ParsedArguments& arguments, RunLines& lines) {
    BuildSettings settings = settings_from_arguments(arguments);
    std::optional<Stock> stock;
    if (settings.stock_path.has_value()) {
        stock = load_stock(*settings.stock_path, settings.options.base, lines);
    }
    scale_boxes_of(settings, lines);
    const std::filesystem::path font_dir = settings.font_dir.value_or(std::filesystem::path(FONT_DIR));
    const instructions::Font font = instructions::Font::from_file(font_dir / std::string(FONT_FILE_NAME));
    return pipeline::run_build(
        {
            .input = settings.input,
            .options = settings.options,
            .outdir = settings.outdir,
            .save_model_json = settings.save_model_json,
            .font = &font,
        },
        stock, [&lines](const std::string& line) { lines.print(line); });
}

/// The text without the line end at its end.
/// @param text the text.
/// @return the text without a final line end.
std::string trimmed_line_end(std::string text) {
    while (text.ends_with('\n')) {
        text.pop_back();
    }
    return text;
}

/// What a run ends with.
/// @param exit_code one of the EXIT_ constants.
/// @param lines the lines printed so far.
/// @param errors the text for standard error.
/// @param summary the size of the built model; zero when nothing was built.
/// @return the result.
CommandResult make_result(int exit_code, const RunLines& lines, std::string errors,
                          const pipeline::RunSummary& summary) {
    return {.exit_code = exit_code, .output = lines.output(), .errors = std::move(errors), .summary = summary};
}

/// Runs a build whose command line is read and checked; an error of the build ends it with the exit code.
CommandResult run_checked_command(const ParsedArguments& checked, std::span<const std::string_view> arguments,
                                  RunLines& lines) {
    if (!checked.flag("--no-log")) {
        lines.start_log_file(checked.text("--outdir").value_or(""), arguments);
    }
    pipeline::RunSummary summary;
    try {
        summary = run_checked(checked, lines);
    } catch (const OptionError& error) {
        lines.log_error(error.what());
        return make_result(EXIT_FAILED, lines, std::format("{}\n", error.what()), {});
    } catch (const Error& error) {
        lines.log_error(std::format("error: {}", error.what()));
        return make_result(EXIT_FAILED, lines, std::format("error: {}\n", error.what()), {});
    }
    return make_result(EXIT_SUCCEEDED, lines, "", summary);
}

}  // namespace

BuildSettings read_settings(std::span<const std::string_view> arguments) {
    CommandWords words = read_command_words(arguments);
    return settings_from_arguments(ParsedArguments(std::move(words.input), std::move(words.given)));
}

CommandResult run_command_line(std::span<const std::string_view> arguments, const pipeline::LogSink& echo) {
    RunLines lines(echo);
    try {
        CommandWords words = read_command_words(arguments);
        if (words.wants_help) {
            lines.print(trimmed_line_end(words.help));
            return make_result(EXIT_SUCCEEDED, lines, "", {});
        }
        const ParsedArguments checked(std::move(words.input), std::move(words.given));
        return run_checked_command(checked, arguments, lines);
    } catch (const UsageError& error) {
        return make_result(EXIT_WRONG_USAGE, lines,
                           std::format("{}\n{}: error: {}\n", usage_line(), PROGRAM_NAME, error.what()), {});
    }
}

}  // namespace itb::cli
