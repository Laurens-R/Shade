//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "file_compiler.hpp"

#include <format>
#include <string_view>

#include <compiler/frontend/compiler.hpp>
#include <shared/utils/cstring.hpp>

#include "command_folder.hpp"

namespace shade {
    namespace {
        constexpr std::string_view lib_folder_name = "lib";

        /// The kind is `error` or `warning`.
        std::string describe(const diagnostic &diagnostic, const std::string_view kind) {
            const auto &position = diagnostic.position;
            std::string place = diagnostic.file.to_std_string();

            if (position.line != 0) {
                place += std::format(":{}", position.line);
            }

            if (position.column != 0) {
                place += std::format(":{}", position.column);
            }

            return std::format("{}: {}: {}", place, kind, diagnostic.message.to_std_string_view());
        }
    }

    void file_compiler::write_diagnostics(const compiler &compiler, std::ostream &errors) {
        for (const auto &error : compiler.get_errors()) {
            errors << describe(error, "error") << '\n';
        }

        for (const auto &warning : compiler.get_warnings()) {
            errors << describe(warning, "warning") << '\n';
        }
    }

    std::optional<bytecode_program> file_compiler::compile(compiler &compiler, const std::string &path, compile_options options, std::ostream &errors) {
        const auto folder = command_folder::get();
        options.import_folder = folder.empty() ? folder : folder / lib_folder_name;
        auto program = compiler.compile_from_path(cstring(path), options);
        write_diagnostics(compiler, errors);

        return program;
    }
} // shade
