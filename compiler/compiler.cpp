//
// Created by laure on 11/09/2026.
//

#include "compiler.hpp"

#include "analysis/code_analyzer.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

#include "compile_context.hpp"

namespace shade {
    void compiler::compile_from_source(const cstring &source) {
        compile_context context;

        auto lexer = shade::lexer(source, context);
        const auto tokens = lexer.tokenize();

        auto parser = shade::parser(context, tokens);

        //the first pass finds all types, so that the second pass can resolve them without requiring declarations in source order.
        parser.first_mapping_pass();
        parser.second_parsing_pass();

        //everything without an error can still be checked, so this also runs after an error of the parser
        code_analyzer(context).analyze();

        //todo optimize the AST, generate and optimize the bytecode, and compile it ahead of time into an executable image.
    }

    void compiler::compile_from_path(const cstring &source_path) {
        //todo load the Shade source from the path.
        const cstring source = cstring::empty();
        compile_from_source(source);
    }
} // shade
