// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from CPython 3.12 and 3.13 (PSF-2.0); not linked. Credit: THIRD_PARTY_NOTICES.md.

#include "itb/numeric/random/python_random.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <random>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/numeric/random/random_double.hpp"

// CPython 3.12: Modules/_randommodule.c (random_seed: the words of abs(seed), init_genrand, init_by_array;
// random_random) and Lib/random.py (Random.choices). The state words are uint32_t, so every product and sum wraps
// modulo 2^32 as in the C code.
namespace itb::numeric {
namespace {

using MersenneState = std::array<std::uint32_t, std::mt19937::state_size>;

constexpr std::uint32_t GENRAND_MULTIPLIER = 1812433253U;       // init_genrand (std::mt19937's own seeding)
constexpr std::uint32_t INIT_BY_ARRAY_BASE_SEED = 19650218U;    // init_by_array starts from init_genrand of this
constexpr std::uint32_t KEY_MIXING_MULTIPLIER = 1664525U;       // first pass of init_by_array: mixes the key in
constexpr std::uint32_t FINAL_MIXING_MULTIPLIER = 1566083941U;  // second pass of init_by_array
constexpr unsigned SEED_MIXING_SHIFT = 30;                      // word ^ (word >> 30) in every pass
constexpr std::uint32_t TOP_BIT_ONLY = 0x80000000U;             // word 0 at the end: the state is never all zero
constexpr unsigned WORD_BITS = 32;                              // the seed is split into 32-bit key words
constexpr std::uint64_t LOW_WORD_MASK = 0xFFFFFFFFU;

static_assert(GENRAND_MULTIPLIER == std::mt19937::initialization_multiplier);

std::uint32_t mix_word(std::uint32_t word) {
    return word ^ (word >> SEED_MIXING_SHIFT);
}

/// init_genrand(seed): the state std::mt19937(seed) starts from.
MersenneState make_genrand_state(std::uint32_t seed) {
    MersenneState state{};
    state.front() = seed;
    for (std::size_t index = 1; index < state.size(); ++index) {
        state.at(index) = (GENRAND_MULTIPLIER * mix_word(state.at(index - 1))) + static_cast<std::uint32_t>(index);
    }
    return state;
}

/// The next word index of init_by_array's walk: 1 .. 623; on wrapping, word 0 becomes a copy of the last word.
std::size_t next_mixing_index(MersenneState& state, std::size_t index) {
    const std::size_t next_index = index + 1;
    if (next_index < state.size()) {
        return next_index;
    }
    state.front() = state.back();
    return 1;
}

/// init_by_array's first pass: max(624, key length) steps, each mixing the previous word and one key word (and its
/// index) into the current word. Returns the word index where the second pass starts.
std::size_t mix_in_key(MersenneState& state, const std::vector<std::uint32_t>& key) {
    std::size_t index = 1;
    std::size_t key_index = 0;
    for (std::size_t step = std::max(state.size(), key.size()); step > 0; --step) {
        const std::uint32_t mixed = state.at(index) ^ (mix_word(state.at(index - 1)) * KEY_MIXING_MULTIPLIER);
        state.at(index) = mixed + key.at(key_index) + static_cast<std::uint32_t>(key_index);
        index = next_mixing_index(state, index);
        key_index = key_index + 1 < key.size() ? key_index + 1 : 0;
    }
    return index;
}

/// init_by_array's second pass: 623 steps, each mixing the previous word into the current one minus its index.
void mix_again(MersenneState& state, std::size_t index) {
    for (std::size_t step = state.size() - 1; step > 0; --step) {
        const std::uint32_t mixed = state.at(index) ^ (mix_word(state.at(index - 1)) * FINAL_MIXING_MULTIPLIER);
        state.at(index) = mixed - static_cast<std::uint32_t>(index);
        index = next_mixing_index(state, index);
    }
}

/// CPython's init_by_array(key): the state random.Random starts from.
MersenneState make_init_by_array_state(const std::vector<std::uint32_t>& key) {
    MersenneState state = make_genrand_state(INIT_BY_ARRAY_BASE_SEED);
    mix_again(state, mix_in_key(state, key));
    state.front() = TOP_BIT_ONLY;
    return state;
}

/// A seed sequence for std::mt19937::seed that hands over init_by_array's state word for word: with 32-bit words the
/// standard engine takes the generated values as its state, unchanged (only an all-zero state would be changed, and
/// word 0 is never zero). Only the members the engine uses: result_type and generate.
class InitByArraySeedSequence {
public:
    // NOLINTNEXTLINE(readability-identifier-naming): the name the standard's seed-sequence requirements demand
    using result_type = std::uint32_t;

    explicit InitByArraySeedSequence(const std::vector<std::uint32_t>& key) : state_(make_init_by_array_state(key)) {}

    template <typename Iterator>
    void generate(Iterator first, Iterator last) const {
        if (std::cmp_not_equal(std::distance(first, last), state_.size())) {
            throw Error("init_by_array: the engine asked for another number of state words than 624");
        }
        std::ranges::copy(state_, first);
    }

private:
    MersenneState state_;
};

/// The 32-bit words of the seed, low word first; one word below 2^32 (CPython: (bits - 1) / 32 + 1, at least 1).
std::vector<std::uint32_t> split_seed_into_words(std::uint64_t seed_magnitude) {
    const std::uint64_t high_word = seed_magnitude >> WORD_BITS;
    std::vector<std::uint32_t> words{static_cast<std::uint32_t>(seed_magnitude & LOW_WORD_MASK)};
    if (high_word != 0) {
        words.push_back(static_cast<std::uint32_t>(high_word));
    }
    return words;
}

std::mt19937 make_python_seeded_engine(std::uint64_t seed_magnitude) {
    InitByArraySeedSequence seed_sequence(split_seed_into_words(seed_magnitude));
    return std::mt19937(seed_sequence);
}

}  // namespace

PythonRandom::PythonRandom(std::uint64_t seed_magnitude) : engine_(make_python_seeded_engine(seed_magnitude)) {}

double PythonRandom::random() {
    return random_double_53bit(engine_);
}

std::size_t PythonRandom::choices(std::span<const double> weights) {
    if (weights.empty()) {
        throw Error("choices: no weights (CPython: IndexError)");
    }
    std::vector<double> cumulative_weights(weights.size());
    std::partial_sum(weights.begin(), weights.end(), cumulative_weights.begin());
    const double total = cumulative_weights.back() + 0.0;
    if (!(total > 0.0) || !std::isfinite(total)) {
        throw Error("choices: the total of the weights must be greater than zero and finite (CPython: ValueError)");
    }
    const double position = random() * total;
    const std::span<const double> searched = std::span<const double>(cumulative_weights).first(weights.size() - 1);
    return static_cast<std::size_t>(
        std::ranges::distance(searched.begin(), std::ranges::upper_bound(searched, position)));
}

}  // namespace itb::numeric
