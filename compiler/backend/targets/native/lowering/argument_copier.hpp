//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ARGUMENT_COPIER_HPP
#define SHADE_ARGUMENT_COPIER_HPP

#include <vector>

#include "../machine/machine_code.hpp"
#include "../machine/machine_register.hpp"

namespace shade {
    /// Copies the arguments of a jump to the parameters of a block, as if all copies happen at the same time.
    class argument_copier {
        public:
            /// Both lists have the same size, and no parameter is in the list twice.
            static void copy(const machine_code &code, const std::vector<machine_register> &parameters, const std::vector<machine_register> &arguments);
    };
} // shade

#endif //SHADE_ARGUMENT_COPIER_HPP
