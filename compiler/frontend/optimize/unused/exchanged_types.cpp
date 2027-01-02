//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "exchanged_types.hpp"

#include <shared/bytecode/callable_function.hpp>
#include <shared/bytecode/declared_type.hpp>
#include <shared/bytecode/struct_description.hpp>

namespace shade {
    exchanged_types::exchanged_types(const bytecode_program &program, needed_parts &parts) : p_program(program), p_parts(parts) {
        for (size_t index = 0; index < program.structs.size(); ++index) {
            const auto &type = program.structs[index];
            p_structs.emplace(type.path, index);

            for (const auto &constructor : type.constructors) {
                if (constructor.function) {
                    p_constructors.emplace(*constructor.function, struct_constructor{.struct_index = index, .description = &constructor});
                }
            }
        }

        for (size_t index = 0; index < program.function_types.size(); ++index) {
            p_function_types.emplace(program.function_types[index].name, index);
        }

        for (const auto &callable : program.callable_functions) {
            p_callable_functions.emplace(callable.function, &callable.declaration);
        }
    }

    void exchanged_types::add_type(const std::string_view type) {
        const auto name = declared_type::get_innermost_name(type);

        if (const auto result = p_structs.find(name); result != p_structs.end()) {
            p_parts.add_struct(result->second);
        } else if (const auto function_type = p_function_types.find(name); function_type != p_function_types.end()) {
            p_parts.add_function_type(function_type->second);
        }
    }

    void exchanged_types::add_parameters(const constructor_description &constructor) {
        for (const auto &type : constructor.parameter_types) {
            add_type(type);
        }
    }

    void exchanged_types::add_declaration(const function_declaration &declaration) {
        for (const auto &type : declaration.parameter_types) {
            add_type(type);
        }

        add_type(declaration.return_type);
    }

    void exchanged_types::visit_function(const function_number function) {
        if (const auto callable = p_callable_functions.find(function); callable != p_callable_functions.end()) {
            add_declaration(*callable->second);
        }

        //if the struct is only found later, `visit_struct` does this
        if (const auto constructor = p_constructors.find(function); constructor != p_constructors.end() && p_parts.has_struct(constructor->second.struct_index)) {
            add_parameters(*constructor->second.description);
        }
    }

    void exchanged_types::visit_struct(const size_t index) {
        const auto &type = p_program.structs[index];

        if (type.step_count > 0) {
            p_parts.add_kept_function(type.step_function);
            p_parts.add_kept_function(p_program.release_object_function);
            p_parts.add_kept_function(p_program.release_value_function);
        }

        for (const auto &field : type.fields) {
            add_type(field.type);
        }

        for (const auto &constructor : type.constructors) {
            if (constructor.function && p_parts.has_function(*constructor.function)) {
                add_parameters(constructor);
            }
        }
    }

    void exchanged_types::visit_function_type(const size_t index) {
        const auto &type = p_program.function_types[index];
        p_parts.add_kept_function(type.function);
        p_parts.add_kept_function(p_program.release_object_function);
        p_parts.add_kept_function(p_program.release_function_value_function);
        p_parts.add_kept_function(p_program.release_host_value_function);

        if (const auto types = declared_type::split_function(type.name)) {
            add_declaration(*types);
        }
    }
} // shade
