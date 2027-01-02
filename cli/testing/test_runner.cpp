//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_runner.hpp"

#include <chrono>
#include <filesystem>
#include <format>

#include <lib/std/native/standard_library.hpp>
#include <lib/std/native/test_failures.hpp>
#include <runtime/program_exit.hpp>
#include <shared/runtime/command_path.hpp>
#include <shared/runtime/program_runner.hpp>
#include <shared/spelling.hpp>

#include "test_result.hpp"

namespace shade {
    test_runner::test_runner(const std::string &path, test_report &report) : p_path(path), p_report(report) {
    }

    test_failure test_runner::create_failure(const runtime_error &error) {
        return {.place = {.file = error.get_file(), .line = error.get_line()}, .text = error.get_text()};
    }

    std::vector<test_failure> test_runner::take_failures() {
        return p_runtime.get_host_data<test_failures>().take();
    }

    bool test_runner::load(const bytecode_program &program, std::ostream &errors) {
        standard_library::add(p_runtime);
        p_runtime.add_library_folder(std::filesystem::absolute(get_command_path(p_path)).parent_path());
        p_runtime.get_host_data<test_failures>().start();
        const auto loaded = p_runtime.load(program);

        if (!loaded) {
            for (const auto &error : loaded.error()) {
                errors << program_runner::describe(p_path, error) << '\n';
            }
        }

        return loaded.has_value();
    }

    void test_runner::run_test(const size_t number) {
        const auto &test = p_runtime.get_tests()[number];
        p_report.start_test(test.path);
        test_result result = {.path = test.path, .place = test.place, .failures = {}};
        std::vector<test_failure> ending;
        const auto start = std::chrono::steady_clock::now();

        try {
            p_runtime.run_test(number);
        } catch (const runtime_error &error) {
            ending.push_back(create_failure(error));
        } catch (const program_exit &) {
            ending.push_back({.place = {}, .text = std::format("The test used {}.", spelling::actions::keyword_exit)});
        }

        result.time = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
        result.failures = take_failures();
        result.failures.append_range(ending);
        p_report.finish_test(result);
    }

    void test_runner::add_file_failures(const std::vector<test_failure> &failures) {
        p_report.write_failures(failures);
        p_has_file_failed = p_has_file_failed || !failures.empty();
    }

    void test_runner::add_file_failures(const std::expected<int32_t, runtime_error> &result) {
        auto failures = take_failures();

        if (!result) {
            failures.push_back(create_failure(result.error()));
        } else if (p_runtime.has_ended()) {
            failures.push_back({.place = {}, .text = std::format("The file used {}.", spelling::actions::keyword_exit)});
        }

        add_file_failures(failures);
    }

    void test_runner::end() {
        add_file_failures(p_runtime.end());
        std::vector<test_failure> blocks;

        //empty in a release build, and if the program did not end normally
        for (const auto &origin : p_runtime.get_memory_origins()) {
            blocks.push_back({.place = {.file = origin.file, .line = origin.line}, .text = program_runner::describe_blocks(origin)});
        }

        add_file_failures(blocks);
    }

    void test_runner::run(const std::vector<size_t> &numbers) {
        p_report.start_file(p_path, numbers.size());
        add_file_failures(p_runtime.run());
        std::string ended_by = "the code outside the tests";
        size_t count = 0;

        while (count < numbers.size() && !p_runtime.has_ended()) {
            run_test(numbers[count]);
            ended_by = p_runtime.get_tests()[numbers[count]].path;
            count++;
        }

        if (!p_runtime.has_ended()) {
            end();
        } else if (count < numbers.size()) {
            p_report.skip_tests(numbers.size() - count, ended_by);
        }

        if (p_has_file_failed) {
            p_report.add_failed_file(p_path);
        }
    }

    void test_runner::run(const std::string &path, const bytecode_program &program, const std::string_view filter, test_report &report, std::ostream &errors) {
        std::vector<size_t> numbers;

        for (size_t number = 0; number < program.tests.size(); ++number) {
            if (program.tests[number].path.contains(filter)) {
                numbers.push_back(number);
            }
        }

        if (numbers.empty()) {
            return;
        }

        test_runner runner(path, report);

        if (runner.load(program, errors)) {
            runner.run(numbers);
        } else {
            report.add_failed_file(path + " could not be loaded");
        }
    }
} // shade
