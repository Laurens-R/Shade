//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ADDED_NUMBERS_HPP
#define SHADE_ADDED_NUMBERS_HPP

#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "compiled_source.hpp"

/// The numbers that the program has added.
inline std::string added_numbers;

inline void add(const int32_t number) {
    added_numbers += std::format("{} ", number);
}

/// The numbers that the program adds while it runs, a `|`, and those that it adds at the end. The errors, the code of an `exit` at the end, and the blocks that are left in a debug build, follow.
/// The free memory is what the program can use next to the variables of modules. Without it, there is no limit.
inline std::string describe_end(shade::bytecode_program program, const bool is_debug_build, const std::optional<size_t> free_memory = std::nullopt) {
    added_numbers.clear();
    program.is_debug_build = is_debug_build;

    try {
        shade::runtime runtime;
        runtime.add_function<&add>("add");

        if (!runtime.load(program)) {
            return "load error";
        }

        if (free_memory) {
            runtime.set_memory_limit(runtime.get_memory_usage().bytes + *free_memory);
        }

        const auto result = runtime.run();
        added_numbers += result ? "| " : std::string(result.error().what()) + " | ";

        const auto ended = runtime.end();

        if (!result || *result != 0) {
            const bool is_same = result ? ended == *result : !ended && std::string_view(ended.error().what()) == result.error().what();
            added_numbers += is_same ? "" : "another result at the end ";
        } else if (!ended) {
            added_numbers += std::string(ended.error().what()) + " ";
        } else if (*ended != 0) {
            added_numbers += std::format("exit {} ", *ended);
        }

        for (const auto &origin : runtime.get_memory_origins()) {
            added_numbers += std::format("{} left from line {} ", origin.block_count, origin.line);
        }
    } catch (const std::exception &exception) {
        added_numbers += exception.what();
    }

    return added_numbers;
}

/// Every number of this source is on the first line, so the source of a test starts on line 2.
inline constexpr std::string_view common = "@external_host func add(i32 n); struct file { i32 id; constructor(i32 n) { id = n; } destructor() { add(id); } } struct box { owned ref file f; } struct node { i32 id; owned ref node next; destructor() { add(id); } } func make(i32 n) -> file { return file(n); } func create(i32 n) -> owned ref file { return new file(n); } func take(file f) { } func look(ref file f) -> bool { return true; }\n";

inline void expect_end(const std::string_view source, const std::string_view numbers, const std::optional<size_t> free_memory = std::nullopt) {
    SCOPED_TRACE(source);
    const auto complete_source = std::string(common) + std::string(source);
    EXPECT_EQ(describe_end(compile_source(complete_source, true), true, free_memory), numbers) << "in a debug build";
    EXPECT_EQ(describe_end(compile_source(complete_source, false), false, free_memory), numbers) << "in a release build";
}

/// The number of elements of a variable that does not fit on the stack.
inline constexpr size_t large_count = 1'234'567;

/// Replaces each `N` by the large number.
inline void expect_large_end(const std::string_view source, const std::string_view numbers, const std::optional<size_t> free_memory = std::nullopt) {
    std::string result;

    for (const char character : source) {
        result += character == 'N' ? std::to_string(large_count) : std::string(1, character);
    }

    expect_end(result, numbers, free_memory);
}

#endif //SHADE_ADDED_NUMBERS_HPP
