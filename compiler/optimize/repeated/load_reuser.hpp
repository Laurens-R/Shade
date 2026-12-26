//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_LOAD_REUSER_HPP
#define SHADE_LOAD_REUSER_HPP

#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"

namespace shade {
    /// Remembers which values are in memory, within one block. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class load_reuser {
        private:
            struct memory_place {
                /// Where the address starts from: a slot, a variable of a module, a text, or a register about which nothing is known.
                register_number base = no_register;
                /// The address that the instruction uses itself.
                register_number address = no_register;
                /// From the base, or from the address if the distance between these is not known.
                uint64_t offset = 0;
                uint64_t size = 0;
                /// Whether the place in the memory of the base is known. Otherwise, it can be anywhere in there.
                bool is_known = true;
            };

            struct known_value {
                memory_place place;
                bytecode_type type = bytecode_type::i8;
                register_number value = no_register;
            };

            const bytecode_function &p_function;
            const register_definitions &p_definitions;
            std::vector<known_value> p_values;

            [[nodiscard]] memory_place get_place(register_number address, uint64_t offset, uint64_t size) const;

            /// The place that a `copy_memory` or `clear_memory` writes to.
            [[nodiscard]] memory_place get_written_place(const instruction &instruction) const;

            /// Whether it is certain that the two addresses are in other memory.
            [[nodiscard]] bool are_separate(register_number first_base, register_number second_base) const;

            [[nodiscard]] bool can_overlap(const memory_place &first, const memory_place &second) const;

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
