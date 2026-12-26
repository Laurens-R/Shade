//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "attribute_target.hpp"

#include <array>
#include <cstddef>

namespace shade {
    struct target_texts {
        attribute_target target;
        std::string_view subject;
        std::string_view description;
    };

    static constexpr std::array all_target_texts = {
        target_texts{.target = attribute_target::function, .subject = "A function", .description = "a function in a module"},
        target_texts{.target = attribute_target::method, .subject = "A method", .description = "a method"},
        target_texts{.target = attribute_target::constructor, .subject = "A constructor", .description = "a constructor"},
        target_texts{.target = attribute_target::destructor, .subject = "A destructor", .description = "a destructor"},
        target_texts{.target = attribute_target::struct_type, .subject = "A struct", .description = "a struct"},
        target_texts{.target = attribute_target::enum_type, .subject = "An enum", .description = "an enum"},
        target_texts{.target = attribute_target::field, .subject = "A field", .description = "a field"},
        target_texts{.target = attribute_target::module_variable, .subject = "A variable", .description = "a variable of a module"},
        target_texts{.target = attribute_target::module, .subject = "A module", .description = "a module"}
    };

    static consteval bool are_in_order_of_enum() {
        for (size_t index = 0; index < all_target_texts.size(); ++index) {
            if (static_cast<size_t>(all_target_texts[index].target) != index) {
                return false;
            }
        }

        return all_target_texts.back().target == attribute_target::module;
    }

    static_assert(are_in_order_of_enum(), "The texts must be in the order of the enum.");

    std::string_view get_subject(const attribute_target target) {
        return all_target_texts[static_cast<size_t>(target)].subject;
    }

    std::string describe_targets(const std::span<const attribute_target> targets) {
        std::string result;

        for (size_t index = 0; index < targets.size(); ++index) {
            if (index > 0) {
                result += index + 1 == targets.size() ? " or " : ", ";
            }

            result += all_target_texts[static_cast<size_t>(targets[index])].description;
        }

        return result;
    }
} // shade
