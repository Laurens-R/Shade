//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PLACE_EMITTER_HPP
#define SHADE_PLACE_EMITTER_HPP

#include "emitted_place.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Chooses the class for a variable, field or element: something with an address.
    class place_emitter {
        private:
            function_context &p_context;

        public:
            explicit place_emitter(function_context &context);

            emitted_place emit(const ast_node &node);
    };
} // shade

#endif //SHADE_PLACE_EMITTER_HPP
