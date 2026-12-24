//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "loop_exit_emitter.hpp"

#include "../../compiler_exception.hpp"
#include "../function_context.hpp"
#include "../loop_blocks.hpp"

namespace shade {
    loop_exit_emitter::loop_exit_emitter(function_context &context) : p_context(context) {
    }

    loop_blocks &loop_exit_emitter::get_loop() {
        if (p_context.loops.empty()) {
            throw compiler_exception("loop_exit_emitter: there is no loop around this statement.");
        }

        return p_context.loops.back();
    }

    void loop_exit_emitter::emit_break() {
        auto &loop = get_loop();

        if (!loop.end) {
            loop.end = p_context.builder.add_block();
        }

        p_context.scopes.release_down_to(loop.scope_count);
        p_context.builder.block_ends.jump(*loop.end);
    }

    void loop_exit_emitter::emit_continue() {
        const auto &loop = get_loop();
        p_context.scopes.release_down_to(loop.scope_count);
        p_context.builder.block_ends.jump(loop.next_pass);
    }
} // shade
