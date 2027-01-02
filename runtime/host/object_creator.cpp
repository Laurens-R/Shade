//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "object_creator.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

#include <compiler/backend/execution_error.hpp>
#include <shared/bytecode/constructor_description.hpp>
#include <shared/bytecode/struct_description.hpp>
#include <shared/spelling.hpp>

#include "../error_texts.hpp"
#include "../runtime.hpp"
#include "../runtime_error.hpp"
#include "../text/text_creator.hpp"
#include "type_name.hpp"
#include "value_release.hpp"

namespace shade {
    namespace {
        /// The source has no line for a block that the host creates.
        constexpr block_origin host_origin = 0;

        /// The text for a struct that the host cannot create, because the release build removed something.
        std::string get_removed_text(const std::string_view reason) {
            return std::format("cannot be created: {}. `{}{}` before the struct keeps it", reason, spelling::attributes::attr_indicator, spelling::attributes::preserve);
        }
    }

    void *object_creator::allocate(const uint64_t size) const {
        return reinterpret_cast<void *>(p_owner.p_memory.allocate(size, host_origin));
    }

    void *object_creator::allocate_array(const uint64_t length, const uint64_t element_size) const {
        const auto address = p_owner.p_memory.allocate_array(length, element_size, host_origin);

        if (address == 0) {
            fail_without_memory();
        }

        return reinterpret_cast<void *>(address);
    }

    runtime_string object_creator::create_string(const std::string_view text) const {
        const auto result = text_creator(p_owner.p_memory).create_checked(text, host_origin);

        if (result.address == 0) {
            fail_without_memory();
        }

        return runtime_string(result);
    }

    void object_creator::fail_without_memory() {
        throw runtime_error(std::string(error_texts::get_text(execution_error_kind::no_memory_left)), "", 0);
    }

    void object_creator::fail(const std::string_view text, const struct_description &description) {
        throw std::logic_error(std::format("runtime: the struct `{}` {}.", description.path, text));
    }

    const struct_description &object_creator::get_struct(const std::type_index type) const {
        const auto *const description = p_owner.p_host_types.find_struct(type);

        if (description == nullptr) {
            throw std::logic_error(std::format("runtime: the C++ type `{}` is not registered.", get_type_name(type)));
        }

        return *description;
    }

    int64_t object_creator::get_enum_zero_value(const std::type_index type) const {
        const auto value = p_owner.p_host_types.find_enum_zero_value(type);

        if (!value) {
            throw std::logic_error(std::format("runtime: the C++ type `{}` is not registered.", get_type_name(type)));
        }

        return *value;
    }

    bool object_creator::has_constructors(const struct_description &description) {
        return !description.constructors.empty();
    }

    void object_creator::check_release(const struct_description &description) const {
        if (!value_release::can_release_struct(p_owner, description)) {
            fail(get_removed_text("the program does not contain the function that releases it, because a release build removes what Shade does not use"), description);
        }
    }

    void object_creator::check_element_release(const std::type_index type) const {
        if (const auto *const description = p_owner.p_host_types.find_struct(type)) {
            check_release(*description);
        }
    }

    void object_creator::check_zero_value(const std::type_index type) const {
        const auto &description = get_struct(type);

        if (!description.has_zero_value) {
            fail("has no zero value", description);
        }

        if (!description.zero_value_function) {
            fail(get_removed_text("a release build does not keep this zero value for the host"), description);
        }

        check_release(description);
    }

    void object_creator::write_zero_value(const std::type_index type, void *const address) const {
        const std::array arguments = {reinterpret_cast<uint64_t>(address)};
        call(*get_struct(type).zero_value_function, arguments);
    }

    function_number object_creator::find_constructor(const struct_description &description, const std::vector<host_type_description> &parameters) const {
        const auto &types = p_owner.p_host_types;
        const auto is_same = [&](const std::string &name, const host_type_description &parameter) {
            return types.find_missing_types(parameter).empty() && types.is_released_correctly(parameter) && types.get_name(parameter) == name;
        };

        const constructor_description *result = nullptr;

        for (const auto &constructor : description.constructors) {
            if (!std::ranges::equal(constructor.parameter_types, parameters, is_same)) {
                continue;
            }

            if (result != nullptr) {
                fail(std::format("has more than one constructor with these parameters. They only differ in a `{}` that C++ does not have", spelling::types::keyword_constant), description);
            }

            result = &constructor;
        }

        if (result == nullptr) {
            fail("has no constructor with these parameters", description);
        }

        if (!result->function) {
            fail(get_removed_text("a release build does not keep this constructor for the host"), description);
        }

        return *result->function;
    }

    void object_creator::call(const function_number function, const std::span<const uint64_t> arguments) const {
        p_owner.call(function, arguments, {});
    }
} // shade
