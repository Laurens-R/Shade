//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_LOADED_PROGRAM_HPP
#define SHADE_LOADED_PROGRAM_HPP

#include <functional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>

#include "../programs/compiled_source.hpp"

/// The texts of all errors of `load`, one on each line.
inline std::string load_program(shade::runtime &runtime, const std::string_view source, const bool is_debug_build = false) {
    const auto loaded = runtime.load(compile_source(source, is_debug_build));
    std::string text;

    if (!loaded) {
        for (const auto &error : loaded.error()) {
            text += error.path + ": " + error.text + "\n";
        }
    }

    return text;
}

/// Loads and runs a program in a debug and a release build, which must both finish. `use` then gets the runtime. After it, only the variables of modules can have blocks, and the end releases these.
inline void use_program(const std::string_view source, const std::function<void(shade::runtime &)> &add, const std::function<void(shade::runtime &)> &use) {
    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build ? "in a debug build" : "in a release build");
        shade::runtime runtime;
        add(runtime);
        ASSERT_EQ(load_program(runtime, source, is_debug_build), "");
        const auto result = runtime.run();
        ASSERT_TRUE(result) << result.error().what();
        ASSERT_EQ(*result, 0);
        const auto block_count = runtime.get_memory_usage().block_count;
        use(runtime);
        EXPECT_EQ(runtime.get_memory_usage().block_count, block_count);
        const auto ended = runtime.end();
        ASSERT_TRUE(ended) << ended.error().what();
        EXPECT_EQ(*ended, 0);
        EXPECT_TRUE(runtime.get_memory_origins().empty());
    }
}

#endif //SHADE_LOADED_PROGRAM_HPP
