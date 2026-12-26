//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DEFINITION_FINDER_HPP
#define SHADE_DEFINITION_FINDER_HPP

#include <optional>
#include <span>
#include <variant>
#include <vector>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "name_reader.hpp"

namespace shade {
    struct found_enum_entry {
        const type_definition *type;
        const enum_entry *entry;
    };

    /// Something in the source that a name can refer to.
    using found_definition = std::variant<const module_definition *, type_definition *, const function_definition *, const variable_definition *, const function_argument *, found_enum_entry>;

    /// Where the cursor is.
    struct cursor_place {
        source_position position;
        /// The innermost one. Empty outside a function. It can be the method of a lambda.
        const function_definition *function = nullptr;
        /// The struct or enum in the source. Empty outside one.
        type_definition *type = nullptr;
        module_definition *module = nullptr;
    };

    /// Finds what a name refers to, only with the program structure. See /docs/integrations/lsp.md#looking-up-a-name.
    class definition_finder {
        private:
            program_structure &p_structure;

            /// What is known about a part of a value and everything before it.
            struct resolved_part {
                std::vector<found_definition> definitions;
                /// Empty if it is not known, or if the part is not a value.
                std::optional<type_expression> type;
            };

            [[nodiscard]] resolved_part resolve(std::span<const name_part> parts, const cursor_place &place) const;

            [[nodiscard]] std::vector<found_definition> find_name(const cstring &name, const cursor_place &place) const;

            [[nodiscard]] std::vector<found_definition> find_in_modules(const cstring &path, module_definition &module) const;

        public:
            explicit definition_finder(program_structure &structure);

            /// Whether the definition is in the source itself, so it is not an instance or generated.
            static bool is_in_source(const type_definition &type);
            static bool is_in_source(const function_definition &function);

            /// The struct of which code can use the members by their name only. It is that around a lambda, and not that of the lambda itself. Returns nullptr if there is none.
            static type_definition *get_surrounding_struct(const cursor_place &place);

            /// The places of the name. A module has one for each part. Empty for something that is not in the source.
            static std::vector<source_position> get_positions(const found_definition &definition);

            /// The fields and methods with this name, without constructors and destructors.
            static std::vector<found_definition> find_members(type_definition &type, const cstring &name);

            [[nodiscard]] cursor_place find_place(const source_position &position) const;

            /// What the last part refers to. Functions with the same name give several definitions. Empty if it is not known.
            [[nodiscard]] std::vector<found_definition> find(std::span<const name_part> parts, const cursor_place &place) const;

            /// The type of the value. Empty if it is not known.
            [[nodiscard]] std::optional<type_expression> find_type(std::span<const name_part> parts, const cursor_place &place) const;
    };
} // shade

#endif //SHADE_DEFINITION_FINDER_HPP
