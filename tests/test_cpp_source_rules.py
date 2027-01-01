"""cpp/tools/check_source_rules.py: the source rules of the C++ port, on small synthetic cpp/ folders and on the
project's own cpp/ folder."""

import contextlib
import io
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

import check_source_rules

NOTHING_ALLOWED: dict[str, str] = {}


def make_cpp_tree(text_by_path: dict[str, str]) -> Path:
    """New temporary cpp/ folder with the given files (path relative to it -> content)."""
    cpp_dir = Path(support.make_temp_dir("source_rules"))
    for relative_path, text in text_by_path.items():
        file_path = cpp_dir / relative_path
        file_path.parent.mkdir(parents=True, exist_ok=True)
        file_path.write_text(text, encoding="utf-8")
    return cpp_dir


def list_flagged_lines(text_by_path: dict[str, str], unordered_allowed: dict[str, str] = NOTHING_ALLOWED) -> list[str]:
    """Every finding of a synthetic cpp/ folder as "path:line"."""
    findings = check_source_rules.check_tree(make_cpp_tree(text_by_path), unordered_allowed)
    return [f"{finding.file_path}:{finding.line_number}" for finding in findings]


def test_a_file_over_the_line_limit_fails() -> None:
    longest_allowed = "int x;\n" * 600
    flagged = list_flagged_lines({"src/ok.cpp": longest_allowed, "src/long.cpp": longest_allowed + "int y;\n"})
    assert flagged == ["src/long.cpp:601"], flagged


def test_the_work_folders_of_the_android_build_are_not_checked() -> None:
    long_text = "int x;\n" * 601
    paths = [
        "platforms/android/library/.cxx/Release/a/CompilerId.cpp",
        "platforms/android/library/build/generated/b.cpp",
        "platforms/android/.gradle/c.cpp",
        "platforms/android/library/src/main/cpp/own.cpp",
    ]
    flagged = list_flagged_lines(dict.fromkeys(paths, long_text))
    assert flagged == ["platforms/android/library/src/main/cpp/own.cpp:601"], flagged


def test_the_line_limit_covers_cmake_and_python_but_not_presets() -> None:
    long_text = "\n" * 601
    paths = ["cmake/A.cmake", "CMakeLists.txt", "tools/a.py", "CMakePresets.json"]
    flagged = list_flagged_lines(dict.fromkeys(paths, long_text))
    assert flagged == ["CMakeLists.txt:601", "cmake/A.cmake:601", "tools/a.py:601"], flagged


def test_nolint_without_check_names_or_reason_fails() -> None:
    source = "\n".join(
        [
            "a(); // NOLINT",
            "b(); // NOLINT(bugprone-branch-clone)",
            "c(); // NOLINT: it is fine",
            "// NOLINTNEXTLINE(*): everything",
            "// NOLINTBEGIN(misc-include-cleaner):",
        ]
    )
    flagged = list_flagged_lines({"tests/unit/a.cpp": source})
    assert flagged == [f"tests/unit/a.cpp:{line_number}" for line_number in range(1, 6)], flagged


def test_nolint_with_check_names_and_reason_passes() -> None:
    source = "\n".join(
        [
            "a(); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): raw bytes of a fixture file",
            "// NOLINTNEXTLINE(misc-include-cleaner, bugprone-branch-clone): two checks, one reason",
            "// NOLINTBEGIN(cert-err58-cpp): reason",
            "// NOLINTEND(cert-err58-cpp): reason",
        ]
    )
    assert list_flagged_lines({"src/numeric/a.cpp": source}) == []


def test_standard_random_numbers_fail_in_all_cpp_code() -> None:
    source = "int a = std::rand();\nstd::srand(1);\nstd::uniform_real_distribution<double> d;\n"
    flagged = list_flagged_lines({"tests/unit/a.cpp": source})
    assert flagged == ["tests/unit/a.cpp:1", "tests/unit/a.cpp:2", "tests/unit/a.cpp:3"], flagged


def test_unordered_containers_fail_only_in_output_code() -> None:
    source = "#include <unordered_map>\nstd::unordered_set<int> seen;\n"
    flagged = list_flagged_lines({"src/a.cpp": source, "include/itb/a.hpp": source, "tests/unit/a.cpp": source})
    assert flagged == ["include/itb/a.hpp:1", "include/itb/a.hpp:2", "src/a.cpp:1", "src/a.cpp:2"], flagged


def test_a_listed_file_may_use_unordered_containers() -> None:
    source = "std::unordered_map<int, int> cache;\n"
    allowed = {"src/cache.cpp": "looked up only, never iterated"}
    flagged = list_flagged_lines({"src/cache.cpp": source, "src/other.cpp": source}, allowed)
    assert flagged == ["src/other.cpp:1"], flagged


def test_fast_math_flags_fail_in_code_cmake_and_presets() -> None:
    flagged = list_flagged_lines(
        {
            "CMakeLists.txt": "add_compile_options(-ffast-math)\n",
            "CMakePresets.json": '{"CMAKE_CXX_FLAGS": "-Ofast"}\n',
            "cmake/A.cmake": "target_compile_options(a PRIVATE /fp:fast)\n",
            "src/a.cpp": "// built with -ffast-math\n",
        }
    )
    assert flagged == ["CMakeLists.txt:1", "CMakePresets.json:1", "cmake/A.cmake:1", "src/a.cpp:1"], flagged


def test_third_party_build_and_fixture_folders_are_not_checked() -> None:
    bad_line = "std::rand(); // NOLINT\n"
    flagged = list_flagged_lines(
        {
            "third_party/library/a.cpp": bad_line,
            "build/linux-gcc/a.cpp": bad_line,
            "tests/parity_data/robot/a.cpp": bad_line,
            "src/core/a.cpp": "int a;\n",
        }
    )
    assert flagged == [], flagged


def test_the_command_exit_code_tells_clean_from_broken() -> None:
    clean_dir = make_cpp_tree({"src/a.cpp": "int a;\n"})
    broken_dir = make_cpp_tree({"src/a.cpp": "std::rand();\n"})
    with support.quiet_stdout():
        assert check_source_rules.main(["--cpp-dir", str(clean_dir)]) == 0
        assert check_source_rules.main(["--cpp-dir", str(broken_dir)]) == 1


def test_a_folder_without_sources_is_rejected_instead_of_passing() -> None:
    empty_dir = make_cpp_tree({})
    error_text = io.StringIO()
    try:
        with contextlib.redirect_stderr(error_text):
            check_source_rules.main(["--cpp-dir", str(empty_dir)])
    except SystemExit as exit_request:
        assert exit_request.code == 2, exit_request.code
    else:
        raise AssertionError("an empty folder passed the source rules")
    assert "not a folder with C++" in error_text.getvalue(), error_text.getvalue()


def test_the_projects_cpp_folder_follows_the_rules() -> None:
    findings = check_source_rules.check_tree(
        check_source_rules.DEFAULT_CPP_DIR, check_source_rules.ALLOWED_UNORDERED_FILES
    )
    assert not findings, "\n".join(map(str, findings))


if __name__ == "__main__":
    support.run_tests(globals())
