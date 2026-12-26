//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "program_memory.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include <shared/bytecode/module_variable_layout.hpp>
#include <shared/utils/text_header.hpp>
#include <shared/utils/unicode.hpp>

#include "backend_exception.hpp"

namespace shade {
    program_memory::program_memory(const bytecode_program &program) {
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
        store_texts(program.constant_data);
    }

    void program_memory::store_texts(const std::vector<std::string> &texts) {
        static_assert(alignof(text_header) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "The memory of a list must be aligned for the headers.");
        size_t size = 0;

        for (const auto &text : texts) {
            p_text_offsets.push_back(size + sizeof(text_header));
            const size_t end = size + extra_text_size + text.length();
            size = (end + alignof(text_header) - 1) / alignof(text_header) * alignof(text_header);
        }

        //the zeros are also the null characters after the texts
        p_constant_data.resize(size);

        for (size_t index = 0; index < texts.size(); index++) {
            const auto character_count = unicode::count_characters(texts[index]);

            if (!character_count) {
                throw backend_exception("A text in the constant data is not valid UTF-8.");
            }

            std::byte *const text = p_constant_data.data() + p_text_offsets[index];
            new (text - sizeof(text_header)) text_header{.use_count = text_header::literal_use_count, .character_count = *character_count};
            std::memcpy(text, texts[index].data(), texts[index].length());
        }
    }

    uint64_t program_memory::get_address(const variable_number variable) const {
        return reinterpret_cast<uint64_t>(p_variables.get() + p_variable_offsets[get_index(variable)]);
    }

    uint64_t program_memory::get_address(const data_number data) const {
        return reinterpret_cast<uint64_t>(p_constant_data.data() + p_text_offsets[get_index(data)]);
    }
} // shade
