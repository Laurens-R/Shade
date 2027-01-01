//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LOAD_ERROR_HPP
#define SHADE_LOAD_ERROR_HPP

#include <cstdint>
#include <string>

namespace shade {
    /// See /docs/runtime/host-interface.md#checks-while-loading.
    enum class load_error_kind : uint8_t {
        function_is_missing,
        function_is_unknown,
        wrong_return_type,
        function_is_ambiguous,
        type_is_not_registered,
        type_is_unknown,
        struct_is_different,
        enum_is_different,
        /// Only for `load_file`.
        file_cannot_be_read,
        invalid_bytecode,
        processor_is_not_supported,
        no_memory_left
    };

    /// A reason why a program cannot be loaded.
    struct load_error {
        load_error_kind kind = load_error_kind::invalid_bytecode;
        std::string text;
        /// The function or type that the error is about. Empty if it is about the whole program, or about the module-level statements.
        std::string path;

        bool operator==(const load_error &) const = default;
    };
} // shade

#endif //SHADE_LOAD_ERROR_HPP
