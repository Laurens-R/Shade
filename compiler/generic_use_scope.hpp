//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_GENERIC_USE_SCOPE_HPP
#define SHADE_GENERIC_USE_SCOPE_HPP

#include <optional>

#include "meta/function_definition.hpp"
#include "meta/type_definition.hpp"

#include "compile_context.hpp"

namespace shade {
    /// Reports all errors at the place of use, for as long as this object exists.
    class generic_use_scope {
        private:
            compile_context &p_context;
            std::optional<generic_use> p_previous_use;

        public:
            generic_use_scope(compile_context &context, const std::optional<generic_use> &use)
                : p_context(context), p_previous_use(context.get_generic_use()) {
                p_context.set_generic_use(use);
            }

            ~generic_use_scope() {
                p_context.set_generic_use(p_previous_use);
            }

            generic_use_scope(const generic_use_scope &) = delete;
            generic_use_scope &operator=(const generic_use_scope &) = delete;

            /// The use for the contents of a type. Empty if it is not an instance, because its errors are then reported where they are.
            static std::optional<generic_use> create_use(type_definition &type) {
                if (type.generic_type == nullptr) {
                    return std::nullopt;
                }

                return generic_use{.position = type.origin.first_use, .name = type.full_path, .instance = &type.origin, .definition = &type};
            }

            /// The use for the body of a function. A function that was generated for an instance, such as a lambda, is reported where that instance is used. Empty outside an instance.
            static std::optional<generic_use> create_use(function_definition &function) {
                const auto &source_function = function.get_source_function();

                if (source_function.generic_function == nullptr) {
                    return std::nullopt;
                }

                const auto &origin = source_function.generic_arguments.empty() ? source_function.related_type->origin : source_function.origin;

                return generic_use{.position = source_function.first_use, .name = source_function.full_path, .instance = &origin, .definition = &function};
            }
    };
} // shade

#endif //SHADE_GENERIC_USE_SCOPE_HPP
