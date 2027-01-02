//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_RUNNER_HPP
#define SHADE_TEST_RUNNER_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include <lib/std/native/test_failure.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_error.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "test_report.hpp"

namespace shade {
    /// Runs the tests of one file in one runtime, and gives the results to the report. See /docs/runtime/testing.md#running-the-tests-of-a-file.
    class test_runner {
        private:
            const std::string &p_path;
            test_report &p_report;
            runtime p_runtime;
            /// Whether something has failed outside the tests.
            bool p_has_file_failed = false;

            explicit test_runner(const std::string &path, test_report &report);

            static test_failure create_failure(const runtime_error &error);
            [[nodiscard]] std::vector<test_failure> take_failures();

            [[nodiscard]] bool load(const bytecode_program &program, std::ostream &errors);
            void run_test(size_t number);
            void add_file_failures(const std::vector<test_failure> &failures);
            /// What failed while the module-level statements or the end ran, with this result.
            void add_file_failures(const std::expected<int32_t, runtime_error> &result);
            /// Ends the program, which releases the variables of the modules.
            void end();
            /// Runs the tests with these indices.
            void run(const std::vector<size_t> &numbers);

        public:
            /// Only runs the tests that have the filter in their path. Nothing happens if there are none. The load errors are written to the stream.
            static void run(const std::string &path, const bytecode_program &program, std::string_view filter, test_report &report, std::ostream &errors);
    };
} // shade

#endif //SHADE_TEST_RUNNER_HPP
