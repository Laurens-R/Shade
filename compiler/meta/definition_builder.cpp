//
// Created by Laurens Ruijtenberg on 21/12/2026.
//

#include "definition_builder.hpp"

#include <format>
#include <string_view>

#include "../compiler_exception.hpp"
#include "../lang/path_utils.hpp"
#include "../lang/spelling.hpp"

#include "layout_state.hpp"

namespace shade {
    namespace {
        std::string_view get_kind_name(const generated_kind kind) {
            switch (kind) {
                case generated_kind::lambda:
                    return "lambda";
            }

            throw compiler_exception("get_kind_name: unknown kind of generated definition.");
        }

        /// A name that cannot be written in the source. Every instance parses the same position again, so the surrounding function is part of it.
        cstring create_path(const generated_origin &origin, const module_definition &module) {
            const auto *const function = origin.surrounding_function;
            const auto surroundings = function == nullptr ? "" : std::format(" of {}", function->full_path.to_c_string());
            const cstring name(std::format("<{} {}:{}{}>", get_kind_name(origin.kind), origin.position.line, origin.position.column, surroundings));

            return path_utils::remove_global_prefix(module.full_path + spelling::modules::module_separator + name);
        }

        void set_signature(function_definition &function, const std::vector<function_argument> &arguments, const type_expression &return_type) {
            function.arguments = arguments;
            function.return_type = return_type;
            function.has_return_type = !return_type.is_void();
        }

        void check_is_generated(const type_definition &type) {
            if (!type.generated_from) {
                throw compiler_exception("definition_builder: a struct in the source cannot be changed.");
            }
        }

        void check_is_incomplete(const type_definition &type) {
            check_is_generated(type);

            if (type.are_fields_known) {
                throw compiler_exception("definition_builder: the generated struct is already complete.");
            }
        }
    }

    definition_builder::definition_builder(program_structure &program)
        : p_program_structure(program) {}

    type_definition &definition_builder::create_struct(const generated_origin &origin, const module_definition &module) {
        auto type = type_definition::create(create_path(origin, module));
        type.generated_from = origin;

        auto *const added_type = p_program_structure.add_type_definition(type);

        if (added_type == nullptr) {
            throw compiler_exception("create_struct: the module does not exist.");
        }

        return *added_type;
    }

    function_definition &definition_builder::create_function(const generated_origin &origin, const module_definition &module, const std::vector<function_argument> &arguments, const type_expression &return_type) {
        auto function = function_definition::create(create_path(origin, module), false);

        //functions can share a path, so the program structure does not report this
        if (p_program_structure.contains_function_definition(function.full_path)) {
            throw compiler_exception("create_function: the generated function already exists.");
        }

        function.generated_from = origin;
        set_signature(function, arguments, return_type);

        auto *const added_function = p_program_structure.add_function_to_module(module.full_path, function);

        if (added_function == nullptr) {
            throw compiler_exception("create_function: the module does not exist.");
        }

        return *added_function;
    }

    function_definition &definition_builder::add_method(type_definition &type, const cstring &name, const std::vector<function_argument> &arguments, const type_expression &return_type) {
        check_is_generated(type);

        auto method = function_definition::create(type.full_path + spelling::modules::module_separator + name, true);
        set_signature(method, arguments, return_type);

        auto *const added_method = p_program_structure.add_function_to_type(type.full_path, method);

        if (added_method == nullptr) {
            throw compiler_exception("add_method: the struct is not registered.");
        }

        added_method->this_type = added_method->create_this_type();

        return *added_method;
    }

    variable_definition &definition_builder::add_field(type_definition &type, const cstring &name, const type_expression &field_type) {
        check_is_incomplete(type);

        if (type.find_field(name) != nullptr) {
            throw compiler_exception("add_field: the generated struct already has a field with this name.");
        }

        type.add_field(name, field_type);

        return type.fields.back();
    }

    void definition_builder::complete(type_definition &type) {
        check_is_incomplete(type);
        type.are_fields_known = true;

        if (type.is_template()) {
            return;
        }

        type.calculate_offsets();
        type.layout = layout_state::known;
    }
} // shade
