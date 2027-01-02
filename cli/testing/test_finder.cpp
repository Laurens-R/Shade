//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_finder.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <system_error>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/lexer/lexer.hpp>
#include <compiler/frontend/source/source_finder.hpp>
#include <shared/spelling.hpp>

namespace shade {
    namespace {
        constexpr std::string_view source_extension = ".shade";

        bool is_hidden(const std::filesystem::path &path) {
            return path.filename().native().starts_with('.');
        }
    }

    std::vector<std::filesystem::path> test_finder::find_files(const std::filesystem::path &folder) {
        std::vector<std::filesystem::path> files;
        std::error_code error;

        //it does not follow a symbolic link to a folder
        for (std::filesystem::recursive_directory_iterator entry(folder, std::filesystem::directory_options::skip_permission_denied, error), end; !error && entry != end; entry.increment(error)) {
            std::error_code entry_error;

            if (entry->is_directory(entry_error)) {
                if (is_hidden(entry->path())) {
                    entry.disable_recursion_pending();
                }
            } else if (entry->path().extension() == source_extension) {
                files.push_back(entry->path().lexically_normal());
            }
        }

        std::ranges::sort(files);

        return files;
    }

    bool test_finder::has_test(const std::filesystem::path &path) {
        const auto source = source_finder(compile_options()).read(path);

        if (!source) {
            return true;
        }

        //the errors do not matter, because the compiler finds them again
        compile_context context;
        std::vector<language_token> tokens;
        lexer lexer(*source, 0, tokens, context);

        while (lexer.read_until_import()) {
            (void) lexer.read_text();
        }

        for (size_t index = 1; index < tokens.size(); ++index) {
            if (tokens[index].has_spelling(spelling::attributes::test) && tokens[index - 1].has_spelling(spelling::attributes::attr_indicator)) {
                return true;
            }
        }

        return false;
    }
} // shade
