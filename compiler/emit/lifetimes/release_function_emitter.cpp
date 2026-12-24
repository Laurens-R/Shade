//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "release_function_emitter.hpp"

#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "step_function_emitter.hpp"

namespace shade {
    release_function_emitter::release_function_emitter(bytecode_program &program) : p_program(program) {
    }

    function_number release_function_emitter::add_function(const std::string &name) {
        return function_builder::add_function(p_program, name, {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}, .results = {}});
    }

    signature_number release_function_emitter::get_step_signature() {
        if (!p_step_signature) {
            p_step_signature = create_number<signature_number>(p_program.signatures.size());
            p_program.signatures.push_back(step_function_emitter::get_signature());
        }

        return *p_step_signature;
    }

    void release_function_emitter::emit_loop(function_builder &builder, const register_number stop) {
        const auto condition = builder.add_block();
        const auto body = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.jump(condition);

        builder.set_block(condition);
        const auto step = builder.calls.call_runtime(runtime_function::take_step, {stop}).front();
        const auto has_step = builder.comparisons.not_equal(step, builder.constants.address(0));
        builder.block_ends.branch(has_step, {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

        //everything is read before the call, because the step can start another loop
        builder.set_block(body);
        const auto value = builder.memory.load(bytecode_type::address, step, offsetof(release_step, value));
        const auto step_function = builder.memory.load(bytecode_type::address, step, offsetof(release_step, step_function));
        const auto number = builder.memory.load(bytecode_type::i64, step, offsetof(release_step, step));
        builder.calls.call_address(step_function, get_step_signature(), {value, number});
        builder.block_ends.jump(condition);
        builder.set_block(end);
    }

    function_number release_function_emitter::get_object_function() {
        if (p_program.release_object_function) {
            return *p_program.release_object_function;
        }

        p_program.release_object_function = add_function("release an object");
        function_builder builder(p_program, *p_program.release_object_function);
        const auto stop = builder.calls.call_runtime(runtime_function::get_first_released, {}).front();
        builder.calls.call_runtime(runtime_function::add_released, {builder.get_parameter(block_number{0}, 0), builder.get_parameter(block_number{0}, 1), builder.get_parameter(block_number{0}, 2)});
        emit_loop(builder, stop);
        builder.block_ends.return_values();

        return *p_program.release_object_function;
    }

    function_number release_function_emitter::get_value_function() {
        if (p_program.release_value_function) {
            return *p_program.release_value_function;
        }

        p_program.release_value_function = add_function("release a value");
        function_builder builder(p_program, *p_program.release_value_function);
        const auto address = builder.get_parameter(block_number{0}, 0);
        const auto step_function = builder.get_parameter(block_number{0}, 1);
        const auto stop = builder.calls.call_runtime(runtime_function::get_first_released, {}).front();
        const auto condition = builder.add_block({bytecode_type::i64});
        const auto body = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.jump(condition, {builder.get_parameter(block_number{0}, 2)});

        builder.set_block(condition);
        const auto step = builder.get_parameter(condition, 0);
        const auto has_step = builder.comparisons.not_equal(step, builder.constants.integer(bytecode_type::i64, 0));
        builder.block_ends.branch(has_step, {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(body);
        builder.calls.call_address(step_function, get_step_signature(), {address, step});
        emit_loop(builder, stop);
        builder.block_ends.jump(condition, {builder.integers.subtract(step, builder.constants.integer(bytecode_type::i64, 1))});

        builder.set_block(end);
        builder.block_ends.return_values();

        return *p_program.release_value_function;
    }
} // shade
