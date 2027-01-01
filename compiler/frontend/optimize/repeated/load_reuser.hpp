//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_LOAD_REUSER_HPP
#define SHADE_LOAD_REUSER_HPP

#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../memory_places.hpp"
#include "../register_definitions.hpp"

namespace shade {
    /// Remembers which values are in memory, within one block. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class load_reuser {
        private:
            struct known_value {
                memory_place place;
                bytecode_type type = bytecode_type::i8;
                register_number value = no_register;
            };

            const bytecode_function &p_function;
            const memory_places p_places;
            std::vector<known_value> p_values;

            void forget(const memory_place &place);

            void remember(const known_value &value);

        public:
            /// Both must exist as long as this object.
            load_reuser(const bytecode_function &function, const register_definitions &definitions);

            /// Must be called at the start of each block.
            void forget_all();

            /// Gives the value that the memory certainly has, if the instruction is a `load` of it. Every instruction must be given to this function, because it also remembers what they write.
            std::optional<register_number> find_value(const instruction &instruction);
    };
} // shade

#endif //SHADE_LOAD_REUSER_HPP
