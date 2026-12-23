//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "failure_exits.hpp"

#include "../leave_reason.hpp"

namespace shade {
    machine_label failure_exits::add(const machine_code &code, const execution_error &error) {
        return p_failures.emplace_back(code.control.create_label(), error).label;
    }

    void failure_exits::lower(const machine_code &code) const {
        for (const auto &[label, error] : p_failures) {
            const auto reason = code.values.create_register(machine_type::i64);
            const auto detail = code.values.create_register(machine_type::i64);

            code.control.place_label(label);
            code.values.constant(reason, leave_reason::get_reason(error.kind));
            code.values.constant(detail, leave_reason::get_detail(error.position));
            code.functions.leave(reason, detail);
        }
    }
} // shade
