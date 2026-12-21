#ifndef ITB_TESTS_PARITY_GRID_CHECKS_HPP
#define ITB_TESTS_PARITY_GRID_CHECKS_HPP

/// @file
/// Checks shared by the voxel parity tests: cell grids and float64 values compared exactly, each with its metric line
/// (PLAN.md 4.2.1, "P3 voxels"), and the mesh of a stage file.

#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <string_view>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/mesh/triangle_mesh.hpp"
#include "parity/fixture.hpp"

namespace itb::parity {

/// The cells whose values differ.
/// @param expected the reference grid.
/// @param actual the grid of the C++ code.
/// @return the count; infinite when the shapes differ.
[[nodiscard]] double count_cells_differing(const Grid3D<std::uint8_t>& expected, const Grid3D<std::uint8_t>& actual);

/// Where a voxel metric belongs: its phase and case.
struct VoxelCheck {
    std::string_view phase;      ///< the phase of PLAN.md 4.2.1
    std::string_view case_name;  ///< the golden or synthetic case
};

/// Prints the metric "cells differing" (tolerance 0) and expects no difference.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected the reference grid.
/// @param actual the grid of the C++ code.
void check_cells(const VoxelCheck& check, std::string_view what, const Grid3D<std::uint8_t>& expected,
                 const Grid3D<std::uint8_t>& actual);

/// Prints the metric "values not bit-identical" (tolerance 0; another number of values counts as infinite) and
/// expects no difference.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected the reference values.
/// @param actual the values of the C++ code.
void check_values(const VoxelCheck& check, std::string_view what, const std::vector<double>& expected,
                  const std::vector<double>& actual);

/// The mesh of a JSON object with the arrays "vertices" and "faces".
/// @param fixture the stage file that names the arrays.
/// @param mesh_entry the object.
/// @return the mesh, without colours.
[[nodiscard]] mesh::TriangleMesh read_mesh(const Fixture& fixture, const nlohmann::json& mesh_entry);

/// A position as a list of its three values.
/// @param point the position.
/// @return x, y and z.
[[nodiscard]] std::vector<double> to_values(const mesh::Point& point);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_GRID_CHECKS_HPP
