#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/plane.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {
namespace {

using packing::Rect;

constexpr int PLATE_HEIGHT_PLATES = 1;                       // a tie is one plate high
constexpr std::array<int, 4> TIE_AREA_CAPS = {0, 16, 8, 4};  // 0 = no cap; Python's (None, 16, 8, 4)

/// Places the plates of the chosen ties; a bought one gets the fallback colour and is taken from the stock.
/// @param chosen the ties.
/// @param supply where the ties come from.
/// @param z the layer.
/// @return the plates.
[[nodiscard]] std::vector<PlacedBrick> place_ties(const std::vector<ChosenTie>& chosen, const TieSupply& supply,
                                                  int z) {
    std::vector<PlacedBrick> pieces;
    pieces.reserve(chosen.size());
    for (const ChosenTie& tie : chosen) {
        const Rect& rect = tie.candidate.rect;
        int const colour = tie.colour.value_or(supply.fallback_colour);
        if (!tie.colour.has_value() && supply.stock != nullptr) {
            take_piece(*supply.stock, make_key(PLATE_HEIGHT_PLATES, rect.width, rect.depth, colour));
        }
        pieces.push_back({
            .x = rect.x,
            .y = rect.y,
            .z = z,
            .w = rect.width,
            .d = rect.depth,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = colour,
        });
    }
    return pieces;
}

/// Ranks a pass: fewer open requirements, fewer pieces, fewer pieces bought.
using CapRank = std::tuple<std::size_t, std::size_t, std::int64_t>;

/// One pass over the strict candidates with a cap on the tie area.
struct CapPass {
    TieLayer layer;              ///< the ties of the pass
    CapRank rank{0, 0, 0};       ///< how good it is; smaller is better
    std::optional<Stock> stock;  ///< the stock fork after the pass
};

/// Picks requirements by index.
/// @param reqs the requirements.
/// @param indices the indices, inside the list.
/// @return the requirements at those indices.
[[nodiscard]] std::vector<Requirement> requirements_at(const std::vector<Requirement>& reqs,
                                                       const std::vector<int>& indices) {
    std::vector<Requirement> picked;
    picked.reserve(indices.size());
    for (const int index : indices) {
        picked.push_back(reqs.at(static_cast<std::size_t>(index)));
    }
    return picked;
}

/// Limits the strict candidates to an area.
/// @param all the strict and relaxed candidates.
/// @param cap the largest tie area; 0 for no cap.
/// @return the candidates with the strict ones within the cap.
[[nodiscard]] TieCandidates capped(const TieCandidates& all, int cap) {
    TieCandidates allowed{.strict = {}, .relaxed = all.relaxed};
    std::ranges::copy_if(all.strict, std::back_inserter(allowed.strict), [&](const TieCandidate& candidate) {
        return cap == 0 || candidate.rect.width * candidate.rect.depth <= cap;
    });
    return allowed;
}

/// What the passes of one tie layer share.
struct CapJob {
    const Plane<std::uint8_t>* mask{nullptr};       ///< the cells of the layer
    const TieCandidates* all{nullptr};              ///< the strict and relaxed candidates
    const std::vector<Requirement>* reqs{nullptr};  ///< the requirements
    int z{0};                                       ///< the layer
};

/// Packs the tie layer with the strict candidates limited to an area.
/// @param job the layer, its candidates and requirements.
/// @param supply where the ties come from.
/// @param cap the largest tie area; 0 for no cap.
/// @return the pass.
[[nodiscard]] CapPass pack_with_cap(const CapJob& job, const TieSupply& supply, int cap) {
    const Plane<std::uint8_t>& mask = *job.mask;
    const TieCandidates& all = *job.all;
    const std::vector<Requirement>& reqs = *job.reqs;
    const int z = job.z;
    CapPass pass;
    if (supply.stock != nullptr) {
        pass.stock = *supply.stock;
    }
    const TieSupply pass_supply{
        .stock = pass.stock.has_value() ? &*pass.stock : nullptr,
        .buy_sizes = supply.buy_sizes,
        .fallback_colour = supply.fallback_colour,
    };
    const ChosenTies chosen = choose_ties(mask, capped(all, cap), reqs.size(), pass_supply);
    pass.layer = {
        .pieces = place_ties(chosen.ties, pass_supply, z),
        .requirement_count = reqs.size(),
        .open = requirements_at(reqs, chosen.open),
    };
    pass.rank = {chosen.open.size(), pass.layer.pieces.size(), pass.stock.has_value() ? need_total(*pass.stock) : 0};
    return pass;
}

}  // namespace

TieLayer pack_tie_layer(const Plane<std::uint8_t>& mask, const Plane<std::int32_t>& upper_ids, int z,
                        const TieSupply& supply, const TieRules& rules) {
    const std::vector<Requirement> reqs = requirements(upper_ids, mask, rules.tie_every, z == 0);
    const TieCandidates all = tie_candidates(mask, upper_ids, rules.sizes, reqs, rules.min_studs);
    std::optional<CapRank> best_rank;
    TieLayer best;
    std::optional<Stock> best_stock;
    for (const int cap : TIE_AREA_CAPS) {
        CapPass pass = pack_with_cap({.mask = &mask, .all = &all, .reqs = &reqs, .z = z}, supply, cap);
        if (!best_rank.has_value() || pass.rank < *best_rank) {
            best_rank = pass.rank;
            best = std::move(pass.layer);
            best_stock = std::move(pass.stock);
        }
    }
    if (supply.stock != nullptr && best_stock.has_value()) {
        supply.stock->used = best_stock->used;
    }
    return best;
}

}  // namespace itb::base
