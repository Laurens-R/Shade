//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_CONTEXT_HPP
#define SHADE_PROGRAM_CONTEXT_HPP

namespace shade {
    class definition_numbers;
    class module_variable_states;
    class release_function_emitter;
    class step_function_emitter;
    class zero_values;

    /// What the code of all functions shares.
    struct program_context {
        const definition_numbers &numbers;
        const zero_values &zeros;
        module_variable_states &variable_states;
        step_function_emitter &step_functions;
        release_function_emitter &release_functions;
    };
} // shade

#endif //SHADE_PROGRAM_CONTEXT_HPP
