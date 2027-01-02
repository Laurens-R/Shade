//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ARGUMENT_PARSER_HPP
#define SHADE_ARGUMENT_PARSER_HPP

#include <expected>
#include <span>
#include <string>
#include <string_view>

#include "command_arguments.hpp"

namespace shade {
    /// Reads the arguments of the command. The options and the file can be in any order. See /docs/runtime/loading-and-running.md#options.
    class argument_parser {
        public:
            /// How the command must be used.
            static constexpr std::string_view usage = "Usage: shade [--debug] [--dump-ast <path>] [--dump-bytecode <path>] [--out <path>] [--compile <path>] <file>\n"
                                                       "       shade --test [--filter <text>] [--debug] <file or folder>";

            static constexpr std::string_view out_option = "--out";
            static constexpr std::string_view compile_option = "--compile";

            /// The text of the mistake that two options have the same path.
            static std::string describe_same_file(std::string_view first_option, std::string_view second_option);

            /// Returns the text of the first mistake if the command is used in a wrong way. The arguments do not contain the name of the command.
            static std::expected<command_arguments, std::string> parse(std::span<const std::string_view> arguments);
    };
} // shade

#endif //SHADE_ARGUMENT_PARSER_HPP
