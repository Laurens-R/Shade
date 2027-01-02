//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_REPORT_HPP
#define SHADE_TEST_REPORT_HPP

#include <chrono>
#include <cstddef>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <lib/std/native/test_failure.hpp>

#include "source_lines.hpp"
#include "test_result.hpp"

namespace shade {
    /// Writes what happens while the tests run, and the result of all of them. Each method also passes it on to the system, so that nothing is lost if a test stops the command. See /docs/runtime/testing.md#output.
    class test_report {
        private:
            std::ostream &p_output;
            source_lines p_lines;
            /// The files of which the tests have started.
            size_t p_file_count = 0;
            size_t p_test_count = 0;
            size_t p_skipped_test_count = 0;
            size_t p_failed_test_count = 0;
            size_t p_failed_file_count = 0;
            /// The lines at the end, without their start.
            std::vector<std::string> p_failures;

        public:
            explicit test_report(std::ostream &output);

            void start_file(std::string_view path, size_t test_count);
            void start_test(std::string_view path);
            void finish_test(const test_result &result);
            /// The reason is what ended the program.
            void skip_tests(size_t count, std::string_view reason);
            void write_failures(std::span<const test_failure> failures);
            /// Something failed outside the tests. The text is the line at the end.
            void add_failed_file(std::string text);

            [[nodiscard]] bool has_failures() const;
            /// Whether there is anything to tell at the end.
            [[nodiscard]] bool is_empty() const;

            void finish(std::chrono::milliseconds time);
    };
} // shade

#endif //SHADE_TEST_REPORT_HPP
