// Python's and numpy's text of lists, dicts and arrays (itb/core/python_repr.hpp); the expected texts are what
// Python 3.12 and numpy print for the same values.

#include "itb/core/python_repr.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace {

TEST(PythonValueRepr, ListsOfTextAndNumbersAreWrittenAsPythonWritesThem) {
    EXPECT_EQ(itb::python_text_list({"Red", "Dark Azure"}), "['Red', 'Dark Azure']");
    EXPECT_EQ(itb::python_text_list({}), "[]");
    EXPECT_EQ(itb::python_int_list({3, -1, 10}), "[3, -1, 10]");
}

TEST(PythonValueRepr, NumpyIntegersInAListShowTheirType) {
    EXPECT_EQ(itb::numpy_uint8_list({6, 11}), "[np.uint8(6), np.uint8(11)]");
}

TEST(PythonValueRepr, CellsAreTuplesInZYXOrder) {
    EXPECT_EQ(itb::python_cell_list({{.z = 1, .y = 2, .x = 3}, {.z = 0, .y = 0, .x = 4}}), "[(1, 2, 3), (0, 0, 4)]");
}

TEST(PythonValueRepr, ACountDictQuotesItsKeys) {
    const std::vector<std::pair<std::string, std::int64_t>> counts{{"Black", 12}, {"Red", 3}};
    EXPECT_EQ(itb::python_count_dict(counts), "{'Black': 12, 'Red': 3}");
    EXPECT_EQ(itb::python_count_dict({}), "{}");
}

TEST(PythonValueRepr, AFloatArrayIsPaddedAsNumpyPrintsIt) {
    EXPECT_EQ(itb::numpy_float_array({0.0, 0.0, 0.0}), "[0. 0. 0.]");
    EXPECT_EQ(itb::numpy_float_array({8.0, 8.0, 8.0}), "[8. 8. 8.]");
    EXPECT_EQ(itb::numpy_float_array({-12.5, 3.25, 100.0}), "[-12.5    3.25 100.  ]");
}

}  // namespace
