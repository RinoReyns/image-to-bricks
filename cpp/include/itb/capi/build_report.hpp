#ifndef ITB_CAPI_BUILD_REPORT_HPP
#define ITB_CAPI_BUILD_REPORT_HPP

/// @file
/// The result text of `itb_build`: what a run built and wrote, as JSON.

#include <filesystem>
#include <string>

#include "itb/pipeline/run_build.hpp"

namespace itb::capi {

/// The JSON object {"pieces", "layers", "files", "warnings"} of a finished run.
/// @param summary the size of the built model.
/// @param outdir the output folder; its files are listed.
/// @param console_output every line the run printed, joined by line ends; its WARNING lines are listed.
/// @return the JSON text, on one line.
/// @throws std::filesystem::filesystem_error when the folder cannot be read.
[[nodiscard]] std::string build_report_json(const pipeline::RunSummary& summary, const std::filesystem::path& outdir,
                                            const std::string& console_output);

}  // namespace itb::capi

#endif  // ITB_CAPI_BUILD_REPORT_HPP
