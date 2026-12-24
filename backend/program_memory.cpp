//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "program_memory.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include <shared/bytecode/module_variable_layout.hpp>

namespace shade {
    program_memory::program_memory(const bytecode_program &program) : p_constant_data(program.constant_data) {
        auto layout = module_variable_layout::create(program);
        size_t alignment = alignof(std::max_align_t);

        for (const auto &variable : program.module_variables) {
            alignment = std::max(alignment, variable.alignment);
        }

        p_variable_offsets = std::move(layout.offsets);

        //the memory also exists without variables, so that there is always an address
        const size_t size = std::max(layout.size, size_t{1});
        const std::align_val_t memory_alignment{alignment};
        p_variables = {static_cast<std::byte *>(::operator new(size, memory_alignment)), aligned_release{memory_alignment}};
        std::memset(p_variables.get(), 0, size);
    }

    uint64_t program_memory::get_address(const variable_number variable) const {
        return reinterpret_cast<uint64_t>(p_variables.get() + p_variable_offsets[get_index(variable)]);
    }

    uint64_t program_memory::get_address(const data_number data) const {
        return reinterpret_cast<uint64_t>(p_constant_data[get_index(data)].c_str());
    }
} // shade
