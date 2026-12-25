//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_RELEASE_EMITTER_HPP
#define SHADE_RELEASE_EMITTER_HPP

#include <cstddef>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

#include "../emitted_array.hpp"

namespace shade {
    class function_builder;
    class function_context;
    struct source_position;
    struct type_expression;

    /// Emits the release of one value. See /docs/compiler/code-generation/objects-and-ownership.md#what-must-be-released.
    class release_emitter {
        private:
            function_context &p_context;

            /// For a value that has no block of its own.
            void emit_value(const type_expression &type, register_number address, const source_position &position);

            /// Calls the function that does all steps. For the elements of an array with this length, the number of steps is that of one element.
            void emit_steps(function_number release_function, function_number step_function, register_number address, size_t step_count, std::optional<register_number> length, const source_position &position);

            /// Gives back the memory of an object or array that contains nothing to release. The address can be null.
            void emit_block(register_number address, const source_position &position);

        public:
            explicit release_emitter(function_context &context);

            /// Stores null in an owner or a string, so that nothing can release the same thing again.
            static void store_null(function_builder &builder, const type_expression &type, register_number address);

            /// Releases the value of this type that is stored at the address. The memory at the address itself does not change.
            void emit(const type_expression &type, register_number address, const source_position &position);

            /// Lets a string no longer use the text with this address, which can be null.
            void emit_text(register_number text, const source_position &position);

            /// Releases the object with this address, which can be null. The type is that of its owner.
            void emit_object(const type_expression &type, register_number object, const source_position &position);

            /// Releases the object of a function value with an owner, which can be null.
            void emit_function(register_number object, const source_position &position);

            /// Releases an array with everything in it. Its address can be null. The type is that of its owner.
            void emit_array(const type_expression &type, const emitted_array &array, const source_position &position);

            /// Releases the elements of an array, which stays itself. Does nothing if they need no release.
            void emit_elements(const type_expression &element_type, const emitted_array &array, const source_position &position);
    };
} // shade

#endif //SHADE_RELEASE_EMITTER_HPP
