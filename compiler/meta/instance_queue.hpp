//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_INSTANCE_QUEUE_HPP
#define SHADE_INSTANCE_QUEUE_HPP

#include <deque>
#include <vector>

#include "../lexer/language_token.hpp"

#include "source_position.hpp"

namespace shade {
    struct function_definition;
    struct type_definition;

    /// A method of an instance, or an instance of a function, of which the body must be parsed because it is used.
    struct used_function {
        function_definition *function;
        source_position first_use;
    };

    /// The work that still has to be done for the instances of generic structs and functions. See /docs/compiler/parser/struct-instances.md#instances-of-generic-structs.
    struct instance_queue {
        /// The newest instance is always first, so that a type that keeps needing new types reaches the limit as soon as possible.
        std::vector<type_definition *> without_fields;
        std::vector<type_definition *> without_layout;
        std::vector<type_definition *> without_methods;
        /// Only the default values that contain a list are still missing.
        std::vector<type_definition *> without_default_lists;
        std::deque<used_function> used_functions;
        /// The source that the generic structs were parsed from.
        const std::vector<language_token> *tokens = nullptr;
        /// Whether the fields of all generic structs have been parsed, so that those of an instance can be filled in.
        bool are_fields_known = false;
        /// The same for the signatures of all methods.
        bool are_signatures_known = false;
        /// The same for the default values that contain a list. An error in one of them must not be repeated for each instance.
        bool are_default_values_known = false;
        bool is_running = false;
        /// Set after the first error about too many levels. Without it, a type that needs two new types each time would never end.
        bool is_limit_reached = false;
    };
} // shade

#endif //SHADE_INSTANCE_QUEUE_HPP
