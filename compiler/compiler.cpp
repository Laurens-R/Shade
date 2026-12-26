//
// Created by laure on 11/09/2026.
//

#include "compiler.hpp"

#include <optional>

#include "analysis/code_analyzer.hpp"
#include "emit/bytecode_emitter.hpp"
#include "emit/bytecode_limit_check.hpp"
#include "lexer/language_token.hpp"
#include "optimize/bytecode_optimizer.hpp"
#include "parser/parser.hpp"
#include "source/source_loader.hpp"

namespace shade {
    namespace {
        /// Does everything after loading. The tokens are empty if a file is missing.
        std::expected<bytecode_program, std::vector<diagnostic>> compile(compile_context &context, const std::optional<std::vector<language_token>> &tokens, const compile_options &options) {
            if (!tokens) {
                return std::unexpected(context.get_errors());
            }

            auto parser = shade::parser(context, *tokens);

            //the first pass finds all types, so that the second pass can resolve them without requiring declarations in source order.
            parser.first_mapping_pass();
            parser.second_parsing_pass();

            //everything without an error can still be checked, so this also runs after an error of the parser
            code_analyzer(context).analyze();

            if (!context.get_errors().empty()) {
                return std::unexpected(context.get_errors());
            }

            auto program = bytecode_emitter::emit(context, options);
            bytecode_limit_check::check(context, program);

            if (!context.get_errors().empty()) {
                return std::unexpected(context.get_errors());
            }

            if (!options.is_debug_build) {
                bytecode_optimizer::optimize(program);
            }

            return program;
        }
    }

    std::expected<bytecode_program, std::vector<diagnostic>> compiler::compile_from_source(const cstring &source, const compile_options &options) {
        compile_context context;

        return compile(context, source_loader(context, options).load_text(source), options);
    }

    std::expected<bytecode_program, std::vector<diagnostic>> compiler::compile_from_path(const cstring &source_path, const compile_options &options) {
        compile_context context;

        return compile(context, source_loader(context, options).load_file(source_path), options);
    }
} // shade
