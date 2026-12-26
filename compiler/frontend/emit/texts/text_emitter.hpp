//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_EMITTER_HPP
#define SHADE_TEXT_EMITTER_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/utils/cstring.hpp>

#include "emitted_text.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits an expression with the type `string`, or a reference to one. See /docs/compiler/code-generation/strings.md#sharing-and-releasing.
    class text_emitter {
        private:
            /// What happens to the text, which decides who counts it.
            enum class text_use {
                /// Only this statement uses it. One that is stored somewhere does not have to be counted.
                read,
                /// The same, but other code can replace a string that has this text before it is used.
                read_later,
                /// It goes to a place that releases it later.
                keep,
                /// The same, and a variable, field or element that has it now becomes null.
                move,
                /// The same, but only for a variable or parameter of the function. Every other one keeps its text.
                give_back
            };

            function_context &p_context;

            emitted_text emit(const ast_node &node, text_use use);

            emitted_text emit_conversion(const ast_node &node, text_use use);
            /// The text of the number, `bool` or `char` in a conversion. If that is moved, its variable, field or element no longer has it.
            emitted_text emit_loose(const ast_node &conversion, text_use use);
            /// Makes a text of the address of one in C.
            emitted_text emit_text_of_c(const ast_node &node);
            /// For a string that is stored somewhere.
            emitted_text emit_stored(const ast_node &node, text_use use);

            /// Counts the text once more.
            emitted_text share(const ast_node &node, const emitted_text &text);

            /// For a text that is already counted for the one that uses it. If it is only read, the statement releases it.
            emitted_text finish_new(const ast_node &node, const emitted_text &text, text_use use);
            /// Lets the current statement release the text.
            void add_temporary(const ast_node &node, const emitted_text &text);

            [[nodiscard]] bool is_moved(const ast_node &node, text_use use) const;

            /// Whether the node makes a text of a number, `bool` or `char`.
            static bool is_loose_conversion(const ast_node &node);

        public:
            explicit text_emitter(function_context &context);

            /// The text if it is known during compilation. An optional without a text in it is null. Also for an explicit conversion, such as `string(5)`, which is no constant in the language.
            static std::optional<std::optional<cstring>> find_constant(const ast_node &node);

            /// Whether the text is known during compilation, so that it never has to be released.
            static bool is_constant(const ast_node &node);

            /// Whether the code of this expression can give another text to a string. A list and a zero value can run a constructor.
            static bool can_replace_text(const ast_node &node);

            /// A text that is known during compilation, or null.
            emitted_text emit_constant(const std::optional<cstring> &text);

            /// Reads a string that is stored at this address.
            emitted_text load(register_number address);

            /// The text for code that only uses it in this statement. It can be null. If other code can replace the text of a string before that use, the statement shares it.
            emitted_text emit_read(const ast_node &node, bool can_be_replaced = false);

            /// The same for code that uses the content of the text. Null is a runtime error.
            emitted_text emit_checked(const ast_node &node, bool can_be_replaced = false);

            /// The same as `emit_read` for `+` and the comparisons, which can also read a loose text.
            emitted_text emit_operand(const ast_node &node, bool can_be_replaced);

            /// The text of a string that is stored at this address, for an operand.
            emitted_text emit_stored_operand(const ast_node &node, register_number address, bool can_be_replaced);

            /// The same for the value after `<-`, which is no longer in its variable, field or element afterwards.
            emitted_text emit_moved_read(const ast_node &node);

            /// The text for a place that keeps it, and that releases it later. It is counted for that place.
            emitted_text emit_kept(const ast_node &node);

            /// The same for the value after `<-`.
            emitted_text emit_moved(const ast_node &node);

            /// The same for the value after `return`.
            emitted_text emit_returned(const ast_node &node);

            /// The same as `emit_moved_read` for the value after `return`.
            emitted_text emit_returned_read(const ast_node &node);
    };
} // shade

#endif //SHADE_TEXT_EMITTER_HPP
