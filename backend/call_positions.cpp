//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "call_positions.hpp"

#include <algorithm>

namespace shade {
    void call_positions::add(const machine_label label, const bytecode_position &position) {
        p_labelled_calls.push_back({.label = label, .position = position});
    }

    void call_positions::place(const machine_code &code) {
        p_placed_calls.reserve(p_labelled_calls.size());

        for (const auto &[label, position] : p_labelled_calls) {
            p_placed_calls.push_back({.address = code.get_address(label), .position = position});
        }

        std::ranges::sort(p_placed_calls, {}, &placed_call::address);
        p_labelled_calls = {};
    }

    bytecode_position call_positions::find(const uint64_t return_address) const {
        //there can be instructions between the call and its label, so the address does not have to be equal
        const auto call = std::ranges::lower_bound(p_placed_calls, return_address, {}, &placed_call::address);

        return call == p_placed_calls.end() ? bytecode_position{} : call->position;
    }
} // shade
