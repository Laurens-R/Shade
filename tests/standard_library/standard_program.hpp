//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_TESTS_STANDARD_PROGRAM_HPP
#define SHADE_TESTS_STANDARD_PROGRAM_HPP

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <lib/std/native/standard_library.hpp>
#include <shared/utils/cstring.hpp>

#include "../programs/run_source.hpp"
#include "../source/source_folder.hpp"

/// Does the same as `describe_run`, with both sides of the standard library. The program can import its files with `$lib/std`.
inline std::string describe_standard_run(const std::string_view source, const bool is_debug_build) {
    const auto compile = [&](shade::compiler &compiler) {
        return compiler.compile_from_source(shade::cstring(source), {.is_debug_build = is_debug_build, .source_name = "main.shade", .import_folder = std::filesystem::path(SHADE_TEST_COMMAND_FOLDER) / "lib"});
    };

    return describe_run(compile, is_debug_build, {.add_host_functions = shade::standard_library::add});
}

/// Runs the program in a debug and a release build. Both must end in the way that `describe_run` describes.
inline void expect_standard_run(const std::string_view source, const std::string_view description) {
    SCOPED_TRACE(source);
    EXPECT_EQ(describe_standard_run(source, true), description) << "in a debug build";
    EXPECT_EQ(describe_standard_run(source, false), description) << "in a release build";
}

/// How a program with `add_conditions` ends if all of them hold.
inline constexpr std::string_view all_conditions_hold = "exit code 200";

/// Adds a check for each condition. The exit code is the number of the first one that does not hold.
inline std::string add_conditions(const std::string_view statements, const std::vector<std::string_view> &conditions) {
    std::string source(statements);
    size_t number = 0;

    for (const auto condition : conditions) {
        source += "\nif (!(" + std::string(condition) + ")) { exit " + std::to_string(++number) + "; }";
    }

    return source + "\nexit 200;";
}

/// A function in Shade that gives the path of a file in this folder.
inline std::string get_folder_function(const source_folder &folder) {
    return "func in_folder(string name) -> string { return \"" + folder.get("").generic_string() + "\" + name; }\n";
}

#endif //SHADE_TESTS_STANDARD_PROGRAM_HPP
