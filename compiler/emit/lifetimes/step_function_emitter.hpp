//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_STEP_FUNCTION_EMITTER_HPP
#define SHADE_STEP_FUNCTION_EMITTER_HPP

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "../../meta/type_expression.hpp"

namespace shade {
    class definition_numbers;
    class function_builder;
    class list_storage;
    class source_table;
    class text_count_emitter;
    struct type_definition;

    /// Makes the function that does one step of the release of a type. See /docs/compiler/code-generation/objects-and-ownership.md#step-functions.
    class step_function_emitter {
        private:
            struct step_function {
                /// The struct or `string`, or the type of the elements.
                type_expression type;
                bool is_for_elements = false;
                function_number number{};
            };

            bytecode_program &p_program;
            const source_table &p_sources;
            const definition_numbers &p_numbers;
            text_count_emitter &p_text_counts;
            list_storage &p_lists;
            std::unordered_map<std::string, function_number> p_numbers_by_name;
            /// In the order in which they are needed. The code of one can add others.
            std::vector<step_function> p_functions;
            /// The number of functions in the list that have their code.
            size_t p_emitted_count = 0;

            /// The name of a step function in the bytecode.
            static std::string get_function_name(std::string_view released_name);

            /// Does one step of a value that is a part of another one, or an element.
            void emit_step(function_builder &builder, const type_expression &type, register_number address, register_number step);
            /// Stores null in the string at this address, and releases its text.
            void emit_text(function_builder &builder, register_number address);
            /// Stores null in the function value at this address, and adds its object to the list of what must be released.
            static void emit_function_value(function_builder &builder, const type_expression &type, register_number address);
            void emit_struct(function_builder &builder, const type_expression &type);
            /// Releases all captured variables of a lambda in one step. These can only contain strings, so nothing is added to the list. See /docs/compiler/code-generation/functions-as-values.md#a-lambda-with-an-owner.
            void emit_lambda(function_builder &builder, const type_expression &type);
            void emit_elements(function_builder &builder, const type_expression &element_type);

            function_number add_function(const std::string &released_name, const type_expression &type, bool is_for_elements);

        public:
            step_function_emitter(bytecode_program &program, const source_table &sources, const definition_numbers &numbers, text_count_emitter &text_counts, list_storage &lists);

            /// The address of the value, and the number of the step.
            static const function_signature &get_signature();

            /// The name in the bytecode of the step function of a struct.
            static std::string get_function_name(const type_definition &type);

            /// The step function of a struct, array or `string` that must be released. Arrays with the same elements share one, whatever their length is.
            function_number get_function(const type_expression &type);

            /// The step function for the elements of an array with any length, which must need a release.
            function_number get_elements_function(const type_expression &element_type);

            /// The number of steps for the elements of an array.
            static register_number emit_step_count(function_builder &builder, register_number length, size_t element_step_count);

            /// Makes the code of all functions that `get_function` gave since the last time. Must be done after all other code.
            void emit_all();
    };
} // shade

#endif //SHADE_STEP_FUNCTION_EMITTER_HPP
