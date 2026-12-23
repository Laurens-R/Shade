//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "place_emitter.hpp"

#include <format>
#include <utility>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "function_context.hpp"
#include "places/variable_emitter.hpp"

namespace shade {
    place_emitter::place_emitter(function_context &context) : p_context(context) {
    }

    emitted_place place_emitter::emit(const ast_node &node) {
        switch (node.type) {
            case ast_node_types::variable_reference: return variable_emitter(p_context).emit(node);
            default: throw compiler_exception(std::format("place_emitter: a place of kind {} is not supported yet.", std::to_underlying(node.type)));
        }
    }
} // shade
