//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_DEFINITION_NUMBERS_HPP
#define SHADE_DEFINITION_NUMBERS_HPP

#include <unordered_map>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    struct function_definition;
    struct variable_definition;

    /// The number in the bytecode of each function and variable of a module. The definitions themselves do not change.
    class definition_numbers {
        private:
            std::unordered_map<const function_definition *, function_number> p_functions;
            std::unordered_map<const function_definition *, external_function_number> p_external_functions;
            std::unordered_map<const variable_definition *, variable_number> p_variables;

        public:
            void add_function(const function_definition &function, function_number number);
            void add_external_function(const function_definition &function, external_function_number number);
            void add_variable(const variable_definition &variable, variable_number number);

            [[nodiscard]] bool has_function(const function_definition &function) const;

            /// Throws if the function or variable is not in the bytecode.
            [[nodiscard]] function_number get_function(const function_definition &function) const;
            [[nodiscard]] external_function_number get_external_function(const function_definition &function) const;
            [[nodiscard]] variable_number get_variable(const variable_definition &variable) const;
    };
} // shade

#endif //SHADE_DEFINITION_NUMBERS_HPP
