//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_JOIN_EMITTER_HPP
#define SHADE_TEXT_JOIN_EMITTER_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

#include "emitted_text.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct language_token;

    /// Emits a `+` or `+=` that joins texts, together with every `+` that is directly inside it. Each object emits one text. See /docs/compiler/code-generation/strings.md#joining.
    class text_join_emitter {
        private:
            /// One of the texts in the list for the runtime.
            struct joined_part {
                /// `nullptr` if the text is known during compilation.
                const ast_node *node = nullptr;
                /// Constants next to each other are one part.
                std::string constant;
                /// Whether the code of a later part can give another text to the string of this one.
                bool can_be_replaced = false;
            };

            function_context &p_context;
            /// From left to right.
            std::vector<joined_part> p_parts;
            /// The part that is read next.
            size_t p_next_part = 0;
            register_number p_list{};
            /// The totals of the parts that have been read and are not constant. Empty before the first one.
            std::optional<register_number> p_length;
            std::optional<register_number> p_character_count;

            static bool is_join(const ast_node &node);

            /// Determines the parts of a node, before any of them is read.
            void add_parts(const ast_node &node);
            void add_constant(std::string_view text);
            void mark_replaceable_parts();

            /// Makes the list, which already gets the constants.
            void start_list();
            void store(const emitted_text &text);

            /// Reads the parts of a node. The result is the text that the `+` around it must check. Empty for a constant and for another `+`.
            std::optional<emitted_text> read(const ast_node &node);
            /// Checks an operand of a `+`, and adds it to the totals.
            void add_to_totals(const std::optional<emitted_text> &operand, const language_token &operation);
            emitted_text join(const language_token &operation);

        public:
            explicit text_join_emitter(function_context &context);

            /// Gives a new text, which is already counted for the place that gets it.
            emitted_text emit(const ast_node &operation);

            /// The same for a `+=`. The address is that of the string that is changed. It does not get the new text yet.
            emitted_text emit_assigned(const ast_node &assignment, register_number address);
    };
} // shade

#endif //SHADE_TEXT_JOIN_EMITTER_HPP
