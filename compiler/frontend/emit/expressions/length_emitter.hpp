//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LENGTH_EMITTER_HPP
#define SHADE_LENGTH_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `lengthof`.
    class length_emitter {
        private:
            function_context &p_context;

        public:
            explicit length_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_LENGTH_EMITTER_HPP
