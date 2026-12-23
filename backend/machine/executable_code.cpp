//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "executable_code.hpp"

#include <utility>

#include "code_memory.hpp"

namespace shade {
    executable_code::executable_code(std::unique_ptr<code_memory> memory, const uint64_t enter_address) : p_memory(std::move(memory)), p_enter_address(enter_address) {
    }

    executable_code::~executable_code() = default;
    executable_code::executable_code(executable_code &&other) noexcept = default;
    executable_code &executable_code::operator=(executable_code &&other) noexcept = default;

    void executable_code::run(const uint64_t address, const uint64_t first, const uint64_t second, const uint64_t third) const {
        using enter_function = void (*)(uint64_t, uint64_t, uint64_t, uint64_t);

        reinterpret_cast<enter_function>(p_enter_address)(address, first, second, third);
    }
} // shade
