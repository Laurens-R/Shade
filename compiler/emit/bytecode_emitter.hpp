//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_EMITTER_HPP
#define SHADE_BYTECODE_EMITTER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_signature.hpp>
#include <shared/utils/cstring.hpp>

#include "definition_numbers.hpp"

namespace shade {
    struct function_definition;
    struct module_definition;
    class program_structure;

    /// Makes the bytecode of a complete program. There must be no errors in the source, and the code analysis must have run. See /docs/compiler/code-generation/translation.md.
    class bytecode_emitter {
        private:
            program_structure &p_structure;
            bytecode_program p_program;
            definition_numbers p_numbers;

            explicit bytecode_emitter(program_structure &structure);

            [[nodiscard]] std::vector<module_definition *> get_modules() const;
            /// The functions with a body that is not generic.
            [[nodiscard]] std::vector<const function_definition *> get_functions() const;

            /// Must be done for all definitions first, because the code can use one that comes later.
            void add_module_variables();
            function_number add_function(const cstring &name, const function_signature &signature);

            void emit_function(const function_definition &function);
            void emit_start_function(function_number number);

        public:
            /// Throws a `compiler_exception` if the program uses a part of the language that is not supported yet.
            static bytecode_program emit(program_structure &structure);
    };
} // shade

#endif //SHADE_BYTECODE_EMITTER_HPP
