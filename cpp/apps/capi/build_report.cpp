#include "itb/capi/build_report.hpp"

#include <algorithm>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "itb/pipeline/run_build.hpp"

namespace itb::capi {
namespace {

constexpr std::string_view WARNING_MARK = "WARNING";

/// The files below the folder, as paths relative to it with "/", in alphabetical order.
std::vector<std::string> files_below(const std::filesystem::path& folder) {
    std::vector<std::string> files;
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.is_regular_file()) {
            files.push_back(entry.path().lexically_relative(folder).generic_string());
        }
    }
    std::ranges::sort(files);
    return files;
}

/// The lines of the text that contain the warning mark.
std::vector<std::string> warning_lines(const std::string& console_output) {
    std::vector<std::string> warnings;
    std::istringstream lines(console_output);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.find(WARNING_MARK) != std::string::npos) {
            warnings.push_back(line);
        }
    }
    return warnings;
}

}  // namespace

std::string build_report_json(const pipeline::RunSummary& summary, const std::filesystem::path& outdir,
                              const std::string& console_output) {
    const nlohmann::ordered_json report{
        {"pieces", summary.piece_count},
        {"layers", summary.layer_count},
        {"files", files_below(outdir)},
        {"warnings", warning_lines(console_output)},
    };
    return report.dump();
}

}  // namespace itb::capi
