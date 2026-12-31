#include "parity/canonical_fingerprint.hpp"

#include <picosha2.h>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "itb/core/model.hpp"

namespace itb::parity {

std::string canonical_piece_text(const std::vector<PlacedBrick>& pieces) {
    std::vector<std::string> lines;
    lines.reserve(pieces.size());
    for (const PlacedBrick& piece : pieces) {
        lines.push_back(std::format("{} {} {} {} {} {} {} {}\n", piece.x, piece.y, piece.z, piece.w, piece.d,
                                    piece.h_plates, piece.colour, piece.notch));
    }
    std::ranges::sort(lines);
    std::string text;
    for (const std::string& line : lines) {
        text += line;
    }
    return text;
}

std::string canonical_fingerprint(const std::vector<PlacedBrick>& pieces) {
    const std::string text = canonical_piece_text(pieces);
    return picosha2::hash256_hex_string(text.begin(), text.end());
}

}  // namespace itb::parity
