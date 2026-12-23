//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ARGUMENT_EMITTER_HPP
#define SHADE_ARGUMENT_EMITTER_HPP

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct function_definition;

    /// Emits the arguments of a call, and the default values of those that are left out.
    class argument_emitter {
        private:
            function_context &p_context;

        public:
            explicit argument_emitter(function_context &context);

            std::vector<register_number> emit(const ast_node &call, const function_definition &function);
    };
} // shade

#endif //SHADE_ARGUMENT_EMITTER_HPP
