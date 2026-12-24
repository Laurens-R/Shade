//
// Created by laure on 11/09/2026.
//

#include "compiler.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include "analysis/code_analyzer.hpp"
#include "emit/bytecode_emitter.hpp"
#include "emit/bytecode_limit_check.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

namespace shade {
    namespace {
        /// Empty if the file cannot be read.
        std::optional<std::string> read_file(const std::filesystem::path &path) {
            std::error_code error;

            //a directory can be opened on macOS, but not read
            if (std::filesystem::is_directory(path, error)) {
                return std::nullopt;
            }

            std::ifstream file(path, std::ios::binary);

            if (!file) {
                return std::nullopt;
            }

            return std::string(std::istreambuf_iterator(file), {});
        }
    }

    std::expected<bytecode_program, std::vector<diagnostic>> compiler::compile_from_source(const cstring &source, const compile_options &options) {
        compile_context context;

        auto lexer = shade::lexer(source, context);
        const auto tokens = lexer.tokenize();

        auto parser = shade::parser(context, tokens);

        //the first pass finds all types, so that the second pass can resolve them without requiring declarations in source order.
        parser.first_mapping_pass();
        parser.second_parsing_pass();

        //everything without an error can still be checked, so this also runs after an error of the parser
        code_analyzer(context).analyze();

        if (!context.get_errors().empty()) {
            return std::unexpected(context.get_errors());
        }

        //todo optimize the bytecode, unless this is a debug build.
        auto program = bytecode_emitter::emit(context.get_program_structure(), options);
        bytecode_limit_check::check(context, program);

        if (!context.get_errors().empty()) {
            return std::unexpected(context.get_errors());
        }

        return program;
    }

    std::expected<bytecode_program, std::vector<diagnostic>> compiler::compile_from_path(const cstring &source_path, const compile_options &options) {
        const auto source = read_file(source_path.to_c_string());

        if (!source) {
            //the error has no place in the source
            return std::unexpected(std::vector{diagnostic{.line = 0, .column = 0, .message = "The file cannot be read."}});
        }

        return compile_from_source(cstring(std::string_view(*source)), {.is_debug_build = options.is_debug_build, .source_name = source_path});
    }
} // shade
