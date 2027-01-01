//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_CHECKER_HPP
#define SHADE_PROGRAM_CHECKER_HPP

#include <vector>

#include <compiler/backend/targets/native/machine/processor_features.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "load_error.hpp"

namespace shade {
    /// Checks whether a program can be loaded. See /docs/runtime/loading-and-running.md#loading.
    class program_checker {
        private:
            const bytecode_program &p_program;
            std::vector<load_error> p_errors;

            explicit program_checker(const bytecode_program &program);

            /// The alignments and the total size.
            void check_module_variables();
            /// The alignments. The sizes can have any value, because a function with too much of them gives a runtime error when it is called.
            void check_slots(const bytecode_function &function);
            void check_constant_data();
            void check_functions();
            void check_processor(const processor_features &features);

        public:
            /// Returns all errors. Empty if the program can be loaded.
            static std::vector<load_error> find_errors(const bytecode_program &program, const processor_features &features = processor_features::detect());
    };
} // shade

#endif //SHADE_PROGRAM_CHECKER_HPP
