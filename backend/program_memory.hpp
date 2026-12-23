//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_MEMORY_HPP
#define SHADE_PROGRAM_MEMORY_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// The memory of the module variables and the constant data. The code contains the addresses, so they never change.
    class program_memory {
        private:
            struct aligned_release {
                std::align_val_t alignment{1};

                void operator()(std::byte *memory) const {
                    ::operator delete(memory, alignment);
                }
            };

            std::unique_ptr<std::byte, aligned_release> p_variables;
            std::vector<size_t> p_variable_offsets;
            std::vector<std::string> p_constant_data;

        public:
            explicit program_memory(const bytecode_program &program);

            [[nodiscard]] uint64_t get_address(variable_number variable) const;
            [[nodiscard]] uint64_t get_address(data_number data) const;
    };
} // shade

#endif //SHADE_PROGRAM_MEMORY_HPP
