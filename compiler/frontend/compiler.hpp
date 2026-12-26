//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_PIPELINE_H
#define SHADE_PIPELINE_H

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/utils/cstring.hpp>

#include "compile_context.hpp"
#include "compile_options.hpp"
#include "lexer/language_token.hpp"
#include "meta/program_structure.hpp"
#include "source/source_table.hpp"

namespace shade {
    /// See /docs/compiler/code-generation/code-organisation.md#entry-point.
    class compiler {
        private:
            /// Each program gets a new one, so that nothing of the previous program remains.
            std::unique_ptr<compile_context> p_context = std::make_unique<compile_context>();

            std::optional<std::string> p_ast_text;

            /// Removes everything of the previous program.
            void start_program();

            /// Does everything after loading. The tokens are empty if a file is missing.
            std::optional<bytecode_program> compile(const std::optional<std::vector<language_token>> &tokens, const compile_options &options);

        public:
            /// Returns the bytecode of the program, or nothing if there are errors. Throws a `compiler_exception` for a part of the language that is not supported yet.
            std::optional<bytecode_program> compile_from_source(const cstring &source, const compile_options &options = {});

            std::optional<bytecode_program> compile_from_path(const cstring &source_path, const compile_options &options = {});

            /// Of the last program that was compiled.
            [[nodiscard]] const std::vector<diagnostic> &get_errors() const;

            /// Of the last program that was compiled. They do not change the result.
            [[nodiscard]] const std::vector<diagnostic> &get_warnings() const;

            /// The AST of the last program as text, also if it has errors. Empty without `keeps_ast_text`, or if a source file is missing.
            [[nodiscard]] const std::optional<std::string> &get_ast_text() const;

            /// Of the last program that was compiled, also if it has errors. Everything in it that refers to the AST, the tokens or the code map can no longer be used, see /docs/integrations/lsp.md#what-stays-valid.
            [[nodiscard]] program_structure &get_program_structure();

            /// Of the last program that was compiled.
            [[nodiscard]] const source_table &get_source_table() const;
    };
} // shade

#endif //SHADE_PIPELINE_H
