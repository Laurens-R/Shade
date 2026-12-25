//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "failure_exits.hpp"

#include <cstdint>
#include <map>

#include "../leave_reason.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/machine_type.hpp"

namespace shade {
    machine_label failure_exits::add(const machine_code &code, const execution_error &error) {
        return p_failures.emplace_back(code.control.create_label(), error).label;
    }

    void failure_exits::lower(const machine_code &code, std::vector<bytecode_position> &positions) const {
        if (p_failures.empty()) {
            return;
        }

        const uint64_t first_number = positions.size();
        const auto number = code.values.create_register(machine_type::i64);
        std::map<execution_error_kind, machine_label> exits;

        for (const auto &[label, error] : p_failures) {
            auto exit = exits.find(error.kind);

            if (exit == exits.end()) {
                exit = exits.emplace(error.kind, code.control.create_label()).first;
            }

            //the number in the function is small enough for one instruction, also on ARM64
            code.control.place_label(label);
            code.values.constant(number, positions.size() - first_number);
            code.control.jump(exit->second);
            positions.push_back(error.position);
        }

        for (const auto &[kind, label] : exits) {
            const auto reason = code.values.create_register(machine_type::i64);
            const auto detail = code.values.create_register(machine_type::i64);

            code.control.place_label(label);
            code.values.constant(reason, leave_reason::get_reason(kind));
            code.values.constant(detail, first_number);
            code.integers.add(detail, detail, number);
            code.functions.leave(reason, detail);
        }
    }

    void failure_exits::lower_at_caller(const machine_code &code) const {
        std::map<execution_error_kind, std::vector<machine_label>> labels;

        for (const auto &[label, error] : p_failures) {
            labels[error.kind].push_back(label);
        }

        for (const auto &[kind, kind_labels] : labels) {
            const auto reason = code.values.create_register(machine_type::i64);
            const auto detail = code.values.create_register(machine_type::i64);

            for (const auto label : kind_labels) {
                code.control.place_label(label);
            }

            code.values.constant(reason, leave_reason::get_reason_at_caller(kind));
            code.functions.return_address(detail);
            code.functions.leave(reason, detail);
        }
    }
} // shade
