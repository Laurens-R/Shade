//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_NEEDED_PARTS_HPP
#define SHADE_NEEDED_PARTS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// What is found while the optimizer searches the functions that a program needs. See /docs/compiler/optimizer.md#types-that-are-exchanged.
    enum class needed_part_kind : uint8_t {
        function,
        /// A struct that the program can exchange with the host.
        exchanged_struct,
        /// The same for a function type.
        exchanged_function_type
    };

    struct needed_part {
        needed_part_kind kind = needed_part_kind::function;
        /// The place in the list of the program.
        size_t index = 0;
    };

    /// The functions and types that a program needs, with one list of those that still have to be visited. Each is added to that list once.
    class needed_parts {
        private:
            std::vector<bool> p_functions;
            /// The functions that stay, whether something calls them or not.
            std::vector<bool> p_kept_functions;
            std::vector<bool> p_structs;
            std::vector<bool> p_function_types;
            std::vector<needed_part> p_new_parts;

            void add(std::vector<bool> &parts, needed_part part);

        public:
            explicit needed_parts(const bytecode_program &program);

            /// A function that an instruction refers to.
            void add_used_function(function_number function);
            /// A function that is needed without an instruction that refers to it: by the host, or by the runtime. Nothing happens if there is none.
            void add_kept_function(const std::optional<function_number> &function);
            void add_struct(size_t index);
            void add_function_type(size_t index);

            [[nodiscard]] bool has_function(function_number function) const;
            [[nodiscard]] bool has_kept_function(function_number function) const;
            [[nodiscard]] bool has_struct(size_t index) const;
            [[nodiscard]] bool has_all_functions() const;

            /// Takes one of the parts that still have to be visited.
            std::optional<needed_part> take_new_part();
    };
} // shade

#endif //SHADE_NEEDED_PARTS_HPP
