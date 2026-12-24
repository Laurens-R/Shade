//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "external_function_emitter.hpp"

#include <algorithm>
#include <utility>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/c_type.hpp>
#include <shared/platform.hpp>

#include "../lang/spelling.hpp"
#include "../meta/attribute_instance.hpp"
#include "../meta/function_definition.hpp"
#include "c_type_translator.hpp"
#include "function_declarations.hpp"
#include "type_translator.hpp"

namespace shade {
    bool external_function_emitter::is_c_function(const function_definition &function) {
        return std::ranges::any_of(function.attributes, [](const attribute_instance &attribute) { return attribute.name == spelling::attributes::external_c; });
    }

    c_signature external_function_emitter::get_c_signature(const function_definition &function) {
        c_signature signature{.has_variable_arguments = function.has_variable_arguments};

        for (const auto &argument : function.arguments) {
            signature.parameters.push_back(c_type_translator::get_type(argument.type));
        }

        if (function.has_return_type) {
            signature.result = c_type_translator::get_type(function.return_type);
        }

        return signature;
    }

    function_signature external_function_emitter::get_signature(const c_signature &c_signature) {
        function_signature signature;

        if (c_signature.has_result_in_memory()) {
            signature.parameters.push_back(bytecode_type::address);
        } else if (c_signature.result) {
            signature.results.push_back(get_register_type(c_signature.result->type));
        }

        for (const auto &parameter : c_signature.parameters) {
            signature.parameters.push_back(get_register_type(parameter.type));
        }

        return signature;
    }

    external_library external_function_emitter::get_library(const attribute_instance &attribute) {
        external_library library;

        for (const auto &argument : attribute.arguments) {
            auto value = argument.value.to_std_string();

            if (argument.name == spelling::attributes::argument_library) {
                library.library = std::move(value);
            } else if (argument.name == spelling::attributes::argument_name) {
                library.name = std::move(value);
            } else if (argument.name == spelling::attributes::argument_platform) {
                library.only_for = find_platform(value);
            }
        }

        return library;
    }

    external_function external_function_emitter::emit(const function_definition &function) {
        external_function result{.declaration = function_declarations::create(function)};

        if (!is_c_function(function)) {
            result.signature = type_translator::get_signature(function);

            return result;
        }

        for (const auto &attribute : function.attributes) {
            if (attribute.name == spelling::attributes::external_c) {
                result.libraries.push_back(get_library(attribute));
            }
        }

        result.kind = external_function_kind::c_library;
        result.c_signature = get_c_signature(function);
        result.signature = get_signature(result.c_signature);

        return result;
    }
} // shade
