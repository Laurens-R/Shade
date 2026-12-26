//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_BLOCK_SCOPE_HPP
#define SHADE_BLOCK_SCOPE_HPP

#include <cstddef>

#include "host_type.hpp"

namespace shade {
    struct function_definition;
    struct module_definition;

    /// A block of a function or module-level statement, for as long as this object exists. The variables that are declared in the meantime are not visible after it.
    class block_scope {
        private:
            function_definition *p_function = nullptr;
            module_definition *p_module = nullptr;
            size_t p_first_variable_index = 0;

        public:
            /// Does nothing for the module itself: its variables always exist.
            block_scope(host_type host_environment_type, void *host_environment);
            ~block_scope();

            block_scope(const block_scope &) = delete;
            block_scope &operator=(const block_scope &) = delete;
    };
} // shade

#endif //SHADE_BLOCK_SCOPE_HPP
