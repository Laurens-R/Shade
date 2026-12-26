//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUN_SOURCE_HPP
#define SHADE_RUN_SOURCE_HPP

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <runtime/runtime.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/utils/cstring.hpp>

#include "stored_program.hpp"

struct run_options {
    size_t memory_limit = std::numeric_limits<size_t>::max();
    /// Whether no block may be left after `exit` with a code either, because it is only used where nothing is owned.
    bool is_all_released_before_exit = false;
    /// Adds what the program needs from the host.
    std::function<void(shade::runtime &)> add_host_functions = nullptr;
};

/// Compiles, stores, loads and runs a program, and describes how it ended: `exit code 5`, or the errors of the step that failed. It never throws, so every mistake shows up in the text.
/// The blocks that a program leaves are mentioned if it ended normally. A release build only knows them if there are no variables of modules to release, and then cannot tell the end apart from `exit 0`. Such a program must use another code if it owns something then.
/// The program that runs is the one that was written as a file and read again. Its result is therefore also that of the file.
/// The first parameter compiles the program with the given compiler.
inline std::string describe_run(const std::function<std::optional<shade::bytecode_program>(shade::compiler &)> &compile, const bool is_debug_build, const run_options &options = {}) {
    try {
        shade::compiler compiler;
        const auto compiled_program = compile(compiler);

        if (!compiled_program) {
            std::string errors = "compile errors:";

            for (const auto &error : compiler.get_errors()) {
                errors += "\n" + std::to_string(error.position.line) + ":" + std::to_string(error.position.column) + " " + error.message.to_std_string();
            }

            return errors;
        }

        const auto program = store_and_read(*compiled_program);

        if (!program) {
            return program.error();
        }

        shade::runtime runtime;
        runtime.set_memory_limit(options.memory_limit);
        runtime.add_library_folder(SHADE_TEST_LIBRARY_FOLDER);

        if (options.add_host_functions) {
            options.add_host_functions(runtime);
        }

        if (const auto loaded = runtime.load(*program); !loaded) {
            std::string errors = "load errors:";

            for (const auto &error : loaded.error()) {
                errors += "\n" + error.path + ": " + error.text;
            }

            return errors;
        }

        const auto result = runtime.run();

        if (!result) {
            return "runtime error: " + std::string(result.error().what());
        }

        const bool is_exit = *result != 0;
        size_t block_count = 0;

        //the usage also counts what an `exit 0` left behind, which only the origins can tell apart after `end`
        if (is_exit ? options.is_all_released_before_exit : !program->end_function) {
            block_count = runtime.get_memory_usage().block_count;
        }

        const auto ended = runtime.end();
        //a destructor of a variable of a module can still use `exit`
        const auto exit_code = "exit code " + std::to_string(is_exit || !ended ? *result : *ended);

        if (!ended) {
            return exit_code + ", and a runtime error at the end: " + ended.error().what();
        }

        if (is_debug_build && !is_exit) {
            block_count = 0;

            for (const auto &origin : runtime.get_memory_origins()) {
                block_count += origin.block_count;
            }
        }

        if (block_count > 0) {
            return exit_code + ", and " + std::to_string(block_count) + " blocks are left";
        }

        return exit_code;
    } catch (const std::exception &exception) {
        return "exception: " + std::string(exception.what());
    }
}

inline std::string describe_run(const std::string_view source, const bool is_debug_build, const run_options &options = {}) {
    return describe_run([&](shade::compiler &compiler) { return compiler.compile_from_source(shade::cstring(source), {.is_debug_build = is_debug_build, .source_name = "main.shade"}); }, is_debug_build, options);
}

/// Runs a program in a debug and a release build. Both must end in the way that `describe_run` describes.
inline void expect_run(const std::string_view source, const std::string_view description, const run_options &options = {}) {
    SCOPED_TRACE(source);
    EXPECT_EQ(describe_run(source, true, options), description) << "in a debug build";
    EXPECT_EQ(describe_run(source, false, options), description) << "in a release build";
}

inline void expect_exit_code(const std::string_view source, const int32_t code) {
    expect_run(source, "exit code " + std::to_string(code));
}

/// For a program that only uses `exit` where nothing is owned: no block may be left either.
inline void expect_all_released(const std::string_view source, const int32_t code, const size_t memory_limit = std::numeric_limits<size_t>::max()) {
    expect_run(source, "exit code " + std::to_string(code), {.memory_limit = memory_limit, .is_all_released_before_exit = true});
}

/// The description is that of `what()`, such as `main.shade:12: An integer is divided by zero.`
inline void expect_runtime_error(const std::string_view source, const std::string_view what) {
    expect_run(source, "runtime error: " + std::string(what));
}

/// Runs statements as module-level statements and in `main`, because a variable of a module is stored in another way than a local one.
inline void expect_exit_code_of_statements(const std::string_view statements, const int32_t code) {
    expect_exit_code(statements, code);
    expect_exit_code("func main() {\n" + std::string(statements) + "\n}", code);
}

#endif //SHADE_RUN_SOURCE_HPP
