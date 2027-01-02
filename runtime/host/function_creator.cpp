//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "function_creator.hpp"

#include <algorithm>
#include <format>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>

#include <shared/bytecode/function_type_description.hpp>
#include <shared/spelling.hpp>

#include "../runtime.hpp"
#include "object_creator.hpp"
#include "type_name.hpp"

namespace shade {
    function_creator::function_creator(runtime &owner) : p_owner(owner) {
    }

    std::optional<uint64_t> function_creator::find_call_address(const std::type_index type) const {
        const auto result = p_owner.p_host_value_functions.find(type);

        return result == p_owner.p_host_value_functions.end() ? std::nullopt : std::optional(result->second);
    }

    uint64_t function_creator::add_call_address(const std::type_index type, const host_type_description &description) const {
        const auto &types = p_owner.p_host_types;

        if (const auto missing = types.find_missing_types(description); !missing.empty()) {
            throw std::logic_error(std::format("runtime: the C++ type `{}` is not registered.", get_type_name(missing.front())));
        }

        const auto name = types.get_function_type_name(description);

        if (!types.is_released_correctly(description)) {
            throw std::logic_error(std::format("runtime: a type in `{}` must be a `shade::value` if it must be released, and only then.", name));
        }

        const auto result = std::ranges::find(p_owner.p_function_types, name, &function_type_description::name);

        if (result == p_owner.p_function_types.end()) {
            const auto reason = p_owner.p_is_debug_build ? "" : std::format(" A release build only keeps a type that the program exchanges with the host. `{}{}` before a function with this type as a parameter or result keeps it, if the host can find the function.", spelling::attributes::attr_indicator, spelling::attributes::preserve);
            throw std::logic_error(std::format("runtime: the program has no type `{}` that the host can use.{}", name, reason));
        }

        return p_owner.p_host_value_functions.emplace(type, p_owner.p_program->get_address(result->function)).first->second;
    }

    host_function_object *function_creator::allocate(const size_t callable_size) const {
        return new (object_creator(p_owner).allocate_array(1, sizeof(host_function_object) + callable_size)) host_function_object();
    }

    void function_creator::free(host_function_object *const object) const noexcept {
        p_owner.p_memory.free_block(reinterpret_cast<uint64_t>(object));
    }

    void function_creator::add(host_function_object *const object, const host_function_object::call_function call, const host_function_object::destroy_function destroy) const {
        object->release_address = p_owner.p_program->get_address(*p_owner.p_release_host_value_function);
        object->call = call;
        object->destroy = destroy;
        p_owner.p_host_objects.add(*object);
    }
} // shade
