//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "bytecode_optimizer.hpp"

#include <format>
#include <string_view>

#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/limits.hpp>

#include "../compiler_exception.hpp"
#include "branches/block_joiner.hpp"
#include "branches/jump_shortener.hpp"
#include "branches/known_branch_remover.hpp"
#include "branches/select_maker.hpp"
#include "branches/unreachable_block_remover.hpp"
#include "function_rewriter.hpp"
#include "loops/calculation_mover.hpp"
#include "loops/counted_check_remover.hpp"
#include "loops/counted_loops.hpp"
#include "loops/loop_check_mover.hpp"
#include "loops/loop_structure.hpp"
#include "loops/loop_swapper.hpp"
#include "loops/loop_unroller.hpp"
#include "loops/round_joiner.hpp"
#include "repeated/repetition_remover.hpp"
#include "texts/text_count_remover.hpp"
#include "unused/overwritten_store_remover.hpp"
#include "unused/unused_code_remover.hpp"
#include "unused/unused_data_remover.hpp"
#include "unused/unused_function_remover.hpp"
#include "unused/unused_slot_remover.hpp"
#include "unused/unused_variable_remover.hpp"
#include "values/value_simplifier.hpp"
#include "variables/copy_divider.hpp"
#include "variables/slot_remover.hpp"

namespace shade {
    namespace {
        /// Only in a debug build of the compiler: checks the function as it would be if this were the last pass.
        void check_pass([[maybe_unused]] const bytecode_program &program, [[maybe_unused]] const bytecode_function &function, [[maybe_unused]] const std::string_view name) {
#ifdef BUILD_DEBUG
            auto copy = function;
            function_rewriter::renumber(copy);

            if (const auto error = bytecode_verifier::find_error(program, copy)) {
                throw compiler_exception(std::format("bytecode_optimizer: the pass `{}` made a mistake in the function `{}`. {}", name, function.name, *error));
            }
#endif
        }
    }

    bytecode_optimizer::bytecode_optimizer(bytecode_program &program) : p_program(program), p_program_size(bytecode_size::get_size(program)), p_call_order(program), p_call_replacer(program, p_call_order) {
    }

    void bytecode_optimizer::update_size(const bytecode_function &function) {
        const size_t size = bytecode_size::get_size(function);
        p_program_size = p_program_size - p_function_size + size;
        p_function_size = size;
    }

    code_room bytecode_optimizer::get_room() const {
        return {.function = limits::maximum_function_size - p_function_size, .program = limits::maximum_program_size - p_program_size};
    }

    void bytecode_optimizer::optimize_function(const function_number number) {
        auto &function = p_program.functions[get_index(number)];
        p_function_size = bytecode_size::get_size(function);

        p_call_replacer.run(number, get_room());
        check_pass(p_program, function, "call_replacer");
        update_size(function);
        optimize_values(function);
        repetition_remover::run(function);
        check_pass(p_program, function, "repetition_remover");
        optimize_loops(function);
        text_count_remover::run(p_program, function);
        check_pass(p_program, function, "text_count_remover");
        remove_unused_code(function);
        update_size(function);
    }

    void bytecode_optimizer::optimize_values(bytecode_function &function) {
        copy_divider::run(function, get_room().get_smallest());
        check_pass(p_program, function, "copy_divider");
        update_size(function);
        slot_remover::run(p_program, function, get_room().get_smallest());
        check_pass(p_program, function, "slot_remover");
        update_size(function);
        value_simplifier::run(p_program, function, get_room().get_smallest());
        check_pass(p_program, function, "value_simplifier");
        update_size(function);
        known_branch_remover::run(function);
        check_pass(p_program, function, "known_branch_remover");
        jump_shortener::run(function, get_room().get_smallest());
        check_pass(p_program, function, "jump_shortener");
        update_size(function);
        select_maker::run(function, get_room().get_smallest());
        check_pass(p_program, function, "select_maker");
        unreachable_block_remover::run(function);
        check_pass(p_program, function, "unreachable_block_remover");
        block_joiner::run(function);
        check_pass(p_program, function, "block_joiner");
    }

    void bytecode_optimizer::optimize_loops(bytecode_function &function) {
        if (!loop_structure::can_have_loops(function)) {
            return;
        }

        update_size(function);
        loop_structure loops(function, get_room().get_smallest());
        check_pass(p_program, function, "loop_structure");
        counted_loops counted(function, loops);

        counted_check_remover::run(function, loops, counted);
        check_pass(p_program, function, "counted_check_remover");
        loop_check_mover::run(function, loops, counted);
        check_pass(p_program, function, "loop_check_mover");

        //each pair of loops is swapped at most once, because that makes the steps of the inner one smaller
        while (loop_swapper::run(function, loops, counted)) {
            check_pass(p_program, function, "loop_swapper");
            loops = loop_structure(function, 0);
            counted = counted_loops(function, loops);
        }

        calculation_mover::run(function, loops);
        check_pass(p_program, function, "calculation_mover");
        update_size(function);

        if (loop_unroller::run(function, loops, counted, get_room().get_smallest())) {
            check_pass(p_program, function, "loop_unroller");
            update_size(function);
            //the indexes must be constants before an array can be divided
            value_simplifier::run(p_program, function, get_room().get_smallest());
            check_pass(p_program, function, "value_simplifier");
            update_size(function);
            optimize_values(function);
        }
    }

    void bytecode_optimizer::join_rounds(bytecode_function &function) {
        if (!loop_structure::can_have_loops(function)) {
            return;
        }

        p_function_size = bytecode_size::get_size(function);
        loop_structure loops(function, get_room().get_smallest());
        check_pass(p_program, function, "loop_structure");
        update_size(function);
        const counted_loops counted(function, loops);

        if (round_joiner::run(function, loops, counted, get_room().get_smallest())) {
            check_pass(p_program, function, "round_joiner");
            //each round has a comparison without a use, and a jump to the next block
            block_joiner::run(function);
            check_pass(p_program, function, "block_joiner");
            unused_code_remover::run(function);
            check_pass(p_program, function, "unused_code_remover");
        }

        function_rewriter::renumber(function);
        update_size(function);
    }

    void bytecode_optimizer::remove_unused_code(bytecode_function &function) const {
        overwritten_store_remover::run(function);
        check_pass(p_program, function, "overwritten_store_remover");
        unused_slot_remover::run(function);
        check_pass(p_program, function, "unused_slot_remover");
        unused_code_remover::run(function);
        check_pass(p_program, function, "unused_code_remover");

        function_rewriter::renumber(function);
    }

    void bytecode_optimizer::remove_unused_variables() const {
        for (size_t round = 0; round < limits::maximum_unused_removal_rounds; ++round) {
            const auto changed_functions = unused_variable_remover::run(p_program);

            if (changed_functions.empty()) {
                return;
            }

            for (const auto number : changed_functions) {
                auto &function = p_program.functions[get_index(number)];
                check_pass(p_program, function, "unused_variable_remover");
                remove_unused_code(function);
            }

            unused_function_remover::run(p_program);
        }
    }

    std::vector<remaining_macro_call> bytecode_optimizer::optimize(bytecode_program &program) {
        //the order and the number of the calls must be those of the functions that are left
        unused_function_remover::run(program);
        bytecode_optimizer optimizer(program);

        for (const auto function : optimizer.p_call_order.get_functions()) {
            optimizer.optimize_function(function);
        }

        unused_function_remover::run(program);
        optimizer.remove_unused_variables();
        unused_data_remover::run(program);
        //the other passes made the functions smaller, and removed some of them
        optimizer.p_program_size = bytecode_size::get_size(program);

        for (auto &function : program.functions) {
            optimizer.join_rounds(function);
        }

        return optimizer.p_call_replacer.get_remaining_macro_calls();
    }
} // shade
