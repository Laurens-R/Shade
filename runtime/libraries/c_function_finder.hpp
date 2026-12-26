//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_FUNCTION_FINDER_HPP
#define SHADE_C_FUNCTION_FINDER_HPP

#include <cstdint>
#include <deque>
#include <expected>
#include <filesystem>
#include <string>

#include <compiler/backend/external_target.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/external_library.hpp>

#include "library_finder.hpp"

namespace shade {
    class runtime;

    /// Makes the target for each C function of a program. See /docs/runtime/external-functions.md#finding-a-c-function.
    class c_function_finder {
        private:
            /// What is called instead of a function that does not exist.
            struct missing_function {
                runtime *owner = nullptr;
                std::string text;
            };

            runtime &p_owner;
            library_finder p_libraries;
            /// The generated code refers to these elements, and a deque never moves them.
            std::deque<missing_function> p_missing_functions;

            /// The library for this platform, or else the one without a platform. Returns nullptr if there is none.
            [[nodiscard]] static const external_library *choose_library(const external_function &function);
            static bool report_missing_function(void *context, const uint64_t *arguments, uint64_t *result);

            [[nodiscard]] std::expected<uint64_t, std::string> find_address(const external_function &function);

        public:
            explicit c_function_finder(runtime &owner);

            void add_folder(const std::filesystem::path &folder);

            /// The function, or something that gives a runtime error when it is called. The target can be used as long as this object exists.
            [[nodiscard]] external_target find(const external_function &function);
    };
} // shade

#endif //SHADE_C_FUNCTION_FINDER_HPP
