//
// Created by laure on 11/09/2026.
//

#include "compiler.hpp"

#include <format>

#include <shared/limits.hpp>

#include "analysis/code_analyzer.hpp"
#include "ast/ast_printer.hpp"
#include "compiler_exception.hpp"
#include "emit/bytecode_emitter.hpp"
#include "emit/bytecode_limit_check.hpp"
#include "optimize/bytecode_optimizer.hpp"
#include "optimize/calls/remaining_macro_call.hpp"
#include "parser/parser.hpp"
#include "source/source_loader.hpp"

namespace shade {
    static std::string describe(const remaining_call_reason reason) {
        switch (reason) {
            case remaining_call_reason::calls_itself: return "the macro can call itself through a lambda";
            case remaining_call_reason::function_too_large: return "the function around it would become too large";
            case remaining_call_reason::program_too_large: return "the program would become too large";
            case remaining_call_reason::too_much_stack_for_macros: return std::format("the macros in this function would need more than {} bytes of the stack", limits::maximum_macro_slots_size);
            case remaining_call_reason::too_much_stack_for_function: return std::format("the function around it would need more than {} bytes of the stack", limits::maximum_replacing_stack_size);
        }

        throw compiler_exception("compiler: this reason for a remaining call has no text.");
    }

    void compiler::start_program() {
        p_context = std::make_unique<compile_context>();
        p_ast_text = std::nullopt;
    }

    std::optional<bytecode_program> compiler::compile(const std::optional<std::vector<language_token>> &tokens, const compile_options &options) {
        if (!tokens) {
            return std::nullopt;
        }

        auto &context = *p_context;
        auto parser = shade::parser(context, *tokens);

        //the first pass finds all types, so that the second pass can resolve them without requiring declarations in source order.
        parser.first_mapping_pass();
        parser.second_parsing_pass();

        //everything without an error can still be checked, so this also runs after an error of the parser
        code_analyzer(context).analyze();

        if (options.keeps_ast_text) {
            p_ast_text = ast_printer::print(context);
        }

        if (options.stops_after_analysis || !context.get_errors().empty()) {
            return std::nullopt;
        }

        auto program = bytecode_emitter::emit(context, options);
        bytecode_limit_check::check(context, program);

        if (!context.get_errors().empty()) {
            return std::nullopt;
        }

        if (!options.is_debug_build) {
            for (const auto &[position, name, reason] : bytecode_optimizer::optimize(program)) {
                context.log_warning(context.get_source_table().get_position(position), cstring(std::format("This call of the macro `{}` was not replaced by its code, because {}.", name, describe(reason))));
            }
        }

        return program;
    }

    std::optional<bytecode_program> compiler::compile_from_source(const cstring &source, const compile_options &options) {
        start_program();

        return compile(source_loader(*p_context, options).load_text(source), options);
    }

    std::optional<bytecode_program> compiler::compile_from_path(const cstring &source_path, const compile_options &options) {
        start_program();

        return compile(source_loader(*p_context, options).load_file(source_path), options);
    }

    const std::vector<diagnostic> &compiler::get_errors() const {
        return p_context->get_errors();
    }

    const std::vector<diagnostic> &compiler::get_warnings() const {
        return p_context->get_warnings();
    }

    const std::optional<std::string> &compiler::get_ast_text() const {
        return p_ast_text;
    }

    program_structure &compiler::get_program_structure() {
        return p_context->get_program_structure();
    }

    const source_table &compiler::get_source_table() const {
        return p_context->get_source_table();
    }
} // shade
