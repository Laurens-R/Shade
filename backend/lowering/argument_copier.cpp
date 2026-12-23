//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "argument_copier.hpp"

#include <algorithm>
#include <cstddef>

namespace shade {
    namespace {
        struct register_copy {
            machine_register target;
            machine_register source;
        };
    }

    void argument_copier::copy(const machine_code &code, const std::vector<machine_register> &parameters, const std::vector<machine_register> &arguments) {
        std::vector<register_copy> copies;

        for (size_t index = 0; index < parameters.size(); index++) {
            if (parameters[index] != arguments[index]) {
                copies.push_back({.target = parameters[index], .source = arguments[index]});
            }
        }

        while (!copies.empty()) {
            const auto next = std::ranges::find_if(copies, [&copies](const register_copy &candidate) {
                return std::ranges::none_of(copies, [&candidate](const register_copy &other) {
                    return other.source == candidate.target;
                });
            });

            if (next != copies.end()) {
                code.values.copy(next->target, next->source);
                copies.erase(next);
                continue;
            }

            //every target is still needed, so the copies form a circle that has to be opened
            const auto needed = copies.front().target;
            const auto saved = code.values.create_register(needed.type);
            code.values.copy(saved, needed);

            for (auto &[target, source] : copies) {
                if (source == needed) {
                    source = saved;
                }
            }
        }
    }
} // shade
