//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_EMITTER_HPP
#define SHADE_BYTECODE_EMITTER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/list_storage.hpp>

#include "../compile_options.hpp"
#include "definition_numbers.hpp"
#include "lifetimes/release_function_emitter.hpp"
#include "lifetimes/released_value.hpp"
#include "lifetimes/step_function_emitter.hpp"
#include "module_variable_states.hpp"
#include "program_context.hpp"
#include "texts/constant_texts.hpp"
#include "texts/share_function_emitter.hpp"
#include "texts/text_count_emitter.hpp"
#include "zero_values.hpp"

namespace shade {
    class compile_context;
    class function_context;
    struct function_definition;
    struct module_definition;
    class program_structure;
    class source_table;

    /// Makes the bytecode of a complete program. There must be no errors in the source, and the code analysis must have run. See /docs/compiler/code-generation/translation.md.
    class bytecode_emitter {
        private:
            program_structure &p_structure;
            const source_table &p_sources;
            bytecode_program p_program;
            definition_numbers p_numbers;
            zero_values p_zeros;
            list_storage p_lists;
            module_variable_states p_variable_states;
            release_function_emitter p_release_functions;
            constant_texts p_texts;
            text_count_emitter p_text_counts;
            step_function_emitter p_step_functions;
            share_function_emitter p_share_functions;

            explicit bytecode_emitter(compile_context &context);

            /// Must be done for all definitions first, because the code can use one that comes later.
            void add_module_variables();
            void add_external_functions();

            [[nodiscard]] program_context get_context();

            /// Gives the parameters a place.
            static void add_parameters(function_context &context);

            /// A function can use a variable before its declaration has run, and must then see its zero value.
            void emit_early_values(function_context &context);

            void emit_function(const function_definition &function);
            /// Returns what the end function must release.
            std::vector<released_value> emit_start_function(function_number number);

        public:
            /// Throws a `compiler_exception` if the program uses a part of the language that is not supported yet.
            static bytecode_program emit(compile_context &context, const compile_options &options = {});

            /// The global module first.
            static std::vector<module_definition *> get_modules(program_structure &structure);

            /// Whether the function has a body that is not generic.
            static bool has_code(const function_definition &function);

            /// The functions with a body that is not generic. The number of each one in the bytecode is its index in this list, without the tests that are left out.
            static std::vector<const function_definition *> get_functions(program_structure &structure);
    };
} // shade

#endif //SHADE_BYTECODE_EMITTER_HPP
