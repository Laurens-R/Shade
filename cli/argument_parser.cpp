//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "argument_parser.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <system_error>
#include <utility>

#include <shared/runtime/command_path.hpp>

namespace shade {
    namespace {
        constexpr std::string_view option_indicator = "--";
        constexpr std::string_view debug_option = "--debug";
        constexpr std::string_view test_option = "--test";
        constexpr std::string_view filter_option = "--filter";
        constexpr std::string_view bytecode_file_extension = ".sbc";

        /// An option that is followed by the path of a file to write.
        struct path_option {
            std::string_view name;
            /// Where its path is stored.
            std::optional<std::string> command_arguments::*path;
            bool is_dump = false;
        };

        constexpr std::array path_options = {
            path_option{.name = "--dump-ast", .path = &command_arguments::ast_path, .is_dump = true},
            path_option{.name = "--dump-bytecode", .path = &command_arguments::bytecode_path, .is_dump = true},
            path_option{.name = argument_parser::out_option, .path = &command_arguments::bytecode_file_path},
            path_option{.name = argument_parser::compile_option, .path = &command_arguments::executable_path}
        };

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

        std::optional<std::string> find_test_conflict(const command_arguments &arguments) {
            if (!arguments.runs_tests) {
                return arguments.test_filter ? std::optional(std::format("The option `{}` needs `{}`.", filter_option, test_option)) : std::nullopt;
            }

            const auto output_option = std::ranges::find_if(path_options, [&](const path_option &option) { return (arguments.*option.path).has_value(); });

            return output_option == path_options.end() ? std::nullopt : std::optional(std::format("The options `{}` and `{}` cannot be used together.", test_option, output_option->name));
        }

        std::optional<std::string> find_conflict(const command_arguments &arguments) {
            if (auto conflict = find_test_conflict(arguments)) {
                return conflict;
            }

            for (size_t index = 0; index < path_options.size(); ++index) {
                const auto &first = path_options[index];

                for (const auto &second : std::span(path_options).subspan(index + 1)) {
                    if (!(arguments.*first.path) || !(arguments.*second.path) || !is_same_file(*(arguments.*first.path), *(arguments.*second.path))) {
                        continue;
                    }

                    if (first.is_dump && second.is_dump) {
                        return "The AST and the bytecode cannot be written to the same file.";
                    }

                    return argument_parser::describe_same_file(first.name, second.name);
                }
            }

            for (const auto &option : path_options) {
                const auto &path = arguments.*option.path;

                if (path && is_same_file(*path, arguments.path)) {
                    return std::format("{} would replace the file `{}`.", option.is_dump ? "The dump" : std::format("The option `{}`", option.name), arguments.path);
                }
            }

            return std::nullopt;
        }
    }

    std::string argument_parser::describe_same_file(const std::string_view first_option, const std::string_view second_option) {
        return std::format("The options `{}` and `{}` cannot write to the same file.", first_option, second_option);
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

            if (argument == test_option) {
                if (result.runs_tests) {
                    return used_twice;
                }

                result.runs_tests = true;
                continue;
            }

            const bool is_filter = argument == filter_option;
            const auto option = std::ranges::find(path_options, argument, &path_option::name);

            if (!is_filter && option == path_options.end()) {
                return std::unexpected(std::format("The option `{}` does not exist.", argument));
            }

            auto &value = is_filter ? result.test_filter : result.*option->path;

            if (value) {
                return used_twice;
            }

            //the argument after the option is its path or text
            ++index;

            if (index == arguments.size() || arguments[index].empty() || arguments[index].starts_with(option_indicator)) {
                return std::unexpected(std::format("The option `{}` needs a {}.", argument, is_filter ? "text" : "path"));
            }

            if (argument == out_option && !arguments[index].ends_with(bytecode_file_extension)) {
                return std::unexpected(std::format("The path of `{}` must end with `{}`.", out_option, bytecode_file_extension));
            }

            value = arguments[index];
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
