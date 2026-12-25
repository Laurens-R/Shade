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
            /// All texts after each other, each with its header. The generated code changes the counts in the headers.
            std::vector<std::byte> p_constant_data;
            std::vector<size_t> p_text_offsets;

            void store_texts(const std::vector<std::string> &texts);

        public:
            explicit program_memory(const bytecode_program &program);

            [[nodiscard]] uint64_t get_address(variable_number variable) const;
            /// The address of the text itself.
            [[nodiscard]] uint64_t get_address(data_number data) const;
    };
} // shade

#endif //SHADE_PROGRAM_MEMORY_HPP
