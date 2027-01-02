//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPILED_SOURCE_HPP
#define SHADE_COMPILED_SOURCE_HPP

#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/utils/cstring.hpp>

#include "stored_program.hpp"

/// The bytecode of a source without errors, with the file name `main.shade`. It was written as a file and read again, so a test that runs it also tests the file.
inline shade::bytecode_program compile_source(const std::string_view source, const bool is_debug_build = false, const bool is_test_build = false) {
    shade::compiler compiler;
    const auto program = compiler.compile_from_source(shade::cstring(source), {.is_debug_build = is_debug_build, .is_test_build = is_test_build, .source_name = "main.shade"});

    if (!program) {
        for (const auto &error : compiler.get_errors()) {
            ADD_FAILURE() << error.position.line << ":" << error.position.column << " " << error.message.to_std_string();
        }

        return {};
    }

    auto stored_program = store_and_read(*program);

    if (!stored_program) {
        ADD_FAILURE() << stored_program.error();
        return {};
    }

    return std::move(*stored_program);
}

#endif //SHADE_COMPILED_SOURCE_HPP
