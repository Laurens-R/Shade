//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_report.hpp"

#include <format>
#include <utility>

namespace shade {
    namespace {
        constexpr std::string_view file_mark = "[----------]";
        constexpr std::string_view run_mark = "[ RUN      ]";
        constexpr std::string_view success_mark = "[       OK ]";
        constexpr std::string_view failure_mark = "[  FAILED  ]";
        constexpr std::string_view skipped_mark = "[  NOT RUN ]";
        constexpr std::string_view end_mark = "[==========]";
        constexpr std::string_view passed_mark = "[  PASSED  ]";

        std::string describe_count(const size_t count, const std::string_view name) {
            return std::format("{} {}{}", count, name, count == 1 ? "" : "s");
        }

        std::string describe_tests(const size_t count) {
            return describe_count(count, "test");
        }

        std::string describe_files(const size_t count) {
            return describe_count(count, "file");
        }
    }

    test_report::test_report(std::ostream &output) : p_output(output) {
    }

    void test_report::start_file(const std::string_view path, const size_t test_count) {
        if (p_file_count > 0) {
            p_output << '\n';
        }

        p_file_count++;
        p_output << std::format("{} {} from {}\n", file_mark, describe_tests(test_count), path) << std::flush;
    }

    void test_report::start_test(const std::string_view path) {
        p_test_count++;
        p_output << std::format("{} {}\n", run_mark, path) << std::flush;
    }

    void test_report::finish_test(const test_result &result) {
        write_failures(result.failures);
        const bool has_failed = !result.failures.empty();

        if (has_failed) {
            p_failed_test_count++;
            p_failures.push_back(std::format("{} ({}:{})", result.path, result.place.file, result.place.line));
        }

        p_output << std::format("{} {} ({} ms)\n", has_failed ? failure_mark : success_mark, result.path, result.time.count()) << std::flush;
    }

    void test_report::skip_tests(const size_t count, const std::string_view reason) {
        p_skipped_test_count += count;
        p_output << std::format("{} {}, because {} ended the program.\n", skipped_mark, describe_tests(count), reason) << std::flush;
    }

    void test_report::write_failures(const std::span<const test_failure> failures) {
        for (const auto &[place, text] : failures) {
            if (place.line != 0) {
                p_output << std::format("{}:{}: ", place.file, place.line);
            }

            p_output << text << '\n';

            if (const auto line = p_lines.find(place); !line.empty()) {
                p_output << std::format("    {}\n", line);
            }
        }

        p_output.flush();
    }

    void test_report::add_failed_file(std::string text) {
        p_failed_file_count++;
        p_failures.push_back(std::move(text));
    }

    bool test_report::has_failures() const {
        return !p_failures.empty();
    }

    bool test_report::is_empty() const {
        return p_file_count == 0 && p_failures.empty();
    }

    void test_report::finish(const std::chrono::milliseconds time) {
        if (p_file_count > 0) {
            p_output << '\n';
        }

        p_output << std::format("{} {} from {} ran. ({} ms)\n", end_mark, describe_tests(p_test_count), describe_files(p_file_count), time.count());
        p_output << std::format("{} {}.\n", passed_mark, describe_tests(p_test_count - p_failed_test_count));

        if (p_skipped_test_count > 0) {
            p_output << std::format("{} {}.\n", skipped_mark, describe_tests(p_skipped_test_count));
        }

        if (has_failures()) {
            const auto tests = p_failed_test_count > 0 ? describe_tests(p_failed_test_count) : "";
            const auto files = p_failed_file_count > 0 ? describe_files(p_failed_file_count) : "";
            p_output << std::format("{} {}{}{}, listed below:\n", failure_mark, tests, tests.empty() || files.empty() ? "" : " and ", files);
        }

        for (const auto &failure : p_failures) {
            p_output << std::format("{} {}\n", failure_mark, failure);
        }

        p_output.flush();
    }
} // shade
