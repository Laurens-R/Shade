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

/// The bytecode of a source without errors, with the file name `main.shade`.
inline shade::bytecode_program compile_source(const std::string_view source, const bool is_debug_build = false) {
    shade::compiler compiler;
    auto program = compiler.compile_from_source(shade::cstring(source), {.is_debug_build = is_debug_build, .source_name = "main.shade"});

    if (!program) {
        for (const auto &error : compiler.get_errors()) {
            ADD_FAILURE() << error.position.line << ":" << error.position.column << " " << error.message.to_std_string();
        }

        return {};
    }

    return std::move(*program);
}

#endif //SHADE_COMPILED_SOURCE_HPP
