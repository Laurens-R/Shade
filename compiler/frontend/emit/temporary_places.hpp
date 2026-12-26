//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEMPORARY_PLACES_HPP
#define SHADE_TEMPORARY_PLACES_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/code_place.hpp>

#include "../meta/source_position.hpp"

namespace shade {
    class function_context;
    struct type_expression;

    /// The temporary places that are needed to replace one value, or to make one from a list. A small one is on the stack, and a large one in a block of the memory manager.
    /// See /docs/compiler/code-generation/objects-and-ownership.md#large-temporary-places.
    class temporary_places {
        private:
            enum class temporary_content {
                new_value,
                old_value
            };

            struct memory_block {
                temporary_content content = temporary_content::new_value;
                size_t size = 0;
                register_number address;
            };

            function_context &p_context;
            source_position p_position;
            code_place p_start;
            std::vector<memory_block> p_blocks;

            register_number request(size_t size);
            register_number get(temporary_content content, size_t size, size_t alignment);

        public:
            /// All blocks are requested at the place where the code is now, whenever they turn out to be needed. If there is no memory left, that is a runtime error at the position.
            temporary_places(function_context &context, const source_position &position);

            static bool is_large(size_t size);
            static bool is_large(const type_expression &type);

            /// A place for a value that is calculated or moved before it is stored. A large one is the same place in each call, so only one new value can be in use at a time.
            register_number get_new_value(const type_expression &type);
            register_number get_new_value(size_t size, size_t alignment);

            /// The same for the value that is replaced. It can be in use together with a new value.
            register_number get_old_value(const type_expression &type);

            /// Gives the memory of all blocks back. Must be done once, where the code always arrives after nothing uses the places anymore. The values must have been moved to another place.
            void give_back();
    };
} // shade

#endif //SHADE_TEMPORARY_PLACES_HPP
