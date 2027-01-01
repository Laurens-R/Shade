//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_slot_remover.hpp"

#include <shared/bytecode/opcode.hpp>

#include "../register_definitions.hpp"
#include "read_places.hpp"

namespace shade {
    void unused_slot_remover::run(bytecode_function &function) {
        if (function.slots.empty()) {
            return;
        }

        const register_definitions definitions(function);
        read_places slots(opcode::slot_address, function.slots.size());
        slots.add_reads(function, definitions);

        if (slots.has_unread_place()) {
            (void) slots.remove_writes(function, definitions);
        }
    }
} // shade
