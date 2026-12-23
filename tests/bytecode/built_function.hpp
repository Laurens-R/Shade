//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BUILT_FUNCTION_HPP
#define SHADE_BUILT_FUNCTION_HPP

#include <cstddef>
#include <string>
#include <utility>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/bytecode/instruction.hpp>

/// A program with a single function "test", to add instructions to.
struct built_function {
    shade::bytecode_program program;
    shade::function_builder builder;

    explicit built_function(shade::function_signature signature = {}) : program(create_program(std::move(signature))), builder(program, shade::function_number{0}) {
    }

    [[nodiscard]] shade::register_number parameter(const size_t index) const {
        return builder.get_parameter(shade::block_number{0}, index);
    }

    [[nodiscard]] shade::bytecode_function &function() {
        return program.functions[0];
    }

    /// Gives the next instructions line 12 of file 0, which is printed as `at 0:12`.
    void set_position() {
        program.files = {"main.shade"};
        builder.set_position({.file = shade::file_number{0}, .line = 12});
    }

    /// The last instruction of the current block.
    [[nodiscard]] shade::instruction &last_instruction() {
        return function().blocks[shade::get_index(builder.get_block())].instructions.back();
    }

    /// The text of the last instruction of the current block.
    [[nodiscard]] std::string print_last() {
        return shade::bytecode_printer::print(function(), last_instruction());
    }

    /// The error of the verifier, or an empty text.
    [[nodiscard]] std::string find_error() const {
        return shade::bytecode_verifier::find_error(program, program.functions[0]).value_or("");
    }

    private:
        static shade::bytecode_program create_program(shade::function_signature signature) {
            shade::bytecode_program program;
            program.functions.push_back({.name = "test", .signature = std::move(signature)});

            return program;
        }
};

#endif //SHADE_BUILT_FUNCTION_HPP
