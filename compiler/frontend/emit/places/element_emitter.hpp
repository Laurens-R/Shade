//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ELEMENT_EMITTER_HPP
#define SHADE_ELEMENT_EMITTER_HPP

#include <cstdint>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the address of an element of an array or SIMD value, or of a value after the address in a `ptr`.
    class element_emitter {
        private:
            function_context &p_context;

        public:
            /// The elements of a value, and how many there are. A `ptr` does not know the latter.
            struct element_list {
                register_number address{};
                /// That of a dynamic array.
                std::optional<register_number> length;
                /// That of a fixed array or SIMD value.
                std::optional<uint64_t> known_length;
            };

            explicit element_emitter(function_context &context);

            /// For a dynamic array, null is a runtime error.
            element_list emit_elements(const ast_node &container);

            /// The length in a register, if it is known.
            std::optional<register_number> emit_length(const element_list &elements);

            /// An integer as an `i64`, because the sign of its own type counts.
            register_number emit_index(const ast_node &index);

            /// The address of the element itself, also if it is a reference.
            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_ELEMENT_EMITTER_HPP
