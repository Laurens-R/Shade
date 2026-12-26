//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "argument_parser.hpp"

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <system_error>
#include <utility>

#include "command_path.hpp"

namespace shade {
    namespace {
        constexpr std::string_view option_indicator = "--";
        constexpr std::string_view debug_option = "--debug";
        constexpr std::string_view dump_ast_option = "--dump-ast";
        constexpr std::string_view dump_bytecode_option = "--dump-bytecode";

        /// Where the path of a dump option is stored. Returns nullptr if there is no such option.
        std::optional<std::string> *find_dump_path(command_arguments &arguments, const std::string_view option) {
            if (option == dump_ast_option) {
                return &arguments.ast_path;
            }

            return option == dump_bytecode_option ? &arguments.bytecode_path : nullptr;
        }

        /// Whether both paths are the same file, also if they are written in another way. The files do not have to exist.
        bool is_same_file(const std::string_view first, const std::string_view second) {
            const auto first_path = get_command_path(first);
            const auto second_path = get_command_path(second);
            std::error_code error;

            //this also finds links to the same file
            if (std::filesystem::equivalent(first_path, second_path, error)) {
                return true;
            }

            const auto get_full_path = [](const std::filesystem::path &path) {
                std::error_code path_error;

                return std::filesystem::weakly_canonical(std::filesystem::absolute(path, path_error), path_error);
            };

            const auto full_path = get_full_path(first_path);

            return !full_path.empty() && full_path == get_full_path(second_path);
        }

        std::optional<std::string> find_conflict(const command_arguments &arguments) {
            if (arguments.ast_path && arguments.bytecode_path && is_same_file(*arguments.ast_path, *arguments.bytecode_path)) {
                return "The AST and the bytecode cannot be written to the same file.";
            }

            for (const auto &dump_path : {arguments.ast_path, arguments.bytecode_path}) {
                if (dump_path && is_same_file(*dump_path, arguments.path)) {
                    return std::format("The dump would replace the file `{}`.", arguments.path);
                }
            }

            return std::nullopt;
        }
    }

    std::expected<command_arguments, std::string> argument_parser::parse(const std::span<const std::string_view> arguments) {
        command_arguments result;
        const auto no_file = std::unexpected<std::string>("There is no file to run.");

        for (size_t index = 0; index < arguments.size(); ++index) {
            const auto argument = arguments[index];

            if (!argument.starts_with(option_indicator)) {
                if (argument.empty()) {
                    return no_file;
                }

                if (!result.path.empty()) {
                    return std::unexpected(std::format("There is more than one file: `{}` and `{}`.", result.path, argument));
                }

                result.path = argument;
                continue;
            }

            const auto used_twice = std::unexpected(std::format("The option `{}` is used more than once.", argument));

            if (argument == debug_option) {
                if (result.is_debug_build) {
                    return used_twice;
                }

                result.is_debug_build = true;
                continue;
            }

            auto *const dump_path = find_dump_path(result, argument);

            if (dump_path == nullptr) {
                return std::unexpected(std::format("The option `{}` does not exist.", argument));
            }

            if (*dump_path) {
                return used_twice;
            }

            //the argument after the option is its path
            ++index;

            if (index == arguments.size() || arguments[index].empty() || arguments[index].starts_with(option_indicator)) {
                return std::unexpected(std::format("The option `{}` needs a path.", argument));
            }

            *dump_path = arguments[index];
        }

        if (result.path.empty()) {
            return no_file;
        }

        if (auto conflict = find_conflict(result)) {
            return std::unexpected(*std::move(conflict));
        }

        return result;
    }
} // shade
