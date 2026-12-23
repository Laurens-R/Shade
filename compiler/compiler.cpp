//
// Created by laure on 11/09/2026.
//

#include "compiler.hpp"

#include "analysis/code_analyzer.hpp"
#include "emit/bytecode_emitter.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

namespace shade {
    std::expected<bytecode_program, std::vector<diagnostic>> compiler::compile_from_source(const cstring &source, [[maybe_unused]] const compile_options &options) {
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
        return bytecode_emitter::emit(context.get_program_structure());
    }

    std::expected<bytecode_program, std::vector<diagnostic>> compiler::compile_from_path([[maybe_unused]] const cstring &source_path, const compile_options &options) {
        //todo load the Shade source from the path.
        const cstring source = cstring::empty();

        return compile_from_source(source, options);
    }
} // shade
