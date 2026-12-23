//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FAILURE_EXITS_HPP
#define SHADE_FAILURE_EXITS_HPP

#include <vector>

#include <shared/bytecode/bytecode_function.hpp>

#include "../execution_error.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_label.hpp"

namespace shade {
    /// The code at the end of a function that ends the program with a runtime error, so that the normal path does not have to jump over it.
    class failure_exits {
        private:
            struct failure {
                machine_label label;
                execution_error error;
            };

            std::vector<failure> p_failures;

        public:
            /// Returns the label to jump to if the error happens.
            [[nodiscard]] machine_label add(const machine_code &code, const execution_error &error);
            /// Adds the code for all errors.
            void lower(const machine_code &code) const;
    };
} // shade

#endif //SHADE_FAILURE_EXITS_HPP
