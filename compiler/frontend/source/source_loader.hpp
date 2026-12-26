//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_SOURCE_LOADER_HPP
#define SHADE_SOURCE_LOADER_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/utils/cstring.hpp>

#include "../lexer/language_token.hpp"
#include "../lexer/lexer.hpp"
#include "../meta/source_position.hpp"
#include "source_finder.hpp"

namespace shade {
    class compile_context;
    struct compile_options;

    /// Converts the main file and all files that it imports into one list of tokens. See /docs/compiler/source-loading.md.
    class source_loader {
        private:
            /// A file of which not all tokens have been read.
            struct open_file {
                file_number number;
                /// Empty for a text that is not a file.
                std::optional<std::filesystem::path> folder;
                lexer tokens;
                /// The place of the last import, where the next part of the file starts.
                source_position last_import;
            };

            compile_context &p_context;
            source_finder p_finder;
            cstring p_name_of_text;
            std::vector<language_token> p_tokens;
            /// Each file after the first one is imported by the one before it. A list and not a recursion, so that a long chain of imports does not use the stack.
            std::vector<open_file> p_open_files;
            /// The real path of each file that has been opened, also if all of its tokens have been read.
            std::unordered_set<std::filesystem::path::string_type> p_loaded_files;
            bool p_is_complete = true;

            void log_missing_file(const source_position &position, std::string_view message);

            void open(const cstring &source, file_number number, uint32_t part, const std::optional<std::filesystem::path> &folder);

            /// Returns the real path of the file. Empty if it has been loaded before, also through another path.
            std::optional<std::filesystem::path> register_file(const std::filesystem::path &path);

            /// Performs the import of which the last open file has just read the keyword, by opening its file.
            void import_file(const source_position &position);

            std::optional<std::vector<language_token>> read_open_files();

        public:
            source_loader(compile_context &context, const compile_options &options);

            /// Empty if a file is missing, so that the parser cannot run. The errors have then been logged. A loader can only be used once.
            std::optional<std::vector<language_token>> load_file(const cstring &path);
            std::optional<std::vector<language_token>> load_text(const cstring &source);
    };
} // shade

#endif //SHADE_SOURCE_LOADER_HPP
