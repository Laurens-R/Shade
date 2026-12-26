//
// Created by laure on 11/09/2026.
//

#ifndef SHADE_COMPILECONTEXT_H
#define SHADE_COMPILECONTEXT_H

#include <cstddef>
#include <optional>
#include <vector>

#include "../../shared/utils/cstring.hpp"
#include "lexer/language_token.hpp"
#include "meta/definition_pointer.hpp"
#include "meta/instance_origin.hpp"
#include "meta/program_structure.hpp"
#include "meta/source_position.hpp"
#include "source/source_table.hpp"

namespace shade {
    /// The use of generic code that the parser is working on. Errors in that code are reported at the place of use.
    struct generic_use {
        source_position position;
        /// The instance, or the method of it, such as `box<i32>::get`.
        cstring name;
        const instance_origin *instance;
        /// The instance that the code belongs to: the struct, or the function or method of which the body is parsed.
        definition_pointer definition;
    };

    /// Where an error is in generic code that was parsed for an instance.
    struct position_in_instance {
        definition_pointer instance;
        source_position position;
    };

    struct diagnostic {
        /// The name of the file, which can be empty for a source that is only a text.
        cstring file;
        /// Line 0 for an error that has no place in the source.
        source_position position;
        cstring message;
        /// Empty for an error outside an instance.
        std::optional<position_in_instance> origin = std::nullopt;
    };

    class compile_context {
        private:
            std::vector<diagnostic> p_errors;
            std::vector<diagnostic> p_warnings;
            std::vector<diagnostic> p_information;
            std::vector<diagnostic> p_debug_messages;

            source_table p_source_table;
            program_structure p_program_structure;
            std::optional<generic_use> p_generic_use;
        public:
            const std::vector<diagnostic> &get_errors() const;
            const std::vector<diagnostic> &get_warnings() const;
            const std::vector<diagnostic> &get_information() const;
            const std::vector<diagnostic> &get_debug_messages() const;
            source_table &get_source_table();
            program_structure &get_program_structure();

            /// Empty while the parser works on code that is not generic, or on the generic code itself.
            const std::optional<generic_use> &get_generic_use() const;
            void set_generic_use(const std::optional<generic_use> &use);

            /// The place outside an instance where something at the given token is used.
            source_position get_position_of_use(const language_token &token) const;

            void log_error(const source_position &position, const cstring &message);
            void log_warning(const source_position &position, const cstring &message);
            void log_information(const source_position &position, const cstring &message);
            void log_debug(const source_position &position, const cstring &message);
    };
} // shade

#endif //SHADE_COMPILECONTEXT_H
