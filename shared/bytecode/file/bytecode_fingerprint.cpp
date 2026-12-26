//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "bytecode_fingerprint.hpp"

#include <cstddef>
#include <string>

#include "../opcode.hpp"
#include "../opcode_table.hpp"
#include "../runtime_error_kind.hpp"
#include "../runtime_function.hpp"
#include "byte_writer.hpp"
#include "bytecode_fields.hpp"
#include "checksum.hpp"

namespace shade {
    uint64_t bytecode_fingerprint::calculate() {
        //written as in a file, so that the length of each name separates it from the next one
        byte_writer writer;

        for (size_t index = 0; index < opcode_count; ++index) {
            writer.exchange(std::string(get_properties(static_cast<opcode>(index)).name));
        }

        for (size_t index = 0; index < runtime_function_count; ++index) {
            const auto function = static_cast<runtime_function>(index);
            writer.exchange(std::string(get_name(function)));
            bytecode_fields(writer).exchange(get_signature(function));
        }

        for (size_t index = 0; index < runtime_error_kind_count; ++index) {
            writer.exchange(std::string(get_name(static_cast<runtime_error_kind>(index))));
        }

        return calculate_checksum(writer.get_bytes());
    }
} // shade
