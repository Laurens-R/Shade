//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "../large_frame_operations.hpp"

#include "../machine_state.hpp"

namespace shade {
    //an instruction of x64 reaches 2 GB from the stack pointer, which is more than any function can use

    void large_frame_operations::prepare_compiler(machine_state &) {
    }

    void large_frame_operations::prepare_function(machine_state &) {
    }
} // shade
