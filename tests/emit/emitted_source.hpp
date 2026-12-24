//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EMITTED_SOURCE_HPP
#define SHADE_EMITTED_SOURCE_HPP

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/compiler_exception.hpp>
#include <compiler/emit/bytecode_emitter.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/utils/cstring.hpp>

#include "../analysis/analyzed_source.hpp"

/// Source code of which the bytecode has been made. The source must have no errors, and the verifier must accept the bytecode.
struct emitted_source : analyzed_source {
    shade::bytecode_program program;

    explicit emitted_source(const std::string_view source) : analyzed_source(shade::cstring(source)) {
        EXPECT_EQ(describe_errors(), "");

        if (context.get_errors().empty()) {
            program = shade::bytecode_emitter::emit(context.get_program_structure());
            EXPECT_EQ(shade::bytecode_verifier::find_error(program).value_or(""), "");
        }
    }

    /// The text of a function, without the line with its signature and its slots. The path of the start function is empty.
    [[nodiscard]] std::string describe_code(const std::string_view path = "") const {
        const auto text = describe(path);
        const auto start = text.find("  block 0");

        return start == std::string::npos ? text : text.substr(start);
    }

    /// The complete text of a function. The path of the start function is empty.
    [[nodiscard]] std::string describe(const std::string_view path = "") const {
        for (size_t index = 0; index < program.functions.size(); ++index) {
            if (program.functions[index].name == path) {
                return shade::bytecode_printer::print(program, shade::create_number<shade::function_number>(index));
            }
        }

        return "<no function>";
    }
};

/// Compares the code of a function, without its signature and slots. The path of the start function is empty.
inline void expect_code(const std::string_view source, const std::string_view path, const std::string_view code) {
    SCOPED_TRACE(source);
    EXPECT_EQ(emitted_source(source).describe_code(path), code);
}

/// Expects a `compiler_exception` for a source without errors, because it uses something that a later step builds.
inline void expect_not_supported(const std::string_view code) {
    SCOPED_TRACE(code);
    analyzed_source source{shade::cstring(code)};

    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_THROW(shade::bytecode_emitter::emit(source.context.get_program_structure()), shade::compiler_exception);
}

/// Puts the statements on the second line, in a function `test` that can call `c`, `first`, `second` and `third`. These have the numbers 0 to 3.
inline std::string create_source_with(const std::string_view statements) {
    return std::format("func c() -> bool {{ return true; }} func first() {{ }} func second() {{ }} func third() {{ }}\nfunc test() {{ {} }}", statements);
}

/// Compares the code of the function `test` with these statements, see `create_source_with`.
inline void expect_statements(const std::string_view statements, const std::string_view code) {
    expect_code(create_source_with(statements), "test", code);
}

#endif //SHADE_EMITTED_SOURCE_HPP
