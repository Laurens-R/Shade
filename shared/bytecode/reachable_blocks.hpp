//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_REACHABLE_BLOCKS_HPP
#define SHADE_REACHABLE_BLOCKS_HPP

#include <vector>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"

namespace shade {
    /// Tells to which blocks there is a path from the start of the function. The structure of the blocks must be correct, see `block_verifier`.
    class reachable_blocks {
        private:
            std::vector<bool> p_is_reachable;

        public:
            explicit reachable_blocks(const bytecode_function &function);

            [[nodiscard]] bool contains(block_number block) const;
    };
} // shade

#endif //SHADE_REACHABLE_BLOCKS_HPP
