//
// Created by Laurens Ruijtenberg on 19/09/2026.
//

#ifndef SHADE_PARENT_TYPE_HPP
#define SHADE_PARENT_TYPE_HPP

namespace shade {
    enum class host_type {
        module,
        /// The body of a module-level statement, or the header of a `for` there. A new variable only exists in that block.
        module_block,
        type,
        function
    };

    /// The host for the code in a block that belongs to a statement of the given host.
    constexpr host_type get_block_host(const host_type host_environment_type) {
        return host_environment_type == host_type::module ? host_type::module_block : host_environment_type;
    }
} // shade

#endif //SHADE_PARENT_TYPE_HPP
