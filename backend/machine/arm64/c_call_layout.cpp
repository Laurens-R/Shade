//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_call_layout.hpp"

#include <cstddef>

#include "c_struct_passing.hpp"

namespace shade {
    namespace {
        constexpr uint32_t register_count = 8;
        constexpr uint32_t register_size = 8;

        constexpr uint32_t align_up(const uint32_t offset, const uint32_t alignment) {
            return (offset + alignment - 1) / alignment * alignment;
        }

        c_argument_place create_place(const c_call_parameter &parameter) {
            if (!parameter.structure) {
                return {.part_type = parameter.type};
            }

            const auto passing = c_struct_passing::create(*parameter.structure);

            return {.part_type = passing.part_type, .part_count = passing.part_count, .is_in_struct = !passing.is_address};
        }
    }

    c_call_layout c_call_layout::create(const c_call_signature &signature) {
        c_call_layout layout;
        uint32_t integer_count = 0;
        uint32_t float_count = 0;

        for (size_t index = 0; index < signature.parameters.size(); index++) {
            auto place = create_place(signature.parameters[index]);
            const bool is_variable = signature.first_variable_argument && index >= *signature.first_variable_argument;
            uint32_t &used_count = is_floating_point(place.part_type) ? float_count : integer_count;

            if (place.part_count > 0 && (is_variable || used_count + place.part_count > register_count)) {
                const uint32_t part_size = get_bit_count(place.part_type) / 8;
                const uint32_t alignment = is_variable ? register_size : part_size;
                place.stack_offset = align_up(layout.stack_size, alignment);
                layout.stack_size = align_up(*place.stack_offset + place.part_count * part_size, alignment);

                //a later argument may not use the registers that were too few for this one
                if (!is_variable) {
                    used_count = register_count;
                }
            } else {
                place.first_register = used_count;
                used_count += place.part_count;
            }

            layout.places.push_back(place);
        }

        layout.stack_size = align_up(layout.stack_size, register_size);

        return layout;
    }
} // shade
