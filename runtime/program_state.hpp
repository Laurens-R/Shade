//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_STATE_HPP
#define SHADE_PROGRAM_STATE_HPP

#include <cstdint>

namespace shade {
    /// See /docs/runtime/loading-and-running.md#state-of-a-program.
    enum class program_state : uint8_t {
        created,
        loaded,
        load_failed,
        running,
        finished,
        ended,
        closed
    };
} // shade

#endif //SHADE_PROGRAM_STATE_HPP
