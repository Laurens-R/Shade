//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_NEW_OBJECT_EMITTER_HPP
#define SHADE_NEW_OBJECT_EMITTER_HPP

#include <functional>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../meta/source_position.hpp"
#include "../calls/argument_handler.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits `new`: an object with its own memory. See /docs/compiler/code-generation/objects-and-ownership.md#creating-objects.
    class new_object_emitter {
        private:
            function_context &p_context;

            /// Runs when everything that the new object needs has been calculated, and there is no memory for it yet. Can be empty.
            std::function<void()> p_emit_before;

            /// The place of the assignment operator, if there is one. An error for the temporary place of a list belongs to it.
            std::optional<source_position> p_assignment;

            /// Asks for memory, and puts the value in it. The flag becomes `true` if there is no memory.
            register_number emit_object(const ast_node &node, const type_expression &type, const std::function<void(register_number)> &emit_value, std::optional<slot_number> flag = std::nullopt);

            /// Without memory, there is no constructor that takes over the argument. The statement then releases it.
            void keep_argument(const emitted_argument &argument, slot_number flag);
            register_number emit_constructor(const ast_node &node, const ast_node &call);
            register_number emit_list(const ast_node &node, const ast_node &list);

            /// For a list of an alias that is stored in a register, and for a conversion to an alias. See /docs/language/types/aliases.md.
            register_number emit_alias(const ast_node &node, const ast_node &value);
            register_number emit_zero_value(const ast_node &node, const ast_node &value);

        public:
            /// The code of `emit_before` runs between the arguments and the request for memory, such as the release of the object that this one replaces.
            explicit new_object_emitter(function_context &context, std::function<void()> emit_before = {}, const std::optional<source_position> &assignment = std::nullopt);

            /// The address of the new object, or null if there is no memory left. The code around it must give the object an owner.
            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_NEW_OBJECT_EMITTER_HPP
