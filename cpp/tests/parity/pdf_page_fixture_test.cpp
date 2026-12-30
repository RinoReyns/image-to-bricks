// P7.5: the pages of the instruction PDF of the golden robot (with the public stock) and the golden bear, laid out
// from the committed model files (cpp/tools/parity/pdf_page_fixtures.py). Every text, filled rectangle, line and
// picture of every page is a record as the tool writes it from reportlab's page code; each page's records have
// Python's count by kind and sha256.

#include <gtest/gtest.h>
#include <picosha2.h>

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "itb/core/model_json.hpp"
#include "itb/core/stock.hpp"
#include "itb/instructions/instruction_pdf.hpp"
#include "itb/instructions/pdf_fonts.hpp"
#include "itb/instructions/pdf_page.hpp"
#include "itb/instructions/step_pictures.hpp"
#include "itb/instructions/subassembly_pictures.hpp"
#include "picture_fixture.hpp"
#include "unit/test_font.hpp"

namespace {

using itb::instructions::PdfColour;
using itb::instructions::PdfPage;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::size_t DIGEST_HEX_DIGITS = 16;
/// The first letters of the records, in the order the fixture counts them: texts, pictures, rectangles, lines.
constexpr std::string_view RECORD_KINDS = "TPRL";

/// pdf_page_fixtures.number: to 0.01 point, never "-0.00".
std::string number(double value) {
    const std::string text = std::format("{:.2f}", value);
    return text == "-0.00" ? "0.00" : text;
}

std::string colour(const PdfColour& rgb) {
    return std::format("{:.3f} {:.3f} {:.3f}", rgb.red, rgb.green, rgb.blue);
}

/// The record of one item, as pdf_page_fixtures.PageReader writes it; none for an empty text.
struct RecordWriter {
    std::optional<std::string> operator()(const itb::instructions::PageText& text) const {
        if (text.text.empty()) {
            return std::nullopt;
        }
        return std::format("T {} {} {} {:g} {} {:.3f} {}", number(text.origin.x), number(text.origin.y),
                           itb::instructions::pdf_font_name(text.font), text.font_size, colour(text.colour),
                           text.word_space, text.text);
    }

    std::optional<std::string> operator()(const itb::instructions::PagePicture& picture) const {
        const auto& box = picture.box;
        return std::format("P {} {} {} {} {}", number(box.corner.x), number(box.corner.y), number(box.width),
                           number(box.height), picture.path);
    }

    std::optional<std::string> operator()(const itb::instructions::PageRectangle& rectangle) const {
        const auto& box = rectangle.box;
        return std::format("R {} {} {} {} {}", number(box.corner.x), number(box.corner.y), number(box.width),
                           number(box.height), colour(rectangle.colour));
    }

    std::optional<std::string> operator()(const itb::instructions::PageLine& line) const {
        return std::format("L {} {} {} {} {} {}", number(line.start.x), number(line.start.y), number(line.end.x),
                           number(line.end.y), number(line.width), colour(line.colour));
    }
};

/// pdf_page_fixtures.page_line of one laid-out page.
std::string page_line(std::string_view case_name, std::size_t page_number, const PdfPage& page) {
    std::string records;
    std::vector<std::size_t> counts(RECORD_KINDS.size(), 0);
    for (const itb::instructions::PageItem& item : page.items) {
        const std::optional<std::string> record = std::visit(RecordWriter{}, item);
        if (record.has_value()) {
            records += *record + "\n";
            ++counts.at(RECORD_KINDS.find(record->front()));
        }
    }
    const std::string digest = picosha2::hash256_hex_string(records.begin(), records.end());
    return std::format("{} {} {} {} {} {} {}", case_name, page_number, counts.at(0), counts.at(1), counts.at(2),
                       counts.at(3), digest.substr(0, DIGEST_HEX_DIGITS));
}

/// The fixture line of every page.
std::vector<std::string> lines_of_pages(const std::string& case_name, const std::vector<PdfPage>& pages) {
    std::vector<std::string> lines;
    lines.reserve(pages.size());
    for (std::size_t page = 0; page < pages.size(); ++page) {
        lines.push_back(page_line(case_name, page + 1, pages.at(page)));
    }
    return lines;
}

/// The fixture lines of a golden case's laid-out PDF, its pictures drawn as save_outputs draws them.
std::vector<std::string> page_lines(const std::string& case_name, bool has_stock) {
    const std::filesystem::path model_file =
        std::filesystem::path(PARITY_DATA_DIR) / case_name / "build_model.model.json";
    const itb::LegoModel model = itb::parse_model_json_text(itb::tests::read_text(model_file));
    const itb::analysis::Build plan = itb::analysis::plan_build(model.bricks);
    const auto& font = itb::tests::dejavu_sans();
    const auto layer_maps = itb::instructions::build_layer_pictures(model, plan, true, font);
    const auto subassembly_pictures = itb::instructions::subassembly_pictures(model, plan, true, font);
    const auto isometric_views = itb::instructions::isometric_view_pictures(model, case_name, font);
    const auto step_views = itb::instructions::cumulative_layer_pictures(model, plan, font);
    itb::instructions::InstructionPdfInput input{
        .model = &model,
        .plan = &plan,
        .model_name = case_name,
        .is_owned = std::nullopt,
        .pictures =
            {
                .layer_maps = layer_maps,
                .step_views = step_views,
                .subassembly_pictures = subassembly_pictures,
                .cover = &isometric_views.back(),
            },
    };
    if (has_stock) {
        const auto stock = itb::load_stock_file(std::filesystem::path(TEST_DATA_DIR) / "stock.csv");
        input.is_owned = itb::analysis::allocate_owned_pieces(model.bricks, stock.stock);
    }
    return lines_of_pages(case_name, itb::instructions::instruction_pages(input));
}

/// The committed lines of one case.
std::vector<std::string> recorded_lines(std::string_view case_name) {
    std::vector<std::string> lines;
    for (std::string& line :
         itb::tests::fixture_lines(std::filesystem::path(PARITY_DATA_DIR) / "views" / "instruction_pdf_pages.txt")) {
        if (line.starts_with(std::string{case_name} + " ")) {
            lines.push_back(std::move(line));
        }
    }
    return lines;
}

TEST(PdfPageFixture, EveryPageOfTheGoldenRobotWithTheStockIsDrawnAsPythonDrawsIt) {
    EXPECT_EQ(page_lines("robot", true), recorded_lines("robot"));
}

TEST(PdfPageFixture, EveryPageOfTheGoldenBearWithoutAStockIsDrawnAsPythonDrawsIt) {
    EXPECT_EQ(page_lines("bear", false), recorded_lines("bear"));
}

}  // namespace
