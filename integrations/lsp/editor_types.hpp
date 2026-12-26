//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EDITOR_TYPES_HPP
#define SHADE_EDITOR_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace shade {
    /// A place as the editor describes it, see /docs/integrations/lsp.md#files-and-positions. Everything starts at 0.
    struct editor_position {
        uint32_t line = 0;
        /// In units of UTF-16.
        uint32_t character = 0;

        auto operator<=>(const editor_position &) const = default;
    };

    /// The end is the first place after the range.
    struct editor_range {
        editor_position start;
        editor_position end;

        bool operator==(const editor_range &) const = default;
    };

    struct file_range {
        /// The real path.
        std::filesystem::path path;
        editor_range range;

        bool operator==(const file_range &) const = default;
    };

    /// The numbers are those of the protocol, as for the other enums in this file.
    enum class editor_severity {
        error = 1,
        warning = 2
    };

    struct related_place {
        file_range place;
        std::string message;

        bool operator==(const related_place &) const = default;
    };

    struct editor_diagnostic {
        editor_range range;
        editor_severity severity = editor_severity::error;
        std::string message;
        std::optional<related_place> related;

        bool operator==(const editor_diagnostic &) const = default;
    };

    /// All diagnostics of one file. An empty list removes those that the editor shows.
    struct file_diagnostics {
        std::filesystem::path path;
        std::vector<editor_diagnostic> diagnostics;
    };

    enum class outline_kind {
        module_definition = 2,
        method = 6,
        field = 8,
        constructor = 9,
        enum_type = 10,
        function = 12,
        variable = 13,
        enum_entry = 22,
        struct_type = 23
    };

    struct outline_item {
        std::string name;
        /// The declaration, such as `i32 x`. It can be empty.
        std::string detail;
        outline_kind kind = outline_kind::variable;
        editor_range range;
        /// The name, which is always inside the range.
        editor_range name_range;
        std::vector<outline_item> children;
    };

    enum class completion_kind {
        method = 2,
        function = 3,
        field = 5,
        variable = 6,
        module_definition = 9,
        enum_type = 13,
        enum_entry = 20,
        struct_type = 22
    };

    struct completion_item {
        std::string name;
        completion_kind kind = completion_kind::variable;
        /// The declaration, such as `i32 x`.
        std::string detail;
    };

    struct call_signature {
        /// The complete declaration.
        std::string text;
        /// Each parameter as it is written in the text.
        std::vector<std::string> parameters;
    };

    struct signature_list {
        std::vector<call_signature> signatures;
        size_t active_signature = 0;
        size_t active_parameter = 0;
    };

    /// See /docs/integrations/lsp.md#settings. The path is empty if the setting is left out.
    struct server_settings {
        std::filesystem::path lib_folder;
    };
} // shade

#endif //SHADE_EDITOR_TYPES_HPP
