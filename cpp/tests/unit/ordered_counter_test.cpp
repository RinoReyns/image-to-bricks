#include "itb/core/ordered_counter.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace {

using itb::OrderedCounter;
using Entries = std::vector<std::pair<std::string, std::int64_t>>;

TEST(OrderedCounter, KeysStayInTheOrderOfTheirFirstAddition) {
    OrderedCounter<std::string> counter;
    counter.add("pear", 1);
    counter.add("apple", 2);
    counter.add("pear", 3);
    EXPECT_EQ(counter.entries(), (Entries{{"pear", 4}, {"apple", 2}}));
}

TEST(OrderedCounter, AnAmountOfZeroStillListsTheKey) {
    OrderedCounter<std::string> counter;
    counter.add("none", 0);
    EXPECT_EQ(counter.entries(), (Entries{{"none", 0}}));
}

TEST(OrderedCounter, AKeyThatWasNeverAddedCountsZero) {
    OrderedCounter<std::string> counter;
    counter.add("here", 5);
    EXPECT_EQ(counter.count("here"), 5);
    EXPECT_EQ(counter.count("missing"), 0);
    EXPECT_EQ(counter.entries().size(), 1U);
}

TEST(OrderedCounter, TotalSumsEveryCountIncludingNegativeOnes) {
    OrderedCounter<int> counter;
    counter.add(1, 10);
    counter.add(2, -3);
    EXPECT_EQ(counter.total(), 7);
    EXPECT_EQ(OrderedCounter<int>{}.total(), 0);
}

}  // namespace
