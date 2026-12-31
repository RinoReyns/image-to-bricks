#include "itb/capi/option_arguments.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::capi::option_words;
using Words = std::vector<std::string>;

TEST(OptionArguments, NoTextAndAnEmptyObjectGiveNoWords) {
    EXPECT_TRUE(option_words("").empty());
    EXPECT_TRUE(option_words("{}").empty());
}

TEST(OptionArguments, ANumberAndAStringAreValuesOfTheirOption) {
    EXPECT_EQ(option_words(R"({"--target-studs": 32, "base-shape": "rounded"})"),
              (Words{"--target-studs", "32", "--base-shape", "rounded"}));
}

TEST(OptionArguments, ANegativeWholeNumberAndADecimalKeepTheirText) {
    EXPECT_EQ(option_words(R"({"rotate-x": -90, "base-margin": 1.5})"),
              (Words{"--base-margin", "1.5", "--rotate-x", "-90"}));
}

TEST(OptionArguments, TrueIsAFlagAndFalseOrNullLeaveTheOptionOut) {
    EXPECT_EQ(option_words(R"({"hollow": true, "pdf": false, "no-views": null})"), (Words{"--hollow"}));
}

TEST(OptionArguments, AListOptionIsRepeatedForEachElement) {
    EXPECT_EQ(option_words(R"({"drop-box": ["1:2,3:4,5:6", "7:8,9:10,11:12"]})"),
              (Words{"--drop-box", "1:2,3:4,5:6", "--drop-box", "7:8,9:10,11:12"}));
}

TEST(OptionArguments, ASingleValueOfAListOptionIsEnough) {
    EXPECT_EQ(option_words(R"({"drop-box": "1:2,3:4,5:6"})"), (Words{"--drop-box", "1:2,3:4,5:6"}));
}

TEST(OptionArguments, APairOptionTakesItsTwoValues) {
    EXPECT_EQ(option_words(R"({"carve-gap": [0.2, 0.4]})"), (Words{"--carve-gap", "0.2", "0.4"}));
}

TEST(OptionArguments, AnUnknownOptionIsRefusedByName) {
    try {
        static_cast<void>(option_words(R"({"no-such-option": 1})"));
        FAIL() << "no error";
    } catch (const itb::Error& error) {
        EXPECT_STREQ(error.what(), "unknown option 'no-such-option'");
    }
}

TEST(OptionArguments, TheOutputFolderIsNotAnOption) {
    EXPECT_THROW(static_cast<void>(option_words(R"({"outdir": "x"})")), itb::Error);
}

TEST(OptionArguments, TextThatIsNotAnObjectIsRefused) {
    EXPECT_THROW(static_cast<void>(option_words("{")), itb::Error);
    EXPECT_THROW(static_cast<void>(option_words("[1, 2]")), itb::Error);
}

TEST(OptionArguments, AValueOfTheWrongShapeIsRefused) {
    EXPECT_THROW(static_cast<void>(option_words(R"({"hollow": 1})")), itb::Error);
    EXPECT_THROW(static_cast<void>(option_words(R"({"target-studs": [1]})")), itb::Error);
    EXPECT_THROW(static_cast<void>(option_words(R"({"carve-gap": [0.2]})")), itb::Error);
    EXPECT_THROW(static_cast<void>(option_words(R"({"target-studs": {"a": 1}})")), itb::Error);
}

}  // namespace
