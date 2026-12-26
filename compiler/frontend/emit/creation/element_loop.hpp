//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ELEMENT_LOOP_HPP
#define SHADE_ELEMENT_LOOP_HPP

#include <cstddef>
#include <functional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;


    /// Makes a loop over the elements of an array.
    class element_loop {
        private:
            function_context &p_context;

        public:
            explicit element_loop(function_context &context);

            /// The body gets the index as an `i64`. `continue` and `break` in it go to the next element and to the end.
            void emit(size_t count, const std::function<void(register_number)> &emit_body);

            /// The same from the last element to the first one.
            void emit_reversed(size_t count, const std::function<void(register_number)> &emit_body);

            /// For a length that is not known, or that can change. `emit_length` runs before each pass and gives an `i64`.
            void emit(const std::function<register_number()> &emit_length, const std::function<void(register_number)> &emit_body);
    };
} // shade

#endif //SHADE_ELEMENT_LOOP_HPP
