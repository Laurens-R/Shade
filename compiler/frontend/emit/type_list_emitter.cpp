//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "type_list_emitter.hpp"

#include <cstdint>
#include <utility>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/enum_description.hpp>
#include <shared/bytecode/struct_description.hpp>

#include "../meta/program_structure.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_definition.hpp"
#include "../meta/type_expression.hpp"
#include "../meta/variable_definition.hpp"
#include "function_declarations.hpp"
#include "preserved_definitions.hpp"

namespace shade {
    void type_list_emitter::add_struct(const type_definition &type, const preserved_definitions &preserved, bytecode_program &program) {
        struct_description description{.path = type.full_path.to_std_string(), .size = type.get_size(), .alignment = type.get_alignment(), .is_preserved = preserved.contains(type)};

        for (const auto &field : type.fields) {
            description.fields.push_back({.name = field.name.to_std_string(), .type = function_declarations::get_type_name(field.type_declaration, false), .offset = field.offset});
        }

        program.structs.push_back(std::move(description));
    }

    void type_list_emitter::add_enum(const type_definition &type, bytecode_program &program) {
        program.enums.push_back({.path = type.full_path.to_std_string(), .integer_type = type_definition::get_for_primitive_type(type.enum_type).name.to_std_string(), .zero_value = static_cast<int64_t>(type.enum_entries.front().value)});
    }

    bool type_list_emitter::is_hidden(const type_definition &type) {
        return type.is_template() || type.generated_from.has_value();
    }

    std::vector<type_definition *> type_list_emitter::get_structs(program_structure &structure) {
        std::vector<type_definition *> structs;

        for (auto *const type : structure.get_types()) {
            //the host cannot use a struct with a SIMD value
            if (type->is_struct && !is_hidden(*type) && !type_checker::contains_simd({.type = type})) {
                structs.push_back(type);
            }
        }

        return structs;
    }

    void type_list_emitter::emit(program_structure &structure, const preserved_definitions &preserved, bytecode_program &program) {
        for (const auto *const type : get_structs(structure)) {
            add_struct(*type, preserved, program);
        }

        for (const auto *const type : structure.get_types()) {
            if (type->is_enum && !is_hidden(*type)) {
                add_enum(*type, program);
            }
        }
    }
} // shade
