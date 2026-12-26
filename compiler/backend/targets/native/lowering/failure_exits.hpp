//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FAILURE_EXITS_HPP
#define SHADE_FAILURE_EXITS_HPP

#include <vector>

#include <shared/bytecode/bytecode_function.hpp>

#include "../../../execution_error.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_label.hpp"

namespace shade {
    /// The code at the end of a function that ends the program with a runtime error, so that the normal path does not have to jump over it. Each failure only sets the number of its position. The rest is shared by all failures with the same error, because a function can have very many of them.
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
            /// Adds the code for all errors. Their positions are added to the list, and the number in it is what `leave` gets.
            void lower(const machine_code &code, std::vector<bytecode_position> &positions) const;
            /// The same for a function that reports at the caller. The positions of the failures are not used: `leave` gets the address to which the function returns.
            void lower_at_caller(const machine_code &code) const;
    };
} // shade

#endif //SHADE_FAILURE_EXITS_HPP
