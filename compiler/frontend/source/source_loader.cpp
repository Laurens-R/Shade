//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "source_loader.hpp"

#include <format>
#include <utility>

#include <shared/spelling.hpp>

#include "../compile_context.hpp"
#include "../compile_options.hpp"
#include "source_table.hpp"

namespace shade {
    source_loader::source_loader(compile_context &context, const compile_options &options)
        : p_context(context), p_finder(options), p_name_of_text(options.source_name) {
    }

    void source_loader::log_missing_file(const source_position &position, const std::string_view message) {
        p_context.log_error(position, cstring(message));
        p_is_complete = false;
    }

    void source_loader::open(const cstring &source, const file_number number, const uint32_t part, const std::optional<std::filesystem::path> &folder) {
        p_open_files.push_back({.number = number, .folder = folder, .tokens = lexer(source, part, p_tokens, p_context), .last_import = {}});
    }

    std::optional<std::filesystem::path> source_loader::register_file(const std::filesystem::path &path) {
        const auto real_path = source_finder::get_real_path(path);

        return p_loaded_files.insert(real_path.native()).second ? std::optional(real_path) : std::nullopt;
    }

    void source_loader::import_file(const source_position &position) {
        auto &importing_file = p_open_files.back();
        const auto text = importing_file.tokens.read_text();

        if (!text) {
            log_missing_file(position, std::format("Expected the path of a file between quotes after `{}`.", spelling::modules::keyword_import));
            return;
        }

        if (!importing_file.tokens.read_end_of_statement()) {
            p_context.log_error(text->position, cstring(std::format("Expected a `{}` after the path of the file.", spelling::actions::end_of_statement)));
        }

        const auto path = p_finder.find(text->value, importing_file.folder);

        if (!path) {
            log_missing_file(text->position, path.error());
            return;
        }

        //before its own imports are performed, so that files that import each other do not go on forever
        const auto real_path = register_file(*path);

        if (!real_path) {
            return;
        }

        const auto source = p_finder.read(*real_path);

        if (!source) {
            log_missing_file(text->position, std::format("The file `{}` cannot be read.", text->value.to_std_string_view()));
            return;
        }

        auto &sources = p_context.get_source_table();
        const auto number = sources.add_file(source_finder::get_text(path->lexically_normal()), *real_path);
        open(*source, number, sources.add_part(number), path->parent_path());
    }

    std::optional<std::vector<language_token>> source_loader::read_open_files() {
        while (!p_open_files.empty()) {
            if (const auto import_position = p_open_files.back().tokens.read_until_import()) {
                p_open_files.back().last_import = *import_position;
                import_file(*import_position);
                continue;
            }

            p_open_files.pop_back();

            if (!p_open_files.empty()) {
                auto &importing_file = p_open_files.back();
                importing_file.tokens.set_part(p_context.get_source_table().add_part(importing_file.number, importing_file.last_import.line, importing_file.last_import.column));
            }
        }

        return p_is_complete ? std::optional(std::move(p_tokens)) : std::nullopt;
    }

    std::optional<std::vector<language_token>> source_loader::load_file(const cstring &path) {
        const auto file_path = source_finder::get_path(path.to_std_string_view());
        //the first file, so it has not been loaded before
        const auto real_path = register_file(file_path).value_or(file_path);
        p_context.get_source_table().set_main_file(path, real_path);
        const auto source = p_finder.read(real_path);

        if (!source) {
            //the error has no place in the source
            log_missing_file({}, "The file cannot be read.");
            return std::nullopt;
        }

        p_finder.set_main_folder(file_path.parent_path());
        open(*source, file_number{0}, 0, file_path.parent_path());

        return read_open_files();
    }

    std::optional<std::vector<language_token>> source_loader::load_text(const cstring &source) {
        p_context.get_source_table().set_main_file(p_name_of_text);
        open(source, file_number{0}, 0, std::nullopt);

        return read_open_files();
    }
} // shade
