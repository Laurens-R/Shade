//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_COUNTED_LOOPS_HPP
#define SHADE_COUNTED_LOOPS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// A loop of which the number of rounds is known before the first one.
    struct counted_loop {
        /// The parameter of the first block, with its place in the list.
        register_number counter = no_register;
        size_t counter_index = 0;
        bytecode_type type = bytecode_type::i64;
        bool is_signed = false;
        register_number start = no_register;
        /// Either from before the loop, or a constant.
        register_number limit = no_register;
        /// Their values, if they are constants.
        std::optional<int64_t> start_value;
        std::optional<int64_t> limit_value;
        /// More than 0.
        int64_t step = 1;
        /// The block that the first one continues with if there is another round, and the one after the last round.
        block_number body{};
        block_number end{};

        /// Empty if the start or limit is not a constant.
        [[nodiscard]] std::optional<uint64_t> get_round_count() const;
    };

    /// Finds the counted loops of a function, see /docs/compiler/optimizer.md#counted-loops. The blocks and the ends of the blocks must stay the same while it is used.
    class counted_loops {
        private:
            /// For each loop of the structure.
            std::vector<std::optional<counted_loop>> p_loops;

            static std::optional<counted_loop> find_loop(const bytecode_function &function, const loop_structure &loops, const register_definitions &definitions, size_t loop_index);

        public:
            counted_loops(const bytecode_function &function, const loop_structure &loops);

            /// `nullptr` if the loop is not a counted one.
            [[nodiscard]] const counted_loop *get(size_t loop) const;

            /// The loop of which the register is the counter, or `nullptr`.
            [[nodiscard]] const counted_loop *find_by_counter(const loop_structure &loops, register_number value) const;
    };
} // shade

#endif //SHADE_COUNTED_LOOPS_HPP
