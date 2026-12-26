//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_SHARE_FUNCTION_EMITTER_HPP
#define SHADE_SHARE_FUNCTION_EMITTER_HPP

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "../../meta/type_expression.hpp"

namespace shade {
    class function_builder;
    class text_count_emitter;
    struct program_context;
    struct type_definition;

    /// Makes the functions that share all texts in a value, after its bytes have been copied. See /docs/compiler/code-generation/strings.md#strings-inside-other-types.
    class share_function_emitter {
        private:
            struct share_function {
                /// The struct, or the type of the elements.
                type_expression type;
                bool is_for_elements = false;
                function_number number{};
            };

            bytecode_program &p_program;
            text_count_emitter &p_text_counts;
            std::unordered_map<std::string, function_number> p_numbers_by_name;
            /// In the order in which they are needed. The code of one can add others.
            std::vector<share_function> p_functions;
            /// The number of functions in the list that have their code.
            size_t p_emitted_count = 0;

            /// The name of a share function in the bytecode.
            static std::string get_function_name(std::string_view shared_name);

            function_number add_function(const std::string &shared_name, const type_expression &type, bool is_for_elements);

        public:
            share_function_emitter(bytecode_program &program, text_count_emitter &text_counts);

            /// The name in the bytecode of the share function of a struct.
            static std::string get_function_name(const type_definition &type);

            /// Shares every text in the value at this address. Does nothing for a type without a `string`. Throws if a value of the type cannot be copied.
            void emit(function_builder &builder, const type_expression &type, register_number address);

            /// The same for the elements of an array with any length.
            void emit_elements(function_builder &builder, const type_expression &element_type, register_number address, register_number length);

            /// Makes the code of all functions that were needed since the last time. Must be done after all other code.
            void emit_all(const program_context &context);
    };
} // shade

#endif //SHADE_SHARE_FUNCTION_EMITTER_HPP
