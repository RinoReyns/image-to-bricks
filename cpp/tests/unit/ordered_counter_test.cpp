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

TEST(OrderedCounter, EraseRemovesAKeySoItComesBackLast) {
    OrderedCounter<std::string> counter;
    counter.add("pear", 1);
    counter.add("apple", 2);
    counter.add("plum", 3);
    counter.erase("pear");
    counter.erase("missing");
    EXPECT_EQ(counter.entries(), (Entries{{"apple", 2}, {"plum", 3}}));
    EXPECT_EQ(counter.count("plum"), 3);
    counter.add("pear", 4);
    EXPECT_EQ(counter.entries(), (Entries{{"apple", 2}, {"plum", 3}, {"pear", 4}}));
}

}  // namespace
