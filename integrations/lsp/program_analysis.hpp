//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_PROGRAM_ANALYSIS_HPP
#define SHADE_PROGRAM_ANALYSIS_HPP

#include <filesystem>
#include <optional>
#include <unordered_map>
#include <vector>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/compiler.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <compiler/frontend/meta/source_range.hpp>
#include <compiler/frontend/source/source_finder.hpp>

#include "editor_types.hpp"
#include "source_text.hpp"

namespace shade {
    /// The result of analyzing one program. It never changes afterwards. See /docs/integrations/lsp.md#analyses.
    class program_analysis {
        private:
            compiler p_compiler;
            /// Gives the texts that the compiler has used.
            source_finder p_sources;
            /// The texts that have been asked for, by their real path. Empty for a file that cannot be read.
            std::unordered_map<std::filesystem::path::string_type, std::optional<source_text>> p_texts;

            const source_text *get_text(const std::filesystem::path &real_path);

        public:
            /// Throws a `compiler_exception` for a mistake in the compiler.
            program_analysis(const std::filesystem::path &main_file, const compile_options &options);

            [[nodiscard]] const std::vector<diagnostic> &get_errors() const;
            [[nodiscard]] const std::vector<diagnostic> &get_warnings() const;

            /// Only what stays valid may be used, see /docs/integrations/lsp.md#what-stays-valid.
            [[nodiscard]] program_structure &get_program_structure();

            /// False if the parser did not run, such as after an import that cannot be found. Only the primitive types are there then.
            [[nodiscard]] bool has_definitions();

            /// Whether the program has the file with this real path.
            [[nodiscard]] bool contains(const std::filesystem::path &real_path) const;

            /// The position in the program of a place in a file. Empty if the program does not have the file.
            [[nodiscard]] std::optional<source_position> find_position(const std::filesystem::path &real_path, const source_position &place) const;

            /// The real path of the file that a position is in.
            [[nodiscard]] const std::filesystem::path &get_path(const source_position &position) const;

            /// The place of the name or symbol at a position, for the editor.
            [[nodiscard]] file_range get_token_place(const source_position &position);

            /// The place of a definition, for the editor. It ends at the end of the file if the definition ends in another one.
            [[nodiscard]] file_range get_place(const source_range &range);
    };
} // shade

#endif //SHADE_PROGRAM_ANALYSIS_HPP
