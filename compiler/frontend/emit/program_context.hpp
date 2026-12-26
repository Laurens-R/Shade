//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_CONTEXT_HPP
#define SHADE_PROGRAM_CONTEXT_HPP

namespace shade {
    class constant_texts;
    class definition_numbers;
    class list_storage;
    class module_variable_states;
    class release_function_emitter;
    class share_function_emitter;
    class source_table;
    class step_function_emitter;
    class text_count_emitter;
    class zero_values;

    /// What the code of all functions shares.
    struct program_context {
        const source_table &sources;
        const definition_numbers &numbers;
        const zero_values &zeros;
        module_variable_states &variable_states;
        step_function_emitter &step_functions;
        release_function_emitter &release_functions;
        constant_texts &texts;
        text_count_emitter &text_counts;
        share_function_emitter &share_functions;
        list_storage &lists;
    };
} // shade

#endif //SHADE_PROGRAM_CONTEXT_HPP
