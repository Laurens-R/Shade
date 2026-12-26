//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXECUTABLE_CODE_HPP
#define SHADE_EXECUTABLE_CODE_HPP

#include <cstdint>
#include <memory>

namespace shade {
    struct code_memory;

    /// Machine code that can be run. It owns the memory of the code.
    class executable_code {
        private:
            std::unique_ptr<code_memory> p_memory;
            uint64_t p_enter_address = 0;

        public:
            executable_code(std::unique_ptr<code_memory> memory, uint64_t enter_address);
            ~executable_code();
            executable_code(executable_code &&other) noexcept;
            executable_code &operator=(executable_code &&other) noexcept;

            /// Calls the function at the address with three values of 64 bits. Returns if the function returns, or if the code calls `leave`.
            void run(uint64_t address, uint64_t first, uint64_t second, uint64_t third) const;
    };
} // shade

#endif //SHADE_EXECUTABLE_CODE_HPP
